#ifndef RECIPEMENUENTRY_H
#define RECIPEMENUENTRY_H

#include "RenderObject.h"

class Recipe;
class Quad;
class BitmapText;
class IngredientData;

class RecipeMenuEntry : public RenderObject
{
public:
	RecipeMenuEntry(const Recipe *recipe);
protected:
	void onUpdate(float dt) OVERRIDE;
	Quad *result, *ing[3];
	Quad *glow;
	BitmapText *description;
	const IngredientData *data;

	const Recipe *recipe;

	int selected;
};


#endif
