#ifndef AQUARIA_COLLISION_H
#define AQUARIA_COLLISION_H

#include <stddef.h>
#include "../BBGE/Vector.h"

class Bone;
class Hair;
class Entity;
class CollideQuad;
class Shot;

struct BoneCollisionResult
{
	BoneCollisionResult() : bone(NULL), maskidx(0) {}
	Bone *bone; // collided if this is != NULL
	size_t maskidx;
	Vector pos;
};

struct CollisionResult
{
	CollisionResult() : collided(false), idx(0) {}
	bool collided;
	size_t idx; // if there's a segment index or something to report (hair collision), it ends up here
	Vector pos;
};

// Legacy stuff left because Lua func getLastCollidePosition() needs this to exist. Some functions set this, some don't.
extern Vector lastCollidePosition;

CollisionResult collideHairVsCircle(const Hair *h, size_t num, const Vector &pos2, float radius, float perc=0);
CollisionResult collideLineSegmentVsLineSegment(const Vector& p0, const Vector& d0, const Vector& p1, const Vector& d1);
CollisionResult collideCircleVsCircle(const Entity *a, const Entity *b);
BoneCollisionResult collideSkeletalVsCircle(const Entity *skeletal, const CollideQuad *circle);
BoneCollisionResult collideSkeletalVsCircle(const Entity *skeletal, const Vector &pos, float radius);
BoneCollisionResult collideSkeletalVsLine(const Entity *skeletal, const Vector &start, const Vector &end, float radius);
CollisionResult collideCircleVsLine(const CollideQuad *r, const Vector &start, const Vector &end, float radius);
CollisionResult collideCircleVsLineAngle(const CollideQuad *r, float angle, float startLen, float endLen, float radius, const Vector &basePos);

bool isEntityCollideWithShot(const Entity *e, const Shot *shot);
CollisionResult handleShotCollisions(Entity *e, bool hasShield=false);
BoneCollisionResult handleShotCollisionsSkeletal(Entity *e);
CollisionResult handleShotCollisionsHair(Entity *e, int num = 0, float perc = 0);

#endif
