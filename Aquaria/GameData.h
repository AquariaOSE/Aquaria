#ifndef AQUARIA_GAMEDATA_H
#define AQUARIA_GAMEDATA_H

#include <map>
#include <string>
#include <vector>
#include "GameEnums.h"
#include "GameStructs.h"

enum GameEffectTimes
{
	webBitTime		= 2,
	defenseTime		= 15,
	speedTime		= 30,
	biteTime		= 30,
	fishPoisonTime	= 30,
	energyTime		= 45,
	webTime			= 8,
	petPowerTime	= 30,
	lightTime		= 60
};

class GameplayVariables
{
public:
	int maxSlowSwimSpeed, maxSwimSpeed, maxBurstSpeed, maxDodgeSpeed, maxWallJumpSpeed, maxWallJumpBurstSpeed;
	int maxDreamWorldSpeed;
	int autoSaveTime, autoSaveFiles;
	int afterEffectsXDivs, afterEffectsYDivs;
	int frictionForce, maxSpringSpeed;
	int grabSpringPlantVelCap;
	float springTime;
	float zoomStop, zoomMove, zoomNaija;
	float jumpVelocityMod;
	float dodgeTime;
	float initialId, initialEgo, initialSuperEgo;
	int unusedFPSSmoothing;
	float defaultCameraLerpDelay;
	int maxOutOfWaterSpeed;
	float entityDamageTime, pushTime, avatarDamageTime;
	bool load(const std::string& path);
};

// Holds any external data the game loads on startup

class GameData
{
public:
	typedef std::vector<Recipe> Recipes;
	typedef std::vector<EntityClass> EntityTypeList;

	GameData();
	~GameData();

	// Invalidates all pointers to the previous data and clears all tiles.
	// Call Continuity::reset() afterwards, or use Continuity::reloadGameData() instead to keep the progress.
	void load();

	const IngredientData *getIngredientDataByName(const std::string &name) const;
	const IngredientData *getIngredientDataById(int id) const;
	size_t getIngredientDataSize() const;
	IngredientType getIngredientTypeFromName(const std::string &name) const;
	std::string getIngredientDisplayName(const std::string& name) const;
	std::string getIngredientGfx(const std::string &name) const;
	std::string getIngredientTexture(const std::string &name) const; // includes path; fallback if invalid

	std::string getIEString(const IngredientData& data, size_t i) const;
	std::string getAllIEString(const IngredientData& data) const;

	const Recipes& getRecipes() const { return recipes; }

	const Song *getSongByIndex(int idx) const;
	size_t getSongBankSize() const { return songBank.size(); }
	int getSongTypeBySlot(size_t slot) const;
	int getSongSlotByType(int type) const;
	std::string getSongNameBySlot(int slot) const;
	std::string getDescriptionForSongSlot(int songSlot) const;
	std::string getVoxForSongSlot(int songSlot) const;

	const EatData *getEatData(const std::string &name) const;
	TreasureDataEntry getTreasureData(int idx) const;
	const PetData *getPetData(size_t idx) const;
	size_t getPetDataSize() const { return petData.size(); }
	float getSpeedType(size_t speedType) const;

	const EntityClass *getEntityClassForEntityType(const std::string &type) const;
	int getIdxForEntityType(const std::string& type) const;
	const EntityTypeList& getEntityTypeList() const { return entityTypeList; }
	const EntityGroups& getEntityGroups() const { return entityGroups; }

	const EmoteData& getEmoteData() const { return emoteData; }

	const GameplayVariables& v;

private:
	void loadGameplayVariables();
	void loadTreasureData();
	void loadIngredientData();
	void loadSongBank();
	void loadEatBank();
	void loadPetData();
	void loadEmoteData();
	void loadSpeedTypes();
	void loadEntityTypeList();
	void loadTileEffects();
	void loadStringBank();
	void loadIngredientData(const std::string &file);
	void loadIngredientDisplayNames(const std::string& file);
	void loadIntoSongBank(const std::string &file);
	void clearIngredientData();

	GameplayVariables gameplayVars; // public as v
	EmoteData emoteData;

	typedef std::map<int, Song> SongMap;
	SongMap songBank;
	std::map<int, int> songSlotsToType;
	std::map<int, int> songTypesToSlot;
	std::map<int, std::string> songSlotDescriptions;
	std::map<int, std::string> songSlotNames;
	std::map<int, std::string> songSlotVox;

	Recipes recipes;
	std::vector<PetData> petData;

	typedef std::map<int, TreasureDataEntry> TreasureData;
	TreasureData treasureData;

	EntityTypeList entityTypeList;
	EntityGroups entityGroups;

	std::vector<EatData> eats;
	std::vector<float> speedTypes;
	IngredientDatas ingredientData; // all possible ingredients

	typedef std::map<std::string,std::string> IngredientNameMap;
	IngredientNameMap ingredientDisplayNames;

	enum LoadFlags
	{
		LOAD_BASE_ONLY = 0,
		LOAD_LOCALISE = 1,
		LOAD_CHECKMOD = 2,
	};

	std::string getDataFileName(const char *fn, unsigned loadflags, const char *modprefix = NULL) const;

};


extern GameData gamedata;


#endif
