"""Rebuild the graphify graph for Aquaria/, BBGE/, files/scripts/ with the ScriptInterface overlay.

Run with any Python 3, from any directory:
    python tools/graphify/rebuild.py
If that Python has no graphify module, the script restarts itself with graphify's own interpreter (see
find_graphify_python; set GRAPHIFY_PYTHON to choose one).

Use this instead of `graphify update`: a plain graphify rebuild drops the overlay.
Writes graphify-out/{graph.json,graph.html,GRAPH_REPORT.md,scriptinterface_index.json} and
docs/agents/generated/lua-api-index.md.
"""
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
from si_index import build_index  # noqa: E402

# Relative to ROOT; main() changes into it.
OUT = Path('graphify-out')
DOCS_GEN = Path('docs/agents/generated')
SCOPE = ('Aquaria/', 'BBGE/', 'files/scripts/')
EXCLUDES = ['/ExternalLibs/', '/game_scripts/', '/tools/', '/deploy/', '/win/', '/cmake/', '/bin/',
            '/build-*/', '/build/', '/files/data/', '/files/gfx/', '/files/locales/', '/files/*.xml', '/files/scripts/vox/', '/files/scripts/*.txt',
            '/docs/', '/*.txt', '/*.md', '/*.py', '/*.sh', '/*.7z']
SI_FILE = 'Aquaria/ScriptInterface.cpp'
LUAFUNC_ID = 'aquaria_scriptinterface_luafunc'

# Hand-picked names for C++ communities, keyed by a node that anchors the community.
ANCHOR_LABELS = {
    'aquaria_avatar_avatar': 'Avatar Player Controller',
    'aquaria_entity_entity': 'Entity Base Class',
    'aquaria_dsq_dsq': 'DSQ Game Shell',
    'bbge_core_core': 'BBGE Core Engine',
    'aquaria_animationeditor_animationeditor': 'Animation Editor',
    'aquaria_game_game': 'Game Scene State',
    'aquaria_sceneeditor_sceneeditor': 'Scene Editor',
    'bbge_soundmanager_soundmanager': 'Sound Manager',
    'aquaria_modselector_cpp_aquaria_modselector': 'Mod Selector UI',
    'aquaria_continuity_continuity': 'Continuity Progress State',
    'aquaria_ingamemenu_ingamemenu': 'In-Game Menu Widgets',
    'bbge_tile_cpp_bbge_tile': 'Tile Storage & Rendering',
    'aquaria_worldmaprender_worldmaprender': 'World Map Rendering',
    'aquaria_aquariamenuitem_cpp_aquaria_aquariamenuitem': 'Aquaria GUI Elements',
    'bbge_renderobject_renderobject': 'RenderObject Base',
    'bbge_skeletalsprite_cpp_bbge_skeletalsprite': 'Skeletal Sprite Loading',
    'bbge_skeletalsprite_bone': 'Skeletal Bones & Anim Commands',
    'bbge_actionset_actionset': 'Action Input Bindings',
    'bbge_texturemgr_cpp_bbge_texturemgr': 'Texture Manager',
    'aquaria_game_cpp_aquaria_game': 'Game Actions & Ingredients',
    'aquaria_continuity_cpp_aquaria_continuity': 'Continuity Flags & Achievements',
    'aquaria_schoolfish_schoolfish': 'Flocking & School Fish',
    'aquaria_avatar_h_aquaria_avatar': 'Avatar Animation Layers',
    'bbge_quad_quad': 'Quad Sprites',
    'aquaria_damage_damagetype': 'Damage Types',
    'aquaria_ingamemenu_cpp_aquaria_ingamemenu': 'Key Config Menu',
    'aquaria_animationeditor_cpp_aquaria_animationeditor_animationeditorpage': 'Animation Editor Pages',
    'bbge_aftereffect_aftereffectmanager': 'After Effects (Post-FX)',
    'aquaria_damage_damagedata': 'Damage Data',
    'aquaria_shot_shotdata': 'Shot Data',
    'bbge_vertexbuffer_dynamicgpubuffer': 'GPU Vertex Buffers',
    'bbge_core_h_bbge_core': 'Core Layers & Input',
    'aquaria_aquariamenuitem_aquariacombobox': 'Combo Box Widget',
    'aquaria_path_path': 'Paths & Warp Nodes',
    'aquaria_tilemgr_tilemgr': 'Tile Manager & Flags',
    'aquaria_usersettings_usersettings': 'User Settings',
    'bbge_skeletalsprite_animationlayer': 'Skeletal Animation Keyframes',
    'bbge_statemanager_statemanager': 'State Manager',
    'bbge_vector_vector': 'Vector Math',
    'aquaria_scriptinterface_cpp_aquaria_scriptinterface': 'ScriptInterface VM & Helpers',
}

SCRIPT_KINDS = {
    'entity': ('Entity scripts (scripts/entities/*.lua)', 'One per entity type; opened by ScriptedEntity, one Lua thread per instance, state in v.'),
    'node': ('Node scripts (scripts/maps/node_*.lua)', 'Path/node behaviour; opened by Path when node_<label>.lua exists.'),
    'map': ('Map scripts (scripts/maps/map_*.lua, premap_*.lua)', 'Run once per scene load via runScript(..., "init").'),
    'global': ('Global scripts (scripts/global/*.lua, songs.lua, cooking.lua)', 'Single-purpose hooks: menu treasures, song casting, cooking.'),
    'include': ('Included script templates (scripts/include/*.lua)', 'Pulled into other scripts with dofile().'),
    'compat': ('Compat layer (scripts/compat/*.lua)', 'Loaded by Mod::loadCompatScript before mod-init.lua; profile chosen by the mod XML <Compatibility script=...>, default "default".'),
    'modinit': ('Mod init script (<mod>/mod-init.lua)', 'Mod entry point, run by Mod::tryStart after the compat layer. Lives in mods, not in this repo.'),
    'shot': ('Shot scripts (scripts/shots/*.lua)', 'Optional per-shot scripts opened by Shot; none in the base game data here.'),
}


def find_graphify_python():
    """Interpreter of the graphify install: $GRAPHIFY_PYTHON, the path graphify recorded in its output directory,
    the environment behind the `graphify` launcher, or a uv tool environment."""
    cands = [os.environ.get('GRAPHIFY_PYTHON')]
    rec = OUT / '.graphify_python'
    if rec.exists():
        cands.append(rec.read_text(encoding='utf-8').strip())
    exe = shutil.which('graphify')
    if exe:
        d = Path(exe).resolve().parent
        cands += [d / 'python', d / 'python.exe', d.parent / 'python.exe']
    uv_dirs = [os.environ.get('UV_TOOL_DIR'), Path.home() / '.local/share/uv/tools']
    if os.environ.get('APPDATA'):
        uv_dirs.append(Path(os.environ['APPDATA']) / 'uv/tools')
    for d in uv_dirs:
        if d:
            cands += [Path(d) / 'graphifyy/bin/python', Path(d) / 'graphifyy/Scripts/python.exe']
    probe = "import importlib.util, sys; sys.exit(importlib.util.find_spec('graphify') is None)"
    for c in cands:
        if c and Path(c).is_file() and subprocess.run([str(c), '-c', probe], check=False).returncode == 0:
            return str(c)
    return None


def extraction_spec():
    """Prompt file that keys graphify's semantic cache; the copy inside the package is the same on every machine."""
    import graphify
    return Path(os.environ.get('GRAPHIFY_SPEC') or
                Path(graphify.__file__).parent / 'skills/claude/references/extraction-spec.md')


def lua_kind(path):
    p = path[len('files/scripts/'):] if path.startswith('files/scripts/') else path
    if p.startswith('entities/'):
        return 'entity'
    if p.startswith('compat/'):
        return 'compat'
    if p.startswith('include/'):
        return 'include'
    if p.startswith('global/'):
        return 'global'
    if p.startswith('maps/'):
        b = p[5:]
        if b.startswith('node_'):
            return 'node'
        if b.startswith('map_') or b.startswith('premap_'):
            return 'map'
        return 'include'
    return 'global'


def opener_kind(rel, line):
    if rel.endswith('ScriptedEntity.cpp'):
        return 'entity'
    if rel.endswith('Shot.cpp'):
        return 'shot'
    if rel.endswith('Path.cpp'):
        return 'node'
    if 'node_' in line:
        return 'node'
    if 'premap_' in line or 'map_' in line:
        return 'map'
    if 'compat' in line:
        return 'compat'
    if 'cooking' in line or 'menu-treasures' in line or 'songs.lua' in line:
        return 'global'
    if rel.endswith('Mod.cpp'):
        return 'modinit'
    return None


def lineno(loc):
    m = re.match(r'L(\d+)', loc or '')
    return int(m.group(1)) if m else None


def api_id(cname):
    return 'aquaria_scriptinterface_l_' + cname.lower()


def edge(s, t, rel, sf, loc=None, conf='EXTRACTED', score=1.0, weight=1.0, **kw):
    e = {'source': s, 'target': t, 'relation': rel, 'confidence': conf, 'confidence_score': score,
         'source_file': sf, 'source_location': loc, 'weight': weight, '_origin': 'si_overlay'}
    e.update(kw)
    return e


# ------------------------------------------------------------------ extraction

# Project macros tree-sitter can't parse, rewritten before parsing. Every rewrite keeps the byte length of each
# line, so lines and columns still match the file. Preprocessor lines are left alone. Bump MACRO_TAG when
# changing this: it separates the AST cache from graphify's own.
MACRO_TAG = 'aquaria-macros-1'
C_FAMILY = {'.c', '.h', '.cpp', '.hpp', '.inl', '.mm'}
MACRO_SUBS = [
    (re.compile(rb'\bOVERRIDE\b'), lambda m: b'override'),
    (re.compile(rb'\bAPIENTRYP\b'), lambda m: b'*' + b' ' * 8),
    (re.compile(rb'\b(?:GLAPI|GLAPIENTRY|APIENTRY)\b'), lambda m: b' ' * len(m.group(0))),
]
# BBGE/OpenGLStubs.h: GL_FUNC(ret,fn,params,call,rt) becomes the declaration `ret fn params;`
GL_FUNC_RE = re.compile(rb'^([ \t]*)GL_FUNC\(([^,]+),(\w+),(\([^()]*\)),\([^()]*\),\w*\);?[ \t]*$')


def mask_project_macros(src):
    out = []
    for line in src.split(b'\n'):
        cr = line.endswith(b'\r')
        body = line[:-1] if cr else line
        if not body.lstrip().startswith(b'#'):
            m = GL_FUNC_RE.match(body)
            if m:
                decl = m.group(1) + m.group(2).strip() + b' ' + m.group(3) + m.group(4) + b';'
                assert len(decl) <= len(body)
                body = decl.ljust(len(body))
            else:
                for rx, rep in MACRO_SUBS:
                    body = rx.sub(rep, body)
        out.append(body + (b'\r' if cr else b''))
    res = b'\n'.join(out)
    assert len(res) == len(src)
    return res


def install_macro_masks():
    import graphify.cache as gcache
    import graphify.extract as gx
    if getattr(gx, '_aquaria_masked', False):
        return
    gcache._EXTRACTOR_VERSION = '%s+%s' % (gcache._EXTRACTOR_VERSION, MACRO_TAG)
    orig = gx._extract_generic

    def extract_generic(path, config, *, source_override=None, **kw):
        if Path(path).suffix.lower() in C_FAMILY and kw.get('tree') is None:
            src = source_override if source_override is not None else Path(path).read_bytes()
            source_override = mask_project_macros(src)
        return orig(path, config, source_override=source_override, **kw)
    gx._extract_generic = extract_generic
    gx._aquaria_masked = True


def run_extraction():
    from graphify.detect import detect
    from graphify.extract import collect_files, extract
    from graphify.watch import _read_build_excludes, _read_build_gitignore
    install_macro_masks()

    cfg = OUT / '.graphify_build.json'
    data = json.loads(cfg.read_text(encoding='utf-8')) if cfg.exists() else {}
    data['excludes'] = EXCLUDES
    cfg.write_text(json.dumps(data, indent=2), encoding='utf-8')

    det = detect(Path('.'), extra_excludes=_read_build_excludes(OUT), gitignore=_read_build_gitignore(OUT))
    root = det['scan_root'].replace('\\', '/').rstrip('/') + '/'

    def ok(f):
        p = f.replace('\\', '/')
        return (p[len(root):] if p.startswith(root) else p).startswith(SCOPE)
    for k in det['files']:
        det['files'][k] = [f for f in det['files'][k] if ok(f)]
    det['total_files'] = sum(len(v) for v in det['files'].values())
    print('detect: %d files in scope' % det['total_files'])

    code = []
    for f in det['files'].get('code', []):
        code.extend(collect_files(Path(f)) if Path(f).is_dir() else [Path(f)])
    # in-process: the macro masks are a monkeypatch that spawned workers wouldn't see
    ast = extract(code, cache_root=Path('.'), parallel=False)
    print('AST: %d nodes, %d edges' % (len(ast['nodes']), len(ast['edges'])))

    sem = {'nodes': [], 'edges': [], 'hyperedges': []}
    docs = [f for c in ('document', 'paper', 'image') for f in det['files'].get(c, [])]
    spec = extraction_spec()
    if docs and spec.exists():
        from graphify.cache import check_semantic_cache
        n, e, h, unc = check_semantic_cache(docs, root='.', prompt_file=spec)
        sem = {'nodes': n, 'edges': e, 'hyperedges': h}
        if unc:
            print('semantic: %d docs not cached (run /graphify --update to extract them): %s' % (len(unc), unc))
    seen = {n['id'] for n in ast['nodes']}
    nodes = list(ast['nodes']) + [n for n in sem['nodes'] if n['id'] not in seen]
    return det, {'nodes': nodes, 'edges': ast['edges'] + sem['edges'], 'hyperedges': sem.get('hyperedges', []),
                 'input_tokens': 0, 'output_tokens': 0}


# ------------------------------------------------------------------ overlay

def apply_overlay(ex, ix):
    si = ix['si']
    F = si['functions']
    nodes = {n['id']: n for n in ex['nodes']}
    by_file = defaultdict(list)
    for n in ex['nodes']:
        sf = (n.get('source_file') or '').replace('\\', '/')
        by_file[sf].append(n)

    def file_node(sf):
        base = sf.rsplit('/', 1)[-1]
        for n in by_file.get(sf, []):
            if n.get('label') == base:
                return n['id']
        return None

    # The AST pass often attributes out-of-line methods to the header, so find the
    # enclosing definition in the .cpp text and match it to a node id by Class_method suffix.
    by_suffix = defaultdict(list)
    for n in ex['nodes']:
        if n.get('_callable'):
            parts = n['id'].split('_')
            for k in range(1, 4):
                by_suffix['_'.join(parts[-k:])].append(n['id'])
    src_cache = {}
    DEF_RE = re.compile(r'^(?:[\w:<>,\*&~]+[ \t\*&]+)*((?:\w+::)*~?\w+)[ \t]*\([^;]*$')

    def enclosing(sf, ln):
        if sf not in src_cache:
            src_cache[sf] = Path(sf).read_text(encoding='utf-8', errors='replace').split('\n')
        lines = src_cache[sf]
        for i in range(ln - 1, -1, -1):
            l = lines[i]
            if not l or l[0] in ' \t#/{}':
                continue
            m = DEF_RE.match(l)
            if not m or m.group(1) in ('if', 'for', 'while', 'switch', 'return'):
                continue
            qual = m.group(1)
            key = re.sub(r'[^a-z0-9]+', '_', qual.lower()).strip('_')
            stem = re.sub(r'[^a-z0-9]+', '_', sf.lower().rsplit('.', 1)[0])
            cands = by_suffix.get(key, [])
            pick = [c for c in cands if c.startswith(stem.rsplit('_', 1)[0])] or cands
            if len(pick) >= 1:
                return pick[0]
            break
        best, bl = None, -1
        for n in by_file.get(sf, []):
            nl = lineno(n.get('source_location'))
            if n.get('_callable') and nl is not None and bl < nl <= ln:
                best, bl = n['id'], nl
        return best or file_node(sf)

    new_nodes, new_edges = [], []
    si_file_id = file_node(SI_FILE)
    v11 = set(ix['compat']['v1_1'])

    # luaFunc() macro node: keep, but make clear it is a macro
    if LUAFUNC_ID in nodes:
        lf = nodes[LUAFUNC_ID]
        lf['label'] = 'luaFunc() macro'
        lf['rationale'] = ('#define luaFunc(func) static int l_##func(lua_State *L). Not a function: every Lua API '
                           'function is defined with it. The overlay splits it into one node per l_* function.')

    # family usage counts
    prefixes = Counter()
    for name in F:
        if '_' in name:
            prefixes[name.split('_', 1)[0]] += 1

    def family(name):
        if '_' in name:
            p = name.split('_', 1)[0]
            if prefixes[p] >= 3 and p:
                return p
        return 'global'

    usage = Counter()
    usage_files = Counter()
    for fn, d in ix['lua'].items():
        for nm, (c, _) in d['uses'].items():
            cn = ix['api_name_to_c'].get(nm)
            if cn:
                usage[cn] += c
                usage_files[cn] += 1

    # table and concept nodes
    T_FUNC, T_CONST = 'aquaria_scriptinterface_luafunctiontable', 'aquaria_scriptinterface_luaconstanttable'
    rs, re_ = si['regions']['registration_table']
    cs, ce = si['regions']['constant_table']
    new_nodes += [
        {'id': T_FUNC, 'label': 'luaFunctionTable[] (Lua API registry)', 'file_type': 'code', 'source_file': SI_FILE,
         'source_location': 'L%d' % rs, 'rationale': 'luaRegister(x) => {"x", l_x}; createLuaVM lua_register()s every entry as a global.'},
        {'id': T_CONST, 'label': 'luaConstantTable[] (Lua constants)', 'file_type': 'code', 'source_file': SI_FILE,
         'source_location': 'L%d' % cs, 'constant_count': len(si['constants'])},
    ]
    if si_file_id:
        new_edges += [edge(si_file_id, T_FUNC, 'contains', SI_FILE, 'L%d' % rs),
                      edge(si_file_id, T_CONST, 'contains', SI_FILE, 'L%d' % cs)]

    fam_ids = {}
    for name in F:
        fam = family(name)
        if fam not in fam_ids:
            fid = 'aquaria_scriptinterface_luaapi_family_' + fam.lower()
            fam_ids[fam] = fid
            label = 'Lua API: global functions' if fam == 'global' else 'Lua API: %s_*' % fam
            new_nodes.append({'id': fid, 'label': label, 'file_type': 'concept', 'source_file': SI_FILE,
                              'source_location': None, 'family': fam})

    # one node per l_* function
    for name, f in F.items():
        nid = api_id(name)
        lua = [r['lua'] for r in f['lua_names']]
        label = name if name in lua or not lua else lua[0]
        node = {
            'id': nid, 'label': label, 'file_type': 'code', 'source_file': SI_FILE,
            'source_location': 'L%d' % f['line'] if f.get('line') else None, '_callable': True,
            'cpp_symbol': f['cname'], 'lua_names': lua, 'family': family(name), 'kind': f['kind'],
            'registered': f['registered'] or bool(f.get('special_registration')),
            'object_type': f.get('object_type'), 'systems': f.get('systems', []), 'returns': f.get('returns', []),
            'lua_use_count': usage[name], 'lua_file_count': usage_files[name],
            'in_v1_1': any(l in v11 for l in lua),
        }
        for k in ('generated_by', 'forwards_to', 'section', 'typecheck', 'special_registration'):
            if f.get(k):
                node[k] = f[k]
        if f.get('cond'):
            node['preprocessor'] = f['cond']
        if f.get('deprecated_aliases'):
            node['deprecated_aliases'] = f['deprecated_aliases']
        if not node['registered']:
            node['rationale'] = 'Defined in ScriptInterface.cpp but not registered in luaFunctionTable; not callable from Lua.'
        new_nodes.append(node)
        new_edges.append(edge(fam_ids[family(name)], nid, 'contains', SI_FILE, node['source_location']))
        for r in f['lua_names']:
            new_edges.append(edge(T_FUNC, nid, 'registers', SI_FILE, 'L%d' % r['line'], context=r['group'], lua_name=r['lua']))
        if f.get('forwards_to'):
            new_edges.append(edge(nid, api_id(f['forwards_to']), 'forwards_to', SI_FILE, node['source_location']))
        for t in f.get('forwards', []):
            if t in F:
                new_edges.append(edge(nid, api_id(t), 'calls', SI_FILE, node['source_location'], context='forwardCall'))

    # re-attribute the AST's luaFunc() edges to the l_* function whose body holds the line
    spans = sorted((f['line'], f['end'], name) for name, f in F.items() if f['kind'] == 'luaFunc')

    def owner(ln):
        lo, hi = 0, len(spans) - 1
        while lo <= hi:
            mid = (lo + hi) // 2
            s, e, nm = spans[mid]
            if ln < s:
                hi = mid - 1
            elif ln > e:
                lo = mid + 1
            else:
                return nm
        return None

    api_lower = {n.lower() for n in ix['api_name_to_c']} | {n.lower() for n in F}
    stub_ids = set()
    kept, moved, dropped = [], 0, 0
    for e in ex['edges']:
        if e.get('source') != LUAFUNC_ID or e.get('relation') == 'contains':
            kept.append(e)
            continue
        tgt = nodes.get(e['target'])
        is_stub = tgt is None or not tgt.get('source_file')
        if is_stub and (tgt is None or (tgt.get('label') or '').lower() in api_lower or e.get('context') == 'parameter_type'):
            stub_ids.add(e['target'])
            dropped += 1
            continue
        nm = owner(lineno(e.get('source_location')) or -1)
        if nm is None:
            dropped += 1
            continue
        e = dict(e)
        e['source'] = api_id(nm)
        kept.append(e)
        moved += 1
    ex['edges'] = kept
    still_used = set()
    for e in ex['edges']:
        still_used.add(e['source'])
        still_used.add(e['target'])
    ex['nodes'] = [n for n in ex['nodes'] if not (n['id'] in stub_ids and n['id'] not in still_used)]
    print('overlay: luaFunc() edges moved %d, dropped %d; stub nodes removed %d' % (moved, dropped, len(stub_ids - still_used)))

    # script callbacks (C++ -> Lua)
    cb_ids = {}
    for name in si['interface_functions']:
        cid = 'aquaria_scriptinterface_callback_' + name.lower()
        cb_ids[name] = cid
        new_nodes.append({'id': cid, 'label': '%s() [script callback]' % name, 'file_type': 'concept',
                          'source_file': SI_FILE, 'source_location': None,
                          'rationale': 'Interface function: defined by scripts, called by C++ via Script::call/runScript.'})
    for rel, ln, name, how in ix['cpp_calls']:
        if name not in cb_ids:
            cb_ids[name] = 'aquaria_scriptinterface_callback_' + name.lower()
            new_nodes.append({'id': cb_ids[name], 'label': '%s() [script callback]' % name, 'file_type': 'concept',
                              'source_file': SI_FILE, 'source_location': None,
                              'rationale': 'Called from C++ via runScript but not in interfaceFunctions[].'})
        src = enclosing(rel, ln)
        if src:
            new_edges.append(edge(src, cb_ids[name], 'invokes_script_callback', rel, 'L%d' % ln, context=how))

    # script kinds
    kind_ids = {}
    for k, (label, why) in SCRIPT_KINDS.items():
        kid = 'scripts_kind_' + k
        kind_ids[k] = kid
        new_nodes.append({'id': kid, 'label': label, 'file_type': 'concept', 'source_file': 'files/scripts',
                          'source_location': None, 'rationale': why})
    for rel, ln, text in ix['cpp_opens']:
        k = opener_kind(rel, text)
        src = enclosing(rel, ln)
        if k and src:
            new_edges.append(edge(src, kind_ids[k], 'loads_scripts', rel, 'L%d' % ln))

    # Lua side
    lua_file_ids = {}
    for fn in ix['lua']:
        fid = file_node(fn)
        if fid is None:
            fid = re.sub(r'[^a-z0-9]+', '_', fn.lower().rsplit('.', 1)[0]).strip('_')
            new_nodes.append({'id': fid, 'label': fn.rsplit('/', 1)[-1], 'file_type': 'code', 'source_file': fn,
                              'source_location': 'L1'})
        lua_file_ids[fn] = fid
    uses_n = 0
    for fn, d in ix['lua'].items():
        fid = lua_file_ids[fn]
        new_edges.append(edge(fid, kind_ids[lua_kind(fn)], 'script_of_kind', fn, 'L1'))
        for nm, (c, ln) in d['uses'].items():
            if nm in ('dofile', 'loadfile'):
                continue
            cn = ix['api_name_to_c'][nm]
            new_edges.append(edge(fid, api_id(cn), 'uses_lua_api', fn, 'L%d' % ln, weight=float(c), lua_name=nm, count=c))
            uses_n += 1
        for nm, kind, ln in d['overrides']:
            cn = ix['api_name_to_c'][nm]
            rel = 'removes_lua_api' if kind == 'nil' else 'overrides_lua_api'
            new_edges.append(edge(fid, api_id(cn), rel, fn, 'L%d' % ln, lua_name=nm))
        for how, target, ln in d['includes']:
            tp = __import__('si_index').resolve_script_path(target)
            if tp and tp in lua_file_ids:
                new_edges.append(edge(fid, lua_file_ids[tp], 'includes', fn, 'L%d' % ln, context=how))
        for nm, ln in d['iface_defs']:
            impl = None
            for n in by_file.get(fn, []):
                if n.get('label') == nm + '()' and lineno(n.get('source_location')) == ln:
                    impl = n['id']
                    break
            new_edges.append(edge(impl or fid, cb_ids[nm], 'implements', fn, 'L%d' % ln))
    # legacy names provided by the compat layer as stubs/aliases
    for s in ix['compat']['stubs']:
        sid = 'compat_legacy_' + s['name'].lower()
        cur = ix['api_name_to_c'].get(s['name'])
        new_nodes.append({'id': sid, 'label': '%s (legacy, compat %s)' % (s['name'], s['kind']), 'file_type': 'code',
                          'source_file': s['file'], 'source_location': 'L%d' % s['line'], 'legacy_name': s['name'],
                          'stub_kind': s['kind'], 'also_current_api': bool(cur)})
        fid = lua_file_ids.get(s['file'])
        if fid:
            new_edges.append(edge(fid, sid, 'provides_compat_stub', s['file'], 'L%d' % s['line'], context=s['kind']))
        tgt = ix['api_name_to_c'].get(s['target'] or '')
        if tgt:
            new_edges.append(edge(sid, api_id(tgt), 'aliases', s['file'], 'L%d' % s['line']))
    print('overlay: %d API nodes, %d lua->API edges, %d compat stubs' % (len(F), uses_n, len(ix['compat']['stubs'])))

    ex['nodes'] += new_nodes
    ex['edges'] += new_edges
    ex.setdefault('hyperedges', [])
    for fam in si['generated_families']:
        ex['hyperedges'].append({
            'id': 'si_generated_%s' % fam['prefix'], 'label': '%s(%s, %s): %d generated %s_* functions' % (
                fam['macro'], fam['getter'], fam['prefix'], fam['count'], fam['prefix']),
            'nodes': [fam_ids.get(fam['prefix'], fam_ids['global']), 'aquaria_scriptinterface_luaapi_family_obj',
                      'aquaria_scriptinterface_luaapi_family_quad'],
            'relation': 'form', 'confidence': 'EXTRACTED', 'confidence_score': 1.0, 'source_file': SI_FILE})
    return ex


# ------------------------------------------------------------------ labels

def make_labels(G, communities):
    from graphify.analyze import god_nodes  # noqa: F401
    labels = {}
    deg = dict(G.degree())
    for cid, members in communities.items():
        attrs = [G.nodes[m] for m in members]
        fams = Counter(a.get('family') for a in attrs if a.get('cpp_symbol'))
        lua = Counter()
        for a in attrs:
            sf = (a.get('source_file') or '').replace('\\', '/')
            if sf.startswith('files/scripts/'):
                lua[lua_kind(sf)] += 1
        anchor = [ANCHOR_LABELS[m] for m in sorted(members, key=lambda m: -deg.get(m, 0)) if m in ANCHOR_LABELS]
        n = len(members)
        cbs = [m for m in members if m.startswith('aquaria_scriptinterface_callback_')]
        top_label = Counter(a.get('label') for a in attrs).most_common(1)[0]
        if cbs and top_label[1] >= 0.5 * n:
            labels[cid] = 'Script callback: %s implementations (%d)' % (top_label[0], top_label[1])
        elif sum(fams.values()) >= 0.4 * n and fams:
            top = [f for f, _ in fams.most_common(2)]
            labels[cid] = 'Lua API: ' + ' + '.join(('global' if f == 'global' else f + '_*') for f in top)
        elif sum(lua.values()) >= 0.5 * n:
            fnodes = [m for m in members if (G.nodes[m].get('label') or '').endswith('.lua')]
            fnodes.sort(key=lambda m: (-deg.get(m, 0), G.nodes[m]['label']))
            k = lua.most_common(1)[0][0]
            labels[cid] = '%s scripts (%d): %s' % (k.capitalize(), len(fnodes),
                                                   ', '.join(G.nodes[m]['label'][:-4] for m in fnodes[:2]))
        elif anchor:
            labels[cid] = anchor[0]
        else:
            files = Counter((G.nodes[m].get('source_file') or '?').replace('\\', '/') for m in members)
            f = files.most_common(1)[0][0]
            labels[cid] = f.rsplit('.', 1)[0].replace('/', ' / ') if f != '?' else (G.nodes[members[0]].get('label') or str(cid))
        labels[cid] = labels[cid][:60]
    cnt = Counter(labels.values())
    seen = Counter()
    for cid in sorted(labels, key=lambda c: -len(communities[c])):
        v = labels[cid]
        if cnt[v] > 1:
            seen[v] += 1
            if seen[v] > 1:
                labels[cid] = '%s (%d)' % (v, seen[v])
    return labels


# ------------------------------------------------------------------ generated docs

def write_api_index(ix):
    si = ix['si']
    F = si['functions']
    usage, ufiles, users = Counter(), Counter(), defaultdict(list)
    for fn, d in ix['lua'].items():
        for nm, (c, _) in d['uses'].items():
            cn = ix['api_name_to_c'].get(nm)
            if cn:
                usage[cn] += c
                ufiles[cn] += 1
    overrides = defaultdict(list)
    for fn, d in ix['lua'].items():
        for nm, kind, ln in d['overrides']:
            overrides[ix['api_name_to_c'][nm]].append('%s:%d (%s)' % (fn, ln, 'removed' if kind == 'nil' else 'overridden'))

    prefixes = Counter(n.split('_', 1)[0] for n in F if '_' in n)
    v11 = set(ix['compat']['v1_1'])

    def family(name):
        p = name.split('_', 1)[0] if '_' in name else None
        return p if p and prefixes[p] >= 3 else 'global'

    fams = defaultdict(list)
    for name, f in F.items():
        fams[family(name)].append((name, f))
    DOCS_GEN.mkdir(parents=True, exist_ok=True)
    out = ['# Lua API index (generated)', '',
           'Generated by `tools/graphify/rebuild.py` from `%s`. Do not edit; rerun the script.' % SI_FILE, '',
           'Columns: C++ line, kind (`luaFunc` = hand-written, `generated` = MAKE_*_FUNCS forwarder, `typecheck` = '
           'MakeTypeCheckFunc), first object getter (the type of arg 1), engine systems touched, return macros, '
           'other Lua names (aliases), use count / file count in `files/scripts`.', '',
           '**Not registered** (defined but missing from `luaFunctionTable`): ' +
           ', '.join('`%s` (L%d)' % (n, f['line']) for n, f in F.items()
                     if not f['registered'] and not f.get('special_registration')) + '.', '',
           '**Installed outside the table**: ' +
           ', '.join('`%s` as `%s` (L%d)' % (n, f['special_registration']['as'], f['special_registration']['line'])
                     for n, f in F.items() if f.get('special_registration')) + '.', '']
    out.append('## Families')
    out.append('')
    out.append('| family | functions | generated | used in scripts |')
    out.append('|---|---|---|---|')
    for fam, items in sorted(fams.items(), key=lambda kv: -len(kv[1])):
        out.append('| [`%s`](#%s) | %d | %d | %d |' % (fam, fam, len(items), sum(1 for _, f in items if f['kind'] == 'generated'),
                                                     sum(1 for n, _ in items if usage[n])))
    out.append('')
    for fam, items in sorted(fams.items(), key=lambda kv: -len(kv[1])):
        out.append('## %s' % fam)
        out.append('')
        gen = [n for n, f in items if f['kind'] == 'generated']
        if gen:
            gb = Counter(f['generated_by'] for _, f in items if f['kind'] == 'generated')
            out.append('%d functions generated by %s; each forwards to the `obj_*`/`quad_*` function of the same suffix '
                       '(see families `obj` and `quad`). Only hand-written ones and generated ones with aliases or '
                       'script uses are listed.' % (len(gen), ', '.join('`%s`' % g for g in gb)))
            out.append('')
        out.append('| name | line | kind | object | systems | returns | aliases | uses/files | notes |')
        out.append('|---|---|---|---|---|---|---|---|---|')
        for name, f in sorted(items, key=lambda t: t[0].lower()):
            if f['kind'] == 'generated' and not usage[name] and not f.get('aliases'):
                continue
            notes = []
            if not f['registered'] and not f.get('special_registration'):
                notes.append('**not registered**')
            if f.get('cond'):
                notes.append(' '.join(f['cond']))
            if f.get('forwards_to'):
                notes.append('→ ' + f['forwards_to'])
            elif f.get('forwards'):
                notes.append('calls ' + ', '.join(f['forwards']))
            if f.get('deprecated_aliases'):
                notes.append('deprecated alias: ' + ', '.join(f['deprecated_aliases']))
            if overrides.get(name):
                notes.append('Lua: ' + '; '.join(overrides[name][:3]))
            if f['registered'] and not any(r['lua'] in v11 for r in f['lua_names']):
                notes.append('post-1.1')
            out.append('| `%s` | %s | %s | %s | %s | %s | %s | %s | %s |' % (
                name, f.get('line') or '', f['kind'], f.get('object_type') or '', ', '.join(f.get('systems', [])[:3]),
                ', '.join(f.get('returns', [])), ', '.join(a for a in f.get('aliases', []) if a not in f.get('deprecated_aliases', [])),
                '%d/%d' % (usage[name], ufiles[name]) if usage[name] else '', '; '.join(notes)))
        out.append('')
    (DOCS_GEN / 'lua-api-index.md').write_text('\n'.join(out) + '\n', encoding='utf-8')

    slim = {
        'file': si['file'], 'regions': si['regions'], 'sections': si['sections'],
        'interface_functions': si['interface_functions'], 'enum_ranges': si['enum_ranges'],
        'generated_families': si['generated_families'], 'methods': si['methods'],
        'constants': [{'name': c, 'line': l} for c, l, _ in si['constants']],
        'functions': {n: {k: v for k, v in f.items() if k != 'name'} for n, f in F.items()},
        'lua_name_to_cpp': ix['api_name_to_c'],
        'lua_usage': {n: {'uses': usage[n], 'files': ufiles[n]} for n in F if usage[n]},
        'lua_overrides': overrides,
        'cpp_callback_sites': [{'file': a, 'line': b, 'callback': c, 'via': d} for a, b, c, d in ix['cpp_calls']],
        'compat_stubs': ix['compat']['stubs'],
        'post_v1_1': sorted(n for n, f in F.items() if f['registered'] and not any(r['lua'] in v11 for r in f['lua_names'])),
        'cpp_script_openers': [{'file': a, 'line': b, 'code': c} for a, b, c in ix['cpp_opens']],
    }
    (OUT / 'scriptinterface_index.json').write_text(json.dumps(slim, indent=1, ensure_ascii=False), encoding='utf-8')


# ------------------------------------------------------------------ main

def main():
    os.chdir(ROOT)
    if importlib.util.find_spec('graphify') is None:
        exe = find_graphify_python()
        if exe is None:
            sys.exit('graphify not found. Install it (e.g. `uv tool install graphifyy`) or set GRAPHIFY_PYTHON to the '
                     'Python interpreter that has it.')
        sys.exit(subprocess.run([exe, str(HERE / 'rebuild.py')], check=False).returncode)

    from graphify.watch import _rebuild_lock
    OUT.mkdir(exist_ok=True)
    with _rebuild_lock(OUT, blocking=True):
        rebuild()


def rebuild():
    from graphify.analyze import god_nodes, suggest_questions, surprising_connections
    from graphify.build import build_from_json
    from graphify.cluster import cluster, score_all
    from graphify.export import to_json
    from graphify.report import generate

    ix = build_index()
    write_api_index(ix)
    det, ex = run_extraction()
    ex = apply_overlay(ex, ix)

    G = build_from_json(ex, root='.', directed=False)
    communities = cluster(G)
    cohesion = score_all(G, communities)
    labels = make_labels(G, communities)
    gods = god_nodes(G)
    surprises = surprising_connections(G, communities)
    questions = suggest_questions(G, communities, labels)
    cost = OUT / 'cost.json'
    tok = {'input': 0, 'output': 0}
    if cost.exists():
        c = json.loads(cost.read_text(encoding='utf-8'))
        tok = {'input': c.get('total_input_tokens', 0), 'output': c.get('total_output_tokens', 0)}
    gj = OUT / 'graph.json'
    if gj.exists():
        gj.unlink()  # the overlay changes node counts; skip graphify's shrink guard deliberately
    to_json(G, communities, str(gj), community_labels=labels)
    report = generate(G, communities, cohesion, labels, gods, surprises, det, tok, '.', suggested_questions=questions)
    (OUT / 'GRAPH_REPORT.md').write_text(report, encoding='utf-8')
    (OUT / '.graphify_labels.json').write_text(json.dumps({str(k): v for k, v in labels.items()}, ensure_ascii=False), encoding='utf-8')

    from graphify.cli import _stamped_manifest_files
    from graphify.detect import save_manifest
    corpus = det['files']
    save_manifest(_stamped_manifest_files(corpus, ex, Path('.')), root='.', scan_corpus={f for fl in corpus.values() for f in fl})

    print('graph: %d nodes, %d edges, %d communities' % (G.number_of_nodes(), G.number_of_edges(), len(communities)))
    subprocess.run([sys.executable, '-m', 'graphify', 'export', 'html'], check=False)


if __name__ == '__main__':
    main()
