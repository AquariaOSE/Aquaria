#ifndef CONTINUITY_H
#define CONTINUITY_H

#include <map>
#include <vector>
#include <string>
#include "DataStructures.h"
#include "StatsAndAchievements.h"
#include "GameEnums.h"
#include "WorldMap.h"

namespace tinyxml2 { class XMLDocument; }

class Avatar;
class IngredientData;
class Path;


class Continuity
{
public:
	Continuity();
	void init();
	void shutdown();
	void initAvatar(Avatar *a);
	void refreshAvatarData(Avatar *a);
	void reset();

	void entityDied(Entity *eDead);

	void achieve(const std::string &achievement);

	void initFoodSort();
	void sortFood();

	bool isIngredientFull(const IngredientData& data);

	void setCostume(const std::string &c);

	void shortenSong(Song &song, size_t size);
	void warpLiToAvatar();

	void flingMonkey(Entity *e);

	void upgradeHealth();

	int  getFlag(std::string flag);
	void setFlag(std::string flag, int v);

	int getFlag(int flag);
	void setFlag(int flag, int v);

	int getEntityFlag(const std::string &sceneName, int id);
	void setEntityFlag(const std::string &sceneName, int id, int v);

	void setPathFlag(Path *p, int v);
	int getPathFlag(Path *p);

	std::string getStringFlag(std::string flag);
	void		setStringFlag(std::string flag, std::string v);

	void saveFile(int slot, Vector position=Vector(0,0,0), unsigned char *scrShotData=0, int scrShotWidth=0, int scrShotHeight=0);
	bool loadFileData(int slot, tinyxml2::XMLDocument &doc);
	bool loadFile(int slot);

	void castSong(int num);

	bool hasLi();

	std::string getInternalFormName();

	std::string getSaveFileName(int slot, const std::string &pfix);

	float maxHealth;
	float health;

	void getHoursMinutesSeconds(int *hours, int *minutes, int *seconds);
	float seconds;

	void update(float dt);

	float getCurrentTime(){return seconds;}

	//GardenData gardenData;
	Vector zoom;


	WorldType getWorldType() { return worldType; }
	void shiftWorlds();
	void applyWorldEffects(WorldType type, bool transition);


	//void setActivePet(int flag);

	bool isStory(float v);
	float getStory();
	void setStory(float v);

	FormType form;

	void learnFormUpgrade(FormUpgradeType form);
	bool hasFormUpgrade(FormUpgradeType form);

	typedef std::map<FormUpgradeType, bool> FormUpgrades;
	FormUpgrades formUpgrades;

	int checkSong(const Song &song);
	int checkSongAssisted(const Song &song);

	bool hasSong(int song);
	void learnSong(int song);
	void unlearnSong(int song);
	std::map<int, bool> knowsSong;

	typedef std::map<std::string, int> EntityFlags;
	EntityFlags entityFlags;

	typedef std::list<GemData> Gems;
	Gems gems;

	typedef std::list<BeaconData> Beacons;
	Beacons beacons;

	GemData *pickupGem(const std::string& name, bool effects = true);
	void removeGemData(GemData *gemData);

	void setCurrentMap(const std::string& mapname);


	typedef std::vector<std::string> VoiceOversPlayed;
	VoiceOversPlayed voiceOversPlayed;

	std::string costume;

	AuraType auraType;
	float auraTimer;

	bool isSongTypeForm(SongType s);

	void toggleLiCombat(bool t);

	void pickupIngredient(const IngredientData& ing, size_t amount, bool effects=true, bool learn=true);
	const IngredientData *getIngredientHeldByName(const std::string &name) const;
	const IngredientData *getIngredientHeldByIndex(size_t idx) const; // This is not ing->id, but one in [ 0 .. getIngredientHeldSize() )

	size_t getIngredientHeldSize() const;
	bool hasIngredients() const { return getIngredientHeldSize() > 0; }
	IngredientAmount& getIngredientAmount(const IngredientData& data);

	bool applyIngredientEffects(const IngredientData& data);

	void removeEmptyIngredients();

	std::vector<std::string> unsortedOrder;

	void setSpeedMultiplier(float s, float t);
	void setBiteMultiplier(float m, float t);
	void setFishPoison(float m, float t);
	void setDefenseMultiplier(float s, float t);
	void setRegen(float t);
	void setTrip(float t);
	void setInvincible(float t);
	void setEnergy(float m, float t);
	void setPoison(float m, float t);
	void setWeb(float t);
	void setLight(float m, float t);
	void setPetPower(float m, float t);
	void setLiPower(float m, float t);

	void cureAllStatus();

	float speedMult, biteMult, fishPoison, defenseMult, energyMult, poison, light, petPower, liPower;
	Timer speedMultTimer, biteMultTimer, fishPoisonTimer, defenseMultTimer, liPowerTimer;
	Timer invincibleTimer;
	Timer regenTimer, tripTimer;
	Timer energyTimer, poisonTimer, poisonBitTimer;
	Timer webTimer, webBitTimer, lightTimer, petPowerTimer;

	float speedMult2;

	void eatBeast(const EatData &eatData);
	void removeNaijaEat(size_t idx);
	void removeLastNaijaEat();
	EatData *getLastNaijaEat();
	bool isNaijaEatsEmpty();

	std::vector<EatData> naijaEats;

	WorldMap worldMap;

	void reloadGameData(); // keeps held ingredients, known recipes and world map progress
	bool isRecipeKnown(const Recipe& r) const { return knownRecipes.contains(r.index); }
	void learnRecipe(const Recipe *r, bool effects=true);
	void learnRecipe(const std::string &result, bool effects=true);

	float poisonBitTime, poisonBitTimeAvatar;

	enum { DUALFORM_NAIJA = 0, DUALFORM_LI = 1 };
	int dualFormMode, dualFormCharge;

	BeaconData *getBeaconByIndex(int index);
	void setBeacon(int index, bool v, Vector pos=Vector(0,0,0), Vector color=Vector(1,1,1));

	int foodSortType;
	std::vector<FoodSortOrder> sortByType, sortByHeal, sortByIngredients, sortByUnsort;

	StatsAndAchievements *statsAndAchievements;

	size_t maxEats;

protected:
	float story;
	WorldType worldType;

	std::vector<int> items;
	std::vector<int> spells;
	typedef std::map<std::string,int> Flags;
	Flags flags;

	int intFlags[MAX_FLAGS];
	typedef std::map<std::string,std::string> StringFlags;
	StringFlags stringFlags;
private:
	void clearIngredientProgress();

	IngredientDatas ingredients; // held ingredients
	std::vector<IngredientAmount> ingredientAmounts; // IngredientData::index
	SortedVector<int> knownRecipes; // Recipe::index
};


#endif
