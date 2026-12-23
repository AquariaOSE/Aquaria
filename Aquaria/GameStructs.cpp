#include "Base.h"
#include "GameStructs.h"


Recipe::Recipe()
{
	index = -1;
}

void Recipe::clear()
{
	types.clear();
	names.clear();
	result = "";
	resultDisplayName = "";
}

void Recipe::addName(const std::string &name)
{
	size_t i = 0;
	for (; i < names.size(); i++)
	{
		if (names[i].name == name)
		{
			names[i].amount++;
			break;
		}
	}
	if (i == names.size())
		names.push_back(RecipeName(name));
}

void Recipe::addType(IngredientType type, const std::string &typeName)
{
	size_t i = 0;
	for (; i < types.size(); i++)
	{
		if (types[i].type == type)
		{
			types[i].amount++;
			break;
		}
	}
	if (i == types.size())
		types.push_back(RecipeType(type, typeName));
}

IngredientData::IngredientData(const std::string &name, const std::string &gfx, IngredientType type)
	: id((size_t)-1) // This is set once inserted into storage
	, name(name)
	, gfx(gfx)
	, type(type)
	, maxAmount(MAX_INGREDIENT_AMOUNT)
	, rotKind(!(type == IT_OIL || type == IT_EGG))
{
}

bool IngredientData::hasIET(IngredientEffectType iet) const
{
	const size_t n = effects.size();
	for (size_t i = 0; i < n; ++i)
	{
		if (effects[i].type == iet)
			return true;
	}
	return false;
}

std::string IngredientData::getTexture() const
{
	return "ingredients/" + gfx;
}
