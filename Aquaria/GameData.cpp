#include "GameData.h"
#include "DSQ.h"
#include "Game.h"
#include "ReadXML.h"
#include "ttvfs_stdio.h"

#include <tinyxml2.h>
using namespace tinyxml2;

GameData gamedata;

GameData::GameData()
	: v(gameplayVars)
{
}

GameData::~GameData()
{
	clearIngredientData();
}

void GameData::load()
{
	loadGameplayVariables();
	loadStringBank();
	loadTreasureData();
	loadIngredientData();
	loadPetData();
	loadSongBank();
	loadEatBank();
	loadTileEffects();
	loadEmoteData();
	loadSpeedTypes();
	loadEntityTypeList();
}

void GameData::loadGameplayVariables()
{
	if(!gameplayVars.load(getDataFileName("variables.txt", LOAD_CHECKMOD)))
		exit_error(stringbank.get(2017));
}

bool GameplayVariables::load(const std::string& path)
{
	InStream inFile(path);
	if(!inFile)
		return false;

	std::string s;
	inFile >> s >> maxSlowSwimSpeed;
	inFile >> s >> maxSwimSpeed;
	inFile >> s >> maxBurstSpeed;
	inFile >> s >> maxDodgeSpeed;
	inFile >> s >> maxWallJumpSpeed;
	inFile >> s >> maxWallJumpBurstSpeed;
	inFile >> s >> maxDreamWorldSpeed;
	inFile >> s >> jumpVelocityMod;
	inFile >> s >> zoomStop;
	inFile >> s >> zoomMove;
	inFile >> s >> autoSaveTime;
	inFile >> s >> autoSaveFiles;
	inFile >> s >> afterEffectsXDivs;
	inFile >> s >> afterEffectsYDivs;
	inFile >> s >> unusedFPSSmoothing;
	inFile >> s >> frictionForce;
	inFile >> s >> maxSpringSpeed;
	inFile >> s >> springTime;
	inFile >> s >> grabSpringPlantVelCap;
	inFile >> s >> dodgeTime;
	inFile >> s >> entityDamageTime;
	inFile >> s >> pushTime;
	inFile >> s >> avatarDamageTime;
	inFile >> s >> zoomNaija;
	inFile >> s >> maxOutOfWaterSpeed;
	inFile >> s >> defaultCameraLerpDelay;

	inFile.close();
	return true;
}

void GameData::loadTreasureData()
{
	treasureData.clear();

	std::string file = getDataFileName("treasures.txt", LOAD_CHECKMOD);
	std::string line, gfx;
	int num, use;
	float sz;

	debugLog("Load treasures: " + file);
	InStream in2(file.c_str());
	while (std::getline(in2, line))
	{
		SimpleIStringStream is(line.c_str(), SimpleIStringStream::REUSE);
		is >> num >> gfx >> sz >> use;
		if (sz == 0)
			sz = 1;
		TreasureDataEntry d;
		d.gfx = gfx;
		d.sz = sz;
		d.use = use;
		treasureData[num] = d;
	}
	in2.close();
}

void GameData::clearIngredientData()
{
	for (IngredientDatas::iterator i = ingredientData.begin(); i != ingredientData.end(); ++ i)
	{
		delete *i;
	}
	ingredientData.clear();
}

// data/ for base game, mod root for mods
std::string GameData::getDataFileName(const char* fn, unsigned loadflags, const char *modprefix) const
{
	if(!dsq->mod.isActive())
		loadflags &= ~LOAD_CHECKMOD;

	std::string path, modpath;
	for(;;)
	{
		if(loadflags & LOAD_CHECKMOD)
		{
			modpath = dsq->mod.getPath();
			if(modprefix)
			{
				modpath += modprefix;
				modpath += '/';
			}
			path = modpath + fn;
		}
		else
		{
			modpath.clear();
			path = std::string("data/") + fn;
		}

		if(loadflags & LOAD_LOCALISE)
			path = localisePath(path, modpath);

		// Not loading from a mod? The file must exist, nothing else to do here
		if(!(loadflags & LOAD_CHECKMOD))
			break;

		if(exists(path))
			break;

		// Try once more in the base game data if we just tried to load from mod data
		loadflags &= ~LOAD_CHECKMOD; 
	}

	return path;
}

void GameData::loadIngredientData()
{
	clearIngredientData();
	ingredientDisplayNames.clear();
	recipes.clear();

	loadIngredientDisplayNames("data/ingredientnames.txt");

	std::string fname = localisePath("data/ingredientnames.txt");
	loadIngredientDisplayNames(fname);

	if(dsq->mod.isActive())
	{
		fname = localisePath(dsq->mod.getPath() + "ingredientnames.txt", dsq->mod.getPath());
		loadIngredientDisplayNames(fname);
	}

	if(dsq->mod.isActive())
	{
		//load mod ingredients
		loadIngredientData(dsq->mod.getPath() + "ingredients.txt");
	}

	//load ingredients for the main game
	if(ingredientData.empty() && recipes.empty())
	{
		loadIngredientData("data/ingredients.txt");
	}
}

void GameData::loadIngredientData(const std::string &file)
{
	debugLog("Load ingredient data: " + file);

	std::string line, name, gfx, type, effects;

	clearIngredientData();
	recipes.clear();

	InStream in(file.c_str());

	bool recipes = false;
	bool extradata = false;
	while (std::getline(in, line))
	{
		std::istringstream inLine(line);

		inLine >> name;

		if (name == "==Recipes==")
		{
			recipes = true;
			break;
		}
		else if(name == "==Extra==")
		{
			extradata = true;
			break;
		}
		inLine >> gfx >> type;

		std::getline(inLine, effects);

		IngredientData *data = new IngredientData(name, gfx, getIngredientTypeFromName(type));

		if (!effects.empty())
		{
			size_t p1 = effects.find("(");
			size_t p2 = effects.find(")");
			if (p1 != std::string::npos && p2 != std::string::npos)
			{
				effects = effects.substr(p1+1, p2-(p1+1));
				std::istringstream fxLine(effects);
				std::string bit;
				while (fxLine >> bit)
				{
					IngredientEffect fx;

					if (bit.find("eat:") != std::string::npos)
					{
						int pos = bit.find(':')+1;
						fx.string = bit.substr(pos, bit.size()-pos);
						fx.type = IET_EAT;
					}
					else if (bit.find("yum") != std::string::npos)
					{
						fx.type = IET_YUM;
					}
					else if (bit.find("petpower") != std::string::npos)
					{
						fx.type = IET_PETPOWER;
					}
					else if (bit.find("web") != std::string::npos)
					{
						fx.type = IET_WEB;
					}
					else if (bit.find("energy") != std::string::npos)
					{
						fx.type = IET_ENERGY;
					}
					else if (bit.find("poison") != std::string::npos)
					{
						fx.type = IET_POISON;
					}
					else if (bit.find("blind") != std::string::npos)
					{
						fx.type = IET_BLIND;
					}
					else if (bit.find("allstatus") != std::string::npos)
					{
						fx.type = IET_ALLSTATUS;
					}
					else if (bit.find("maxhp") != std::string::npos)
					{
						fx.type = IET_MAXHP;
					}
					else if (bit.find("invincible") != std::string::npos)
					{
						fx.type = IET_INVINCIBLE;
					}
					else if (bit.find("trip") != std::string::npos)
					{
						fx.type = IET_TRIP;
					}
					else if (bit.find("defense") != std::string::npos)
					{
						fx.type = IET_DEFENSE;
					}
					else if (bit.find("speed") != std::string::npos)
					{
						fx.type = IET_SPEED;
					}
					else if (bit.find("random") != std::string::npos)
					{
 						fx.type = IET_RANDOM;
					}
					else if (bit.find("bite") != std::string::npos)
					{
						fx.type = IET_BITE;
					}
					else if (bit.find("fishPoison") != std::string::npos)
					{
						fx.type = IET_FISHPOISON;
					}
					else if (bit.find("regen") != std::string::npos)
					{
						fx.type = IET_REGEN;
					}
					else if (bit.find("light") != std::string::npos)
					{
						fx.type = IET_LIGHT;
					}
					else if (bit.find("hp") != std::string::npos)
					{
						fx.type = IET_HP;
					}
					else if (bit.find("li") != std::string::npos)
					{
						fx.type = IET_LI;
					}
					else if (bit.find("script") != std::string::npos)
					{
						fx.type = IET_SCRIPT;
					}

					size_t c = 0;
					while (c < bit.size())
					{
						if (bit[c] == '+')
							fx.magnitude += 1;
						else if (bit[c] == '-')
							fx.magnitude -= 1;
						else if (bit[c] == '~')
							fx.magnitude += 0.1f;
						c++;
					}
					data->effects.push_back(fx);
				}
			}
		}

		data->id = (int)ingredientData.size();
		ingredientData.push_back(data);
	}

	if(extradata)
	{
		while (std::getline(in, line))
		{
			SimpleIStringStream inLine(line.c_str(), SimpleIStringStream::REUSE);
			int maxAmount = MAX_INGREDIENT_AMOUNT;
			int rotKind = 1;
			inLine >> name >> maxAmount >> rotKind;
			if (name == "==Recipes==")
			{
				recipes = true;
				break;
			}
			IngredientData *data = (IngredientData*)getIngredientDataByName(name);
			if(!data)
			{
				errorLog("Specifying data for undefined ingredient: " + name);
				continue;
			}

			data->maxAmount = maxAmount;
			data->rotKind = rotKind;
		}
	}

	if (recipes)
	{
		bool quitNext = false;

		int index=0;
		Recipe r;
		while (in >> name)
		{
			if (name == "+")
			{
				continue;
			}
			else if (name == "=")
			{
				quitNext = true;
				continue;
			}
			else
			{
				if (quitNext)
				{
					r.result = name;
					r.resultDisplayName = getIngredientDisplayName(name);
				}
				else
				{
					IngredientType it = getIngredientTypeFromName(name);
					if (it == IT_NONE)
					{
						r.addName(name);
					}
					else
					{
						r.addType(it, name);
					}
				}
			}

			if (quitNext)
			{
				r.index = index;
				this->recipes.push_back(r);
				r.clear();
				quitNext = false;
				index++;
			}
		}
	}
	in.close();
}

void GameData::loadIngredientDisplayNames(const std::string& file)
{
	debugLog("Load ingredient display names: " + file);
	InStream in(file);
	if (!in)
		return;

	std::string line, name, text;
	while (std::getline(in, line))
	{
		size_t pos = line.find(' ');
		if (pos == std::string::npos)
			continue;
		name = line.substr(0, pos);
		text = line.substr(pos + 1);
		ingredientDisplayNames[name] = text;
	}
}

void GameData::loadIntoSongBank(const std::string &file)
{
	debugLog("Load songbank: " + file);
	if(!exists(file))
		return;

	XMLDocument doc;
	XMLError err = readXML(file, doc);
	if(err == XML_ERROR_EMPTY_DOCUMENT)
		return;
	if(err != XML_SUCCESS)
	{
		errorLog("Failed to load song bank: Malformed XML");
		return;
	}

	XMLElement *song = doc.FirstChildElement("Song");
	while (song)
	{
		Song s;

		if (song->Attribute("notes"))
		{
			std::string strng = song->Attribute("notes");
			std::istringstream is(strng);
			int note = 0;
			while (is >> note)
			{
				s.notes.push_back(note);
			}
		}

		if (song->Attribute("script"))
		{
			s.script = atoi(song->Attribute("script"));
		}

		int slot = -1;
		if (song->Attribute("slot"))
		{
			slot = atoi(song->Attribute("slot"));
			if (slot != -1)
			{
				if (song->Attribute("description"))
				{
					songSlotDescriptions[slot] = song->Attribute("description");
				}
				if (song->Attribute("vox"))
				{
					songSlotVox[slot] = song->Attribute("vox");
				}
			}
		}
		int idx = atoi(song->Attribute("idx"));
		songBank[idx] = s;
		if (slot != -1)
		{
			songSlotsToType[slot] = idx;
			songTypesToSlot[idx] = slot;
		}
		if (song->Attribute("name"))
		{
			songSlotNames[slot] = song->Attribute("name");
		}
		song = song->NextSiblingElement("Song");
	}
}

void GameData::loadSongBank()
{
	songSlotDescriptions.clear();
	songSlotVox.clear();
	songSlotsToType.clear();
	songTypesToSlot.clear();
	songSlotNames.clear();
	songBank.clear();

	// base: data/stongs.xml
	// mods: <moddir>/scripts/songs.xml
	loadIntoSongBank(getDataFileName("songs.xml", LOAD_CHECKMOD, "scripts"));
}

void GameData::loadEatBank()
{
	eats.clear();

	std::string file = getDataFileName("eats.txt", LOAD_CHECKMOD);

	debugLog("Load eats: " + file);
	InStream inf(file.c_str());

	EatData curData;
	std::string read;
	while (inf >> read)
	{
		if (read.find(':')!=std::string::npos)
		{
			if (!curData.name.empty())
			{
				eats.push_back(curData);
				debugLog("added eats: " + curData.name);
			}
			std::string name = read.substr(1, read.length());
			EatData e;
			curData = e;
			curData.name = name;
		}
		else
		{
			if (!read.empty())
			{
				std::string eq, data;
				inf >> eq;
				std::getline(inf, data);
				std::istringstream is(data);
				if (read == "Shot")
				{
					is >> curData.shot;
				}
				else if (read == "AmmoUnitSize")
				{
					is >> curData.ammoUnitSize;
					curData.ammo = curData.ammoUnitSize;
				}
				else if (read == "GetUnits")
				{
					is >> curData.getUnits;
				}
				else if (read == "Health")
				{
					is >> curData.health;
				}
			}
		}
	}
	inf.close();
}

void GameData::loadPetData()
{
	debugLog("Load pet data...");
	petData.clear();
	InStream in(getDataFileName("pets.txt", LOAD_CHECKMOD));
	std::string read;
	while (std::getline(in, read))
	{
		int num=0;
		PetData p;
		std::istringstream is(read);
		is >> num >> p.namePart;
		petData.push_back(p);
	}
	in.close();
}

void GameData::loadEmoteData()
{
	emoteData.load(getDataFileName("naijaemote.txt", LOAD_CHECKMOD));
}

void GameData::loadSpeedTypes()
{
	speedTypes.clear();

	debugLog("Load speedtypes...");
	InStream inFile(getDataFileName("speedtypes.txt", LOAD_CHECKMOD));
	int n;
	float spd;
	while (inFile >> n)
	{
		inFile >> spd;
		speedTypes.push_back(spd);
	}
}

void GameData::loadEntityTypeList()
// and group list!
{
	entityTypeList.clear();
	InStream in("scripts/entities/entities.txt");
	std::string line;
	if(!in)
	{
		exit_error(stringbank.get(2008).c_str());
	}
	while (std::getline(in, line))
	{
		std::string name, prevGfx;
		int idx;
		float scale;
		std::istringstream is(line);
		is >> idx >> name >> prevGfx >> scale;
		entityTypeList.push_back(EntityClass(name, 1, idx, prevGfx, scale));
	}
	in.close();

	entityGroups.clear();

	std::string fn = "scripts/entities/entitygroups.txt";
	if (dsq->mod.isActive())
	{
		fn = dsq->mod.getPath() + "entitygroups.txt";
	}

	InStream in2(fn.c_str());

	size_t curGroup=0;
	while (std::getline(in2, line))
	{
		if (line.find("GROUP:")!=std::string::npos)
		{
			line = line.substr(6, line.size());
			//debugLog("****** NEWGROUP: " + line);
			EntityGroup newGroup;
			newGroup.name = line;
			//entityGroups[line] = newGroup;
			//
			entityGroups.push_back(newGroup);
			curGroup = entityGroups.size()-1;
		}
		else if (!line.empty())
		{
			EntityGroupEntity ent;
			std::istringstream is(line);
			std::string addLine, graphic;
			is >> ent.name >> ent.gfx;
			stringToLower(ent.name);
			//debugLog("**adding: " + addLine);
			entityGroups[curGroup].entities.push_back(ent);
		}
	}
	in2.close();

	game->sceneEditor.entityPageNum = 0;
	//game->sceneEditor.page = entityGroups.begin();
}

void GameData::loadTileEffects()
{
	dsq->tilemgr.loadTileEffects(getDataFileName("elementeffects.txt", LOAD_CHECKMOD).c_str());
}

void GameData::loadStringBank()
{
	stringbank.clear();

#define BANKSTRING(id, str) stringbank.set(id, str)
#include "StringBank_gen.h"
#undef BANKSTRING

	const unsigned loadflags[] =
	{
		LOAD_BASE_ONLY,
		LOAD_LOCALISE,
		LOAD_CHECKMOD,
		LOAD_CHECKMOD | LOAD_LOCALISE
	};

	// These are all loaded to accumulate.
	// If some entries in these are missing, the default (or already existing entry) for each is taken.
	std::string fn, prev;
	for(size_t i = 0; i < Countof(loadflags); ++i)
	{
		fn = getDataFileName("stringbank.txt", loadflags[i]);
		if(fn != prev)
		{
			prev = fn;
			stringbank.load(fn);
		}
	}
}

const IngredientData *GameData::getIngredientDataByName(const std::string &name) const
{
	for (size_t i = 0; i < ingredientData.size(); i++)
	{
		if (nocasecmp(ingredientData[i]->name, name)==0)
			return ingredientData[i];
	}
	return 0;
}

const IngredientData *GameData::getIngredientDataById(int id) const
{
	size_t idx = (size_t)id;
	return idx < ingredientData.size() ? ingredientData[idx] : NULL;
}

size_t GameData::getIngredientDataSize() const
{
	return ingredientData.size();
}

IngredientType GameData::getIngredientTypeFromName(const std::string &name) const
{
	if (name == "Meat")
		return IT_MEAT;
	else if (name == "Oil")
		return IT_OIL;
	else if (name == "Egg")
		return IT_EGG;
	else if (name == "Part")
		return IT_PART;
	else if (name == "Bone")
		return IT_BONE;
	else if (name == "Shell")
		return IT_SHELL;
	else if (name == "Tentacle")
		return IT_TENTACLE;
	else if (name == "Berry")
		return IT_BERRY;
	else if (name == "Leaf")
		return IT_LEAF;
	else if (name == "Poultice")
		return IT_POULTICE;
	else if (name == "IceChunk")
		return IT_ICECHUNK;
	else if (name == "Bulb")
		return IT_BULB;
	else if (name == "Roll")
		return IT_ROLL;
	else if (name == "Soup")
		return IT_SOUP;
	else if (name == "Cake")
		return IT_CAKE;
	else if (name == "IceCream")
		return IT_ICECREAM;
	else if (name == "Loaf")
		return IT_LOAF;
	else if (name == "PerogiType")
		return IT_PEROGI;
	else if (name == "Mushroom")
		return IT_MUSHROOM;
	else if (name == "Anything")
		return IT_ANYTHING;
	else if (name.length() && isdigit(name[0]))
		return (IngredientType)atoi(name.c_str());

	return IT_NONE;
}

std::string GameData::getIngredientDisplayName(const std::string& name) const
{
	IngredientNameMap::const_iterator it = ingredientDisplayNames.find(name);
	if (it != ingredientDisplayNames.end())
		return it->second;

	return splitCamelCase(name);
}

std::string GameData::getIngredientGfx(const std::string &name) const
{
	const IngredientData *i = getIngredientDataByName(name);
	return i ? i->gfx : "";
}

std::string GameData::getIngredientTexture(const std::string& name) const
{
	const IngredientData *i = getIngredientDataByName(name);
	return i ? i->getTexture() : "";
}

const Song *GameData::getSongByIndex(int idx) const
{
	SongMap::const_iterator it = songBank.find(idx);
	return it != songBank.end() ? &it->second : 0;
}

int GameData::getSongTypeBySlot(size_t slot) const
{
	std::map<int, int>::const_iterator it = songSlotsToType.find(slot);
	return it != songSlotsToType.end() ? it->second : 0;
}

int GameData::getSongSlotByType(int type) const
{
	std::map<int, int>::const_iterator it = songTypesToSlot.find(type);
	return it != songTypesToSlot.end() ? it->second : 0;
}

std::string GameData::getSongNameBySlot(int slot) const
{
	std::map<int, std::string>::const_iterator it = songSlotNames.find(slot);
	return it != songSlotNames.end() ? it->second : "";
}

std::string GameData::getDescriptionForSongSlot(int songSlot) const
{
	std::map<int, std::string>::const_iterator it = songSlotDescriptions.find(songSlot);
	return it != songSlotDescriptions.end() ? it->second : "";
}

std::string GameData::getVoxForSongSlot(int songSlot) const
{
	std::map<int, std::string>::const_iterator it = songSlotVox.find(songSlot);
	return it != songSlotVox.end() ? it->second : "";
}

const EatData *GameData::getEatData(const std::string &name) const
{
	for (size_t i = 0; i < eats.size(); i++)
	{
		if (eats[i].name == name)
			return &eats[i];
	}
	return 0;
}

TreasureDataEntry GameData::getTreasureData(int idx) const
{
	TreasureData::const_iterator it = treasureData.find(idx);
	return it != treasureData.end() ? it->second : TreasureDataEntry();
}

const PetData *GameData::getPetData(size_t idx) const
{
	if (idx >= petData.size())
	{
		std::ostringstream os;
		os << "getPetData(" << idx << ") index out of range";
		debugLog(os.str());
		return 0;

	}

	return &petData[idx];
}

float GameData::getSpeedType(size_t speedType) const
{
	if (speedType >= speedTypes.size())
	{
		std::ostringstream os;
		os << "speedType: " << speedType << " out of range";
		debugLog(os.str());
		return 0;
	}
	return speedTypes[speedType];
}

const EntityClass *GameData::getEntityClassForEntityType(const std::string &type) const
{
	for (size_t i = 0; i < entityTypeList.size(); i++)
	{
		if (nocasecmp(entityTypeList[i].name, type)==0)
			return &entityTypeList[i];
	}
	return 0;
}

int GameData::getIdxForEntityType(const std::string& type) const
{
	for (size_t i = 0; i < entityTypeList.size(); i++)
	{
		if (nocasecmp(entityTypeList[i].name, type)==0)
			return entityTypeList[i].idx;
	}
	return -1;
}


std::string GameData::getAllIEString(const IngredientData& data) const
{
	std::ostringstream os;

	for (size_t i = 0; i < data.effects.size(); i++)
	{
		os << getIEString(data, i) << "\n";
	}

	return os.str();
}


std::string GameData::getIEString(const IngredientData& data, size_t i) const
{
	if (i >= data.effects.size()) return "";

	IngredientEffect fx = data.effects[i];
	IngredientEffectType useType = fx.type;

	std::ostringstream os;

	switch(useType)
	{
	case IET_HP:
		if (fx.magnitude > 0)
		{
			std::ostringstream os;
			os << stringbank.get(200) << " ";
			os << stringbank.get(100) << " ";
			os << fx.magnitude;
			return os.str();
		}
		else
		{
			std::ostringstream os;
			os << stringbank.get(200) << " ";
			os << stringbank.get(101) << " ";
			os << fabsf(fx.magnitude);
			return os.str();
		}
	// break;
	case IET_MAXHP:
		return stringbank.get(201);
	// break;
	case IET_DEFENSE:
		os << stringbank.get(202);
		os << " " << fx.magnitude << " " << stringbank.get(205) << " " << defenseTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_SPEED:
		os << stringbank.get(204) << " " << fx.magnitude;
		os << " " << stringbank.get(205) << " " << speedTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_REGEN:
		os << stringbank.get(206) << " " << fx.magnitude;
		return os.str();
	// break;
	case IET_TRIP:
		return stringbank.get(207);
	// break;
	case IET_EAT:
		return stringbank.get(208);
	// break;
	case IET_BITE:
		os << stringbank.get(209);
		os << " " << stringbank.get(205) << " " << biteTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_FISHPOISON:
		os << stringbank.get(217);
		os << " " << stringbank.get(205) << " " << fishPoisonTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_INVINCIBLE:
		os << stringbank.get(210);
		os << " " << stringbank.get(205) << " " << (fx.magnitude*5) << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_ENERGY:
		os << stringbank.get(211) << " " << fx.magnitude;
		os << " " << stringbank.get(205) << " " << energyTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_BLIND:
		return stringbank.get(212);
	// break;
	case IET_POISON:
		if (fx.magnitude < 0)
			return stringbank.get(213);
		else
			return stringbank.get(214);
	// break;
	case IET_YUM:
		return stringbank.get(215);
	// break;
	case IET_WEB:
		os << stringbank.get(219);
		os << " " << stringbank.get(205) << " " << webTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_ALLSTATUS:
		return stringbank.get(218);
	// break;
	case IET_PETPOWER:
		os << stringbank.get(216);
		os << " " << stringbank.get(205) << " " << petPowerTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_LIGHT:
		os << stringbank.get(220);
		os << " " << stringbank.get(205) << " " << lightTime << " " << stringbank.get(203);
		return os.str();
	// break;
	case IET_LI:
		return stringbank.get(227);
	// break;
	case IET_SCRIPT:
		if(game->cookingScript)
		{
			std::string ret = "";
			game->cookingScript->call("getIngredientEffectString", data.name.c_str(), &ret);
			return ret;
		}
	break;
	case IET_NONE:
	case IET_RANDOM:
	case IET_MAX:
		break;
	}

	return "";
}
