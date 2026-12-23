#ifndef GAMESTRUCTS_H
#define GAMESTRUCTS_H

#include <vector>
#include <string>
#include "Vector.h"
#include "GameEnums.h"

class Path;

const int MAX_INGREDIENT_AMOUNT = 8;


struct EmoteEntry
{
	EmoteEntry()
	{
		index = -1; variations = 0;
	}
	int index;
	std::string name;
	int variations;
};

struct GemData
{
	GemData() { canMove=false; blink = false; global = false; isPlayer = false; id = -1; }
	std::string name;
	std::string userString;
	std::string mapName;
	Vector pos;
	bool canMove;
	bool blink; // not saved on older versions
	bool global; // local gems use their parent container's coordinate system, global gems are placed directly on the map screen
	bool isPlayer;
	int id; // used to identify a gem via scripts
};

struct BeaconData
{
	BeaconData(){ index=-1; on=0; }
	int index;
	Vector pos,color;
	bool on;
};


struct PetData
{
	std::string namePart;
};

struct TreasureDataEntry
{
	TreasureDataEntry() { sz = 1; use = 0;}
	std::string gfx;
	float sz;
	int use;
};

struct FoodSortOrder
{
	FoodSortOrder(IngredientType t, IngredientEffectType et = IET_NONE, std::string name="", int effectAmount=0)
	{ type = t; effectType = et; this->name = name; this->effectAmount=effectAmount;}
	FoodSortOrder() { type = IT_NONE; effectType = IET_NONE; }
	std::string name;
	IngredientType type;
	IngredientEffectType effectType;
	int effectAmount;
};

struct EatData
{
	EatData() { ammoUnitSize=getUnits=1; health=0; ammo=1;}
	std::string name, shot;
	int ammoUnitSize, getUnits, ammo;
	float health;
};

struct PECue
{
	PECue(std::string name, Vector pos, float rot, float t, int layer, float follow)
		: name(name), pos(pos), rot(rot), t(t), layer(layer), follow(follow) {}
	std::string name;
	Vector pos;
	float rot;
	float t;
	int layer;
	float follow;
};

struct RecipeType
{
	RecipeType(IngredientType type, const std::string &typeName) : type(type), amount(1) { this->typeName = typeName; }
	RecipeType() { amount = 1; type = IT_NONE; }
	IngredientType type;
	int amount;
	std::string typeName;
};

struct RecipeName
{
	RecipeName(const std::string &name) : name(name), amount(1) {}
	RecipeName() : amount(1) {}
	std::string name;
	int amount;
};

class Recipe
{
public:
	Recipe();
	std::vector<RecipeType> types;
	std::vector<RecipeName> names;
	std::string result;
	std::string resultDisplayName;

	int index;


	void addName(const std::string &name);
	void addType(IngredientType type, const std::string &typeName);
	void clear();
};


typedef std::vector<int> SongNotes;

struct Song
{
	Song() { index=0; script=0; }
	int index;
	SongNotes notes;
	int script;
};

struct EmoteData
{
	void load(const std::string &file);

	std::vector<EmoteEntry> emotes;
};

class EmoteState
{
public:
	EmoteState();
	void playSfx(size_t index);
	void update(float dt);

private:
	float emoteTimer;
	int lastVariation;
};

struct IngredientEffect
{
	IngredientEffect() : magnitude(0), type(IET_NONE) {}
	float magnitude;
	IngredientEffectType type;
	std::string string;
};

class IngredientData
{
public:
	IngredientData(const std::string &name, const std::string &gfx, IngredientType type);
	const std::string name, gfx;
	const IngredientType type;
	int id; // index in GameData::ingredients (stable, old save data formats depend on this!)
	int maxAmount;
	bool rotKind;
	bool hasIET(IngredientEffectType iet) const;
	std::string getTexture() const;

	typedef std::vector<IngredientEffect> IngredientEffects;
	IngredientEffects effects;
private:
	// ensure that IngredientData instances are never copied:
	IngredientData(const IngredientData&);
	const IngredientData& operator=(const IngredientData&);
};
typedef std::vector<const IngredientData*> IngredientDatas;

struct IngredientAmount
{
	IngredientAmount() : amount(0), held(0) {}
	int amount; // in inventory
	int held; // in the cooking slots
};

struct UnderWaterResult
{
	bool uw;
	Path *waterbubble;
};

class ObsRow
{
public:
	inline ObsRow(unsigned tx, unsigned ty, unsigned len)
		: tx(tx), ty(ty), len(len) {}
	unsigned tx, ty, len;
};

class EntityClass
{
public:
	EntityClass(std::string name, bool script=false, int idx=-1, std::string prevGfx="", float prevScale=1)
		: name(name), prevScale(prevScale), prevGfx(prevGfx), script(script), idx(idx) {}
	std::string name;
	float prevScale;
	std::string prevGfx;
	bool script;
	int idx;
};

struct EntityGroupEntity
{
	std::string name;
	std::string gfx;
};

typedef std::vector<EntityGroupEntity> EntityGroupEntities;

struct EntityGroup
{
	std::string name;
	EntityGroupEntities entities;
};

typedef std::vector<EntityGroup> EntityGroups;

#endif
