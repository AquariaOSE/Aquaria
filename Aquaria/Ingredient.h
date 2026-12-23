#ifndef INGREDIENT_H
#define INGREDIENT_H

#include "Entity.h"

class Ingredient : public Entity
{
public:
	Ingredient(const Vector &pos, int ingId, int amount=1);
	void destroy() OVERRIDE;
	const IngredientData *getIngredientData() const;

	void eat(Entity *e);
	bool hasIET(IngredientEffectType iet);
protected:
	bool isRotKind;
	bool used, gone;
	float lifeSpan;
	int amount;
	void onUpdate(float dt) OVERRIDE;
};


#endif
