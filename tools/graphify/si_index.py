"""Static index of Aquaria/ScriptInterface.cpp and of the Lua scripts that use it.

Pure text analysis, no compiler. Produces a dict (see build_index) that rebuild.py turns
into graph nodes/edges and docs. Run from the repo root.
"""
import re
from collections import Counter, defaultdict
from pathlib import Path

SI = Path('Aquaria/ScriptInterface.cpp')
LUA_ROOT = Path('files/scripts')

GETTER_TYPES = {
    'entity': 'Entity', 'entityOpt': 'Entity', 'scriptedEntity': 'ScriptedEntity', 'bone': 'Bone',
    'getShot': 'Shot', 'beam': 'Beam', 'getQuad': 'Quad', 'getWeb': 'Web', 'getText': 'BaseText',
    'getParticle': 'ParticleEffect', 'getIng': 'Ingredient', 'path': 'Path', 'robj': 'RenderObject',
    'getSkeletalSprite': 'SkeletalSprite', 'getQuadGrid': 'QuadGrid', 'getCollideQuad': 'CollideQuad',
    'hair': 'Hair', 'getShader': 'Shader', 'splineq': 'SplineQuad', 'getSplineQuad': 'SplineQuad',
}
GETTER_RE = re.compile(r'\b(' + '|'.join(GETTER_TYPES) + r')\(\s*L\b')
SYSTEM_RE = re.compile(r'\b(dsq|game|core)\s*->\s*(\w+)(?:\s*(?:\.|->)\s*(\w+))?')
OTHER_GLOBALS_RE = re.compile(r'\b(particleManager|sound|cutscene)\s*->')
COLLISION_RE = re.compile(r'\b(?:collide\w*Vs\w*|isEntityCollideWithShot|handleShotCollisions\w*)\s*\(|\blastCollidePosition\b')
RET_RE = re.compile(r'\bluaReturn(\w+)\s*\(')
FWD_RE = re.compile(r'\bforwardCall\(\s*(\w+)\s*\)|\bl_(\w+)\s*\(\s*L\s*\)')

# members of dsq/game that are really subsystems: record them as "dsq.continuity" etc.
SUBSYSTEM_MEMBERS = {
    'continuity', 'sound', 'avatar', 'sceneEditor', 'mod', 'screenTransition', 'emote', 'subtitlePlayer',
    'achievement_system', 'user', 'cameraFollow', 'miniMapRender', 'worldMapRender', 'tileMgr', 'gameMenu',
    'inGameMenu', 'darkLayer', 'particleManager', 'scriptInterface', 'loops', 'overlay', 'precacher',
    'sound', 'afterEffectManager', 'globalScale', 'cursor', 'demo', 'game', 'routeNodes', 'elementUpdateList',
    'menu', 'tileCache', 'achievementSystem',
}


def _line_of(text, pos):
    return text.count('\n', 0, pos) + 1


def _macro_body(lines, start_idx):
    out = []
    i = start_idx
    while True:
        out.append(lines[i])
        if not lines[i].rstrip().endswith('\\'):
            return '\n'.join(out), i
        i += 1


def parse_scriptinterface(path=SI):
    text = path.read_text(encoding='utf-8', errors='replace')
    lines = text.split('\n')
    n = len(lines)

    # region boundaries
    def find(pat, after=0):
        rx = re.compile(pat)
        for i in range(after, n):
            if rx.search(lines[i]):
                return i + 1
        return None

    reg_start = find(r'luaFunctionTable\[\]\s*=\s*\{')
    reg_end = find(r'^\};', reg_start)
    const_start = find(r'luaConstantTable\[\]\s*=\s*\{')
    const_end = find(r'^\};', const_start)

    # section headers in the function region
    sections = []
    for i, l in enumerate(lines[:reg_start], 1):
        m = re.match(r'^//\s*-{2,}\s*(.+?)\s*-{2,}\s*$', l)
        if m:
            label = m.group(1)
            if label.lower().startswith('end ') or label.startswith('standard set/get'):
                sections.append((i, None))
            else:
                sections.append((i, label))
        elif re.match(r'^//\s*-{4,}\s*$', l) or l.strip() == 'EXPAND_FUNC_PROTOTYPES':
            sections.append((i + 1, None))

    def section_at(ln):
        s = None
        for i, name in sections:
            if i <= ln:
                s = name
        return s

    # preprocessor conditions, tracked as a stack
    cond_at = {}
    stack = []
    for i, l in enumerate(lines, 1):
        s = l.strip()
        if s.startswith('#if'):
            stack.append(s)
        elif s.startswith('#else') and stack:
            stack[-1] = 'NOT(' + stack[-1] + ')'
        elif s.startswith('#endif') and stack:
            stack.pop()
        cond_at[i] = [c for c in stack if 'CHECK_POINTER_TYPES' not in c and '__GNUC__' not in c and 'AQUARIA_INTERNAL_LUA' not in c]

    funcs = {}  # cname (without l_) -> info

    def add_func(name, line, kind, **kw):
        info = funcs.setdefault(name, {'cname': 'l_' + name, 'name': name})
        info.update(line=line, kind=kind, section=section_at(line), cond=list(cond_at.get(line, [])), **kw)
        return info

    # luaFunc(x) definitions, body = up to the first column-0 '}'
    for i, l in enumerate(lines[:reg_start], 1):
        m = re.match(r'^luaFunc\((\w+)\)', l)
        if m:
            end = i
            for j in range(i, min(n, i + 3000)):
                if lines[j].startswith('}'):
                    end = j + 1
                    break
            add_func(m.group(1), i, 'luaFunc', end=end)
        m = re.match(r'^MakeTypeCheckFunc\((\w+),\s*(\w+)\)', l)
        if m:
            add_func(m.group(1), i, 'typecheck', end=i, typecheck=m.group(2))

    # generated families: MAKE_ROBJ_FUNCS / MAKE_QUAD_FUNCS / EXPAND_FUNC_PROTOTYPES
    def macro_items(name, item_macro):
        idx = next(k for k, l in enumerate(lines) if l.startswith('#define ' + name + '('))
        body, _ = _macro_body(lines, idx)
        return re.findall(item_macro + r'\(\s*getter\s*,\s*prefix\s*,\s*(\w+)\s*\)', body), idx + 1

    ro_suffixes, ro_line = macro_items('MAKE_ROBJ_FUNCS', 'RO_FUNC')
    q_suffixes, q_line = macro_items('MAKE_QUAD_FUNCS', 'Q_FUNC')
    eidx = next(k for k, l in enumerate(lines) if l.startswith('#define EXPAND_FUNC_PROTOTYPES'))
    ebody, eend = _macro_body(lines, eidx)
    expansions = re.findall(r'MAKE_(ROBJ|QUAD)_FUNCS\(\s*(\w+)\s*,\s*(\w+)\s*\)', ebody)
    expand_use = next(k + 1 for k in range(eend + 1, n) if lines[k].strip() == 'EXPAND_FUNC_PROTOTYPES')
    generated_families = []
    for kind, getter, prefix in expansions:
        suffixes = [('obj', s) for s in ro_suffixes] + ([('quad', s) for s in q_suffixes] if kind == 'QUAD' else [])
        generated_families.append({'prefix': prefix, 'getter': getter, 'macro': 'MAKE_%s_FUNCS' % kind,
                                   'object_type': GETTER_TYPES.get(getter), 'count': len(suffixes)})
        for base, s in suffixes:
            add_func(prefix + '_' + s, expand_use, 'generated', end=expand_use,
                     forwards_to=base + '_' + s, generated_by='MAKE_%s_FUNCS(%s, %s)' % (kind, getter, prefix),
                     getters=[getter], object_type=GETTER_TYPES.get(getter))

    # body analysis
    for f in funcs.values():
        if f['kind'] != 'luaFunc':
            continue
        body = '\n'.join(lines[f['line']:f['end']])
        getters = []
        for g in GETTER_RE.findall(body):
            if g not in getters:
                getters.append(g)
        f['getters'] = getters
        f['object_type'] = GETTER_TYPES[getters[0]] if getters else None
        systems = Counter()
        for root, mem, sub in SYSTEM_RE.findall(body):
            if mem in SUBSYSTEM_MEMBERS or (root == 'game' and mem == 'avatar'):
                systems['%s.%s' % (root, mem)] += 1
            else:
                systems[root] += 1
        for g in OTHER_GLOBALS_RE.findall(body):
            systems[g] += 1
        n = len(re.findall(r'\bgamedata\.', body))
        if n:
            systems['gamedata'] += n
        n = len(COLLISION_RE.findall(body))
        if n:
            systems['collision'] += n
        f['systems'] = [s for s, _ in systems.most_common()]
        f['returns'] = sorted(set(RET_RE.findall(body)))
        fw = []
        for a, b in FWD_RE.findall(body):
            t = a or b
            if t and t != f['name'] and t not in fw:
                fw.append(t)
        f['forwards'] = fw

    # registration table
    registrations = []  # (lua_name, cname_without_l, line, group)
    group = 'main'
    for i in range(reg_start, reg_end):
        l = lines[i - 1]
        s = l.strip()
        if s.startswith('// -- overrides'):
            group = 'override'
        elif s.startswith('// -- deprecated'):
            group = 'deprecated'
        elif s.startswith('#define MK_FUNC'):
            group = 'generated'
        for m in re.finditer(r'luaRegister\((\w+)\)', l):
            if '#define' not in l:
                registrations.append((m.group(1), m.group(1), i, group))
        for m in re.finditer(r'\{\s*"(\w+)"\s*,\s*l_(\w+)\s*\}', l):
            registrations.append((m.group(1), m.group(2), i, group))
        if s == 'EXPAND_FUNC_PROTOTYPES':
            for fam in generated_families:
                for name, f in funcs.items():
                    if f['kind'] == 'generated' and name.startswith(fam['prefix'] + '_') and f.get('generated_by', '').endswith(fam['prefix'] + ')'):
                        registrations.append((name, name, i, 'generated'))
        m = re.match(r'MAKE_(ROBJ|QUAD)_FUNCS\(\s*_\s*,\s*(\w+)\s*\)', s)
        if m:
            sufs = ro_suffixes + (q_suffixes if m.group(1) == 'QUAD' else [])
            for suf in sufs:
                nm = m.group(2) + '_' + suf
                registrations.append((nm, nm, i, 'generated-base'))
    reg_cond = {r[0]: list(cond_at.get(r[2], [])) for r in registrations}

    # functions installed by createLuaVM/createLuaThread instead of the table (os.*, metamethods, panic)
    special = {}
    for i in range(const_end, n):
        m = re.search(r'lua_pushcfunction\(\s*\w+\s*,\s*l_(\w+)\s*\)', lines[i - 1])
        if m:
            for k in range(i, min(n, i + 3)):
                mm = re.search(r'lua_setfield\([^,]+,[^,]+,\s*"(\w+)"', lines[k - 1])
                if mm:
                    special[m.group(1)] = (mm.group(1), i)
                    break
        m = re.search(r'lua_atpanic\(\s*\w+\s*,\s*l_(\w+)\s*\)', lines[i - 1])
        if m:
            special[m.group(1)] = ('lua_atpanic', i)
    for name, (field, ln) in special.items():
        if name in funcs:
            funcs[name]['special_registration'] = {'as': field, 'line': ln}

    # base obj_/quad_ functions registered via MAKE_*(_, obj/quad) may be defined by plain luaFunc
    lua_names = defaultdict(list)
    for lname, cname, line, grp in registrations:
        if cname not in funcs:
            funcs[cname] = {'cname': 'l_' + cname, 'name': cname, 'kind': 'missing', 'line': None}
        lua_names[cname].append({'lua': lname, 'line': line, 'group': grp})
    for name, f in funcs.items():
        f['lua_names'] = lua_names.get(name, [])
        f['registered'] = bool(f['lua_names'])
        f['deprecated_aliases'] = [r['lua'] for r in f['lua_names'] if r['group'] == 'deprecated' and r['lua'] != name]
        f['aliases'] = [r['lua'] for r in f['lua_names'] if r['lua'] != name]

    # interface functions
    m = re.search(r'interfaceFunctions\[\]\s*=\s*\{(.*?)NULL', text, re.S)
    iface = re.findall(r'"(\w+)"', m.group(1))

    # constants
    consts = []
    cgroup = None
    for i in range(const_start, const_end):
        l = lines[i - 1].strip()
        cm = re.match(r'^//\s*([^{}]+)$', l)
        if cm:
            cgroup = cm.group(1)
            continue
        for mm in re.finditer(r'luaConstant(?:FromClass)?\(\s*(\w+)', l):
            consts.append((mm.group(1), i, cgroup))
        for mm in re.finditer(r'\{\s*"(\w+)"\s*,', l):
            consts.append((mm.group(1), i, cgroup))
    enum_ranges = re.findall(r'luaRegisterEnums\(\s*\w+\s*,\s*(\w+)\s*,\s*(\w+)\s*\)', text)

    # class methods at the end of the file (VM / thread / call machinery)
    methods = []
    for i, l in enumerate(lines, 1):
        mm = re.match(r'^[\w:<>\*\s&]*?\b((?:ScriptInterface|Script)::~?\w+)\s*\(', l)
        if mm and not l.rstrip().endswith(';'):
            methods.append((mm.group(1), i))

    return {
        'file': str(path).replace('\\', '/'),
        'lines': n,
        'regions': {
            'rules_comment': find(r'R U L E S'),
            'script_commands': find(r'S C R I P T  C O M M A N D S'),
            'luaFunc_macros': find(r'^#define luaFunc\('),
            'generated_macros': ro_line - 1,
            'expand_use': expand_use,
            'registration_table': [reg_start, reg_end],
            'constant_table': [const_start, const_end],
            'functions_banner': find(r'F U N C T I O N S', const_end),
        },
        'sections': sections,
        'functions': funcs,
        'registrations': registrations,
        'registration_cond': reg_cond,
        'generated_families': generated_families,
        'interface_functions': iface,
        'constants': consts,
        'enum_ranges': enum_ranges,
        'methods': methods,
    }


# ---------------------------------------------------------------- Lua side

def lua_strip(src):
    """Return (code_with_strings, code_without_strings); comments removed, newlines kept."""
    out_s, out_c = [], []
    i, n = 0, len(src)

    def blank(t):
        return ''.join('\n' if ch == '\n' else ' ' for ch in t)

    while i < n:
        c = src[i]
        if src.startswith('--', i):
            m = re.match(r'--\[(=*)\[', src[i:])
            if m:
                close = ']' + m.group(1) + ']'
                j = src.find(close, i + len(m.group(0)))
                j = n if j < 0 else j + len(close)
            else:
                j = src.find('\n', i)
                j = n if j < 0 else j
            b = blank(src[i:j])
            out_s.append(b)
            out_c.append(b)
            i = j
            continue
        m = re.match(r'\[(=*)\[', src[i:]) if c == '[' else None
        if m:
            close = ']' + m.group(1) + ']'
            j = src.find(close, i + len(m.group(0)))
            j = n if j < 0 else j + len(close)
            out_s.append(src[i:j])
            out_c.append(blank(src[i:j]))
            i = j
            continue
        if c in '"\'':
            j = i + 1
            while j < n and src[j] != c and src[j] != '\n':
                j += 2 if src[j] == '\\' else 1
            j = min(n, j + 1)
            out_s.append(src[i:j])
            out_c.append(c + blank(src[i + 1:j - 1]) + c)
            i = j
            continue
        out_s.append(c)
        out_c.append(c)
        i += 1
    return ''.join(out_s), ''.join(out_c)


IDENT_RE = re.compile(r'(?<![\w.:])([A-Za-z_]\w*)')
GLOBAL_FUNC_DEF_RE = re.compile(r'^[ \t]*function[ \t]+([A-Za-z_]\w*)[ \t]*\(', re.M)
GLOBAL_ASSIGN_RE = re.compile(r'^[ \t]*([A-Za-z_]\w*)[ \t]*=(?!=)[ \t]*(nil\b|function\b)?', re.M)
LOCAL_RE = re.compile(r'\blocal[ \t]+(?:function[ \t]+)?([A-Za-z_]\w*(?:[ \t]*,[ \t]*[A-Za-z_]\w*)*)')
DOFILE_RE = re.compile(r'\b(dofile|loadfile)\s*\(\s*(["\'])([^"\']+)\2')
RAWSET_RE = re.compile(r'rawset\(\s*_G\s*,\s*["\'](\w+)["\']\s*,\s*(nil\b)?')


def scan_lua(api_lua_names, iface_names, root=LUA_ROOT):
    """Per Lua file: API usage counts (with first line), API names overridden/removed, dofile targets."""
    files = {}
    for p in sorted(root.rglob('*.lua')):
        rel = str(p).replace('\\', '/')
        src = p.read_text(encoding='utf-8', errors='replace')
        with_s, clean = lua_strip(src)
        uses = {}
        defined = set()
        for m in GLOBAL_FUNC_DEF_RE.finditer(clean):
            defined.add((m.group(1), 'function', _line_of(clean, m.start(1))))
        for m in GLOBAL_ASSIGN_RE.finditer(clean):
            kind = 'nil' if m.group(2) == 'nil' else ('function' if m.group(2) else 'value')
            defined.add((m.group(1), kind, _line_of(clean, m.start(1))))
        for m in RAWSET_RE.finditer(with_s):
            defined.add((m.group(1), 'nil' if m.group(2) else 'rawset', _line_of(with_s, m.start(1))))
        def_pos = {(ln, nm) for nm, _, ln in defined}
        locals_ = set()
        for m in LOCAL_RE.finditer(clean):
            for nm in re.split(r'[ \t]*,[ \t]*', m.group(1)):
                locals_.add(nm)
        for m in IDENT_RE.finditer(clean):
            nm = m.group(1)
            if nm not in api_lua_names:
                continue
            ln = _line_of(clean, m.start(1))
            if (ln, nm) in def_pos:
                # `name = ...` / `function name(` is a definition, not a use
                pre = clean[clean.rfind('\n', 0, m.start(1)) + 1:m.start(1)]
                if re.fullmatch(r'[ \t]*(function[ \t]+)?', pre):
                    continue
            u = uses.setdefault(nm, [0, ln])
            u[0] += 1
        overrides = sorted({(nm, kind, ln) for nm, kind, ln in defined if nm in api_lua_names and nm not in locals_}, key=lambda t: t[2])
        iface_defs = sorted({(nm, ln) for nm, kind, ln in defined if nm in iface_names and kind == 'function'}, key=lambda t: t[1])
        includes = []
        for m in DOFILE_RE.finditer(with_s):
            includes.append((m.group(1), m.group(3), _line_of(with_s, m.start())))
        files[rel] = {'uses': uses, 'overrides': overrides, 'iface_defs': iface_defs, 'includes': includes}
    return files


def resolve_script_path(target):
    t = target.replace('\\', '/')
    if t.startswith('scripts/'):
        p = Path('files') / t
    else:
        p = LUA_ROOT / t
    return str(p).replace('\\', '/') if p.exists() else None


# ---------------------------------------------------------------- C++ -> Lua call sites

CALL_RE = re.compile(r'(?:->|\.)\s*call(Variadic)?\s*\(\s*"(\w+)"', re.S)
RUNSCRIPT_RE = re.compile(r'\brunScript(Num)?\s*\(\s*([^;]*?),\s*"(\w+)"', re.S)
OPENSCRIPT_RE = re.compile(r'\bopenScript\s*\(|\brunScript(?:Num)?\s*\(')


def scan_cpp_callsites(dirs=('Aquaria', 'BBGE')):
    calls, opens = [], []
    for d in dirs:
        for p in sorted(Path(d).glob('*.cpp')):
            if p.name == 'ScriptInterface.cpp':
                continue
            rel = str(p).replace('\\', '/')
            text = p.read_text(encoding='utf-8', errors='replace')
            for m in CALL_RE.finditer(text):
                calls.append((rel, _line_of(text, m.start()), m.group(2), 'call'))
            for m in RUNSCRIPT_RE.finditer(text):
                if 'bool DSQ::runScript' in text[max(0, m.start() - 20):m.start() + 5]:
                    continue
                calls.append((rel, _line_of(text, m.start()), m.group(3), 'runScript'))
            for m in OPENSCRIPT_RE.finditer(text):
                ln = _line_of(text, m.start())
                line = text.split('\n')[ln - 1]
                if '::' in line.split('(')[0] and ('bool ' in line or 'Script *' in line):
                    continue
                opens.append((rel, ln, line.strip()))
    return calls, opens


COMPAT = LUA_ROOT / 'compat' / 'internal'
STUB_TABLE_KIND = {'WARN_FUNCTIONS': 'warn', 'WARN_FUNCTIONS_VAL': 'warn-return', 'DUMMY_FUNCTIONS': 'dummy',
                   'REPLACED_FUNCTIONS': 'alias'}


def parse_compat():
    """v1.1 function list and the legacy names compat stub files register through util.makestubs."""
    fl = (COMPAT / 'funclist_1.1.lua').read_text(encoding='utf-8', errors='replace')
    m = re.search(r'\[\[(.*?)\]\]', fl, re.S)
    v11 = set(m.group(1).split()) if m else set()
    stubs = []
    for fn in ('oldfunctions.lua', 'osestubs.lua'):
        p = COMPAT / fn
        _, clean = lua_strip(p.read_text(encoding='utf-8', errors='replace'))
        rel = str(p).replace('\\', '/')
        for tm in re.finditer(r'^local[ \t]+(\w+)[ \t]*=[ \t]*\n?[ \t]*\{(.*?)^\}', clean, re.S | re.M):
            kind = STUB_TABLE_KIND.get(tm.group(1))
            if not kind:
                continue
            base = _line_of(clean, tm.start(2))
            for em in re.finditer(r'^[ \t]*(\w+)[ \t]*=[ \t]*([^,\n]+)', tm.group(2), re.M):
                val = em.group(2).strip()
                stubs.append({'name': em.group(1), 'kind': kind, 'file': rel,
                              'line': base + tm.group(2).count('\n', 0, em.start(1)),
                              'target': val if kind == 'alias' and re.fullmatch(r'[A-Za-z_]\w*', val) else None})
    return {'v1_1': sorted(v11), 'stubs': stubs}


def build_index():
    si = parse_scriptinterface()
    api = {}
    for cname, f in si['functions'].items():
        for r in f['lua_names']:
            api[r['lua']] = cname
    lua = scan_lua(set(api), set(si['interface_functions']))
    calls, opens = scan_cpp_callsites()
    return {'si': si, 'api_name_to_c': api, 'lua': lua, 'cpp_calls': calls, 'cpp_opens': opens,
            'compat': parse_compat()}
