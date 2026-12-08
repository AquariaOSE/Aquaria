#include "Collision.h"
#include "Game.h"
#include "Avatar.h"
#include "Shot.h"
#include "Hair.h"
#include "../BBGE/MathFunctions.h"

Vector lastCollidePosition;

CollisionResult collideLineSegmentVsLineSegment(const Vector& p0, const Vector& d0, const Vector& p1, const Vector& d1)
{
	CollisionResult res;

	const Vector astart = p0;
	const Vector aend = p0 + d0;
	const Vector bstart = p1;
	const Vector bend = p1 + d1;

	const float denom = ((bend.y - bstart.y)*(aend.x - astart.x)) -
		((bend.x - bstart.x)*(aend.y - astart.y));

	const float nume_a = ((bend.x - bstart.x)*(astart.y - bstart.y)) -
		((bend.y - bstart.y)*(astart.x - bstart.x));

	const float nume_b = ((aend.x - astart.x)*(astart.y - bstart.y)) -
		((aend.y - astart.y)*(astart.x - bstart.x));

	if(denom == 0.0f)
	{
		if(nume_a == 0.0f && nume_b == 0.0f) // coincident or parallel?
		{
			res.pos = astart + (aend * 0.5);
			res.collided = true; // coincident
		} // otherwise: parallel -> no collision
		return res;
	}

	const float ua = nume_a / denom;
	const float ub = nume_b / denom;

	if(ua >= 0.0f && ua <= 1.0f && ub >= 0.0f && ub <= 1.0f)  // intersecting?
	{
		res.pos = astart + ua*(aend - astart);
		res.collided = true;
	}

	return res;
}

CollisionResult collideCircleVsCircle(const Entity *a, const Entity *b)
{
	CollisionResult res;
	res.collided = (a->position - b->position).isLength2DIn(a->collideRadius + b->collideRadius);
	if(res.collided)
		res.pos = (a->position + b->position) * 0.5f;
	return res;
}

CollisionResult collideHairVsCircle(const Hair *h, size_t num, const Vector &pos2, float radius, float perc)
{
	CollisionResult res;

	if (perc == 0)
		perc = 1;
	if (h)
	{
		const std::vector<Vector>& pts = h->_points;
		if (num == 0 || num > pts.size())
			num = pts.size();

		const float hairwidth = h->getHairWidth();
		for (size_t i = 0; i < num; i++)
		{
			if (((pts[i]) - pos2).isLength2DIn(hairwidth*perc + radius))
			{
				res.collided = true;
				res.idx = i;
				res.pos = (pts[i] + pos2) * 0.5f;
				break;
			}
		}
	}
	return res;
}

// NOTE THIS FUNCTION ASSUMES THAT IF A BONE ISN'T AT FULL ALPHA (1.0) IT IS DISABLED
BoneCollisionResult collideSkeletalVsCircle(const Entity *skeletal, const CollideQuad *circle)
{
	return collideSkeletalVsCircle(skeletal, circle->position, circle->collideRadius);
}

BoneCollisionResult collideSkeletalVsLine(const Entity *skeletal, const Vector &start, const Vector &end, float radius)
{
	BoneCollisionResult res;
	for (size_t i = 0; i < skeletal->skeletalSprite.bones.size(); i++)
	{
		Bone *b = skeletal->skeletalSprite.bones[i];

		// MULTIPLE CIRCLES METHOD
		if (b->canCollide() && !b->collisionMask.empty())
		{
			for (size_t i = 0; i < b->transformedCollisionMask.size(); i++)
			{
				if (isTouchingLine(start, end, b->transformedCollisionMask[i], radius+b->collideRadius, &res.pos))
				{
					res.bone = b;
					res.maskidx = i;
					goto done;
				}
			}
		}
	}

done:

	return res;
}

CollisionResult collideCircleVsLine(const CollideQuad *r, const Vector &start, const Vector &end, float radius)
{
	CollisionResult res;
	res.collided = isTouchingLine(start, end, r->position, radius+r->collideRadius, &res.pos);
	if (res.collided)
	{
		lastCollidePosition = res.pos;
	}
	return res;
}

CollisionResult collideCircleVsLineAngle(const CollideQuad *r, float angle, float startLen, float endLen, float radius, const Vector &basePos)
{
	float rads = MathFunctions::toRadians(angle);
	float sinv = sinf(rads);
	float cosv = cosf(rads);
	Vector start=Vector(sinv,cosv)*startLen + basePos;
	Vector end=Vector(sinv,cosv)*endLen + basePos;

	CollisionResult res;
	res.collided = isTouchingLine(start, end, r->position, radius+r->collideRadius, &res.pos);

	return res;
}

BoneCollisionResult collideSkeletalVsCircle(const Entity *skeletal, const Vector &pos, float radius)
{
	Bone *closest = 0;
	size_t maskidx = 0;
	// Disabled this; not sure why we'd want an arbitrary limit here; entities far away should be update-culled anyway --fg
	//if ((pos - skeletal->position).isLength2DIn(2000))
	{
		float smallestDist = HUGE_VALF;
		for (size_t i = 0; i < skeletal->skeletalSprite.bones.size(); i++)
		{
			Bone *b = skeletal->skeletalSprite.bones[i];

			if (b->canCollide()) // check this here to avoid calculating getWorldCollidePosition() if not necessary
			{
				float checkRadius = sqr(radius+b->collisionMaskRadius);
				Vector bonePos = b->getWorldCollidePosition();
				float dist = (bonePos - pos).getSquaredLength2D();
				// MULTIPLE CIRCLES METHOD
				if (!b->transformedCollisionMask.empty())
				{
					if (dist < checkRadius)
					{
						const float maxlen = radius+b->collideRadius*skeletal->scale.x;
						for (size_t i = 0; i < b->transformedCollisionMask.size(); i++)
						{
							if ((b->transformedCollisionMask[i] - pos).isLength2DIn(maxlen))
							{
								closest = b;
								smallestDist = dist;
								maskidx = i;
								break;
							}
						}
					}
				}
				// ONE CIRCLE PER BONE METHOD
				else if (b->collideRadius)
				{
					if (dist < sqr(radius+b->collideRadius))
					{
						if (dist < smallestDist)
						{
							closest = b;
							smallestDist = dist;
							maskidx = 0;
						}
					}
				}
			}
		}
	}

	BoneCollisionResult res;
	res.bone = closest;
	res.maskidx = maskidx;
	res.pos = pos;
	return res;
}

bool isEntityCollideWithShot(const Entity *e, const Shot *shot)
{
	if (!shot->hitEnts || shot->firer == e)
	{
		return false;
	}
	if (shot->checkDamageTarget)
	{
		if (!e->isDamageTarget(shot->getDamageType()))
			return false;
	}

	switch(e->getEntityType())
	{
		case ET_ENEMY:
		{
			if (shot->getDamageType() == DT_AVATAR_BITE && game->avatar)
			{
				const Avatar::BittenEntities& bitten = game->avatar->bittenEntities;
				for (Avatar::BittenEntities::iterator i = game->avatar->bittenEntities.begin(); i != game->avatar->bittenEntities.end(); i++)
				{
					if (e == (*i))
					{
						return false;
					}
				}
				return true;
			}
		}
		break;


		case  ET_AVATAR:
			// this used to be stuff != ET_AVATAR.. but what else would do that
			return !game->isDamageTypeAvatar(shot->getDamageType()) && (!shot->firer || shot->firer->getEntityType() == ET_ENEMY);

		case ET_PET:
		{
			bool go = shot->firer != e;
			if (shot->firer && shot->firer->getEntityType() != ET_ENEMY)
				go = false;
			return go;
		}
	}

	return true;
}

CollisionResult handleShotCollisions(Entity *e, bool hasShield)
{
	CollisionResult res;

	Vector collidePoint = e->position+e->offset;
	if (e->getNumTargetPoints()>0)
	{
		collidePoint = e->getTargetPoint(0);
	}

	for (size_t i = 0; i < Shot::shots.size(); ++i)
	{
		Shot *shot = Shot::shots[i];
		if (shot->isActive() && isEntityCollideWithShot(e, shot) && (!hasShield || (!shot->shotData || !shot->shotData->ignoreShield)))
		{
			if ((collidePoint - shot->position).isLength2DIn(shot->collideRadius + e->collideRadius))
			{
				res.pos = shot->position;
				res.collided = true;
				lastCollidePosition = res.pos; // Important: must be set before hitEntity()
				shot->hitEntity(e,0);
			}
		}
	}

	return res;
}

BoneCollisionResult handleShotCollisionsSkeletal(Entity *e)
{
	BoneCollisionResult res;

	for (size_t i = 0; i < Shot::shots.size(); ++i)
	{
		Shot *shot = Shot::shots[i];
		if (shot->isActive() && isEntityCollideWithShot(e, shot))
		{
			BoneCollisionResult tmp = collideSkeletalVsCircle(e, shot->position, shot->collideRadius);
			if (tmp.bone)
			{
				res = tmp;
				lastCollidePosition = tmp.pos; // Important: must be set before hitEntity()
				shot->hitEntity(e, tmp.bone);
			}
		}
	}
	return res;
}

CollisionResult handleShotCollisionsHair(Entity *e, int num, float perc)
{
	CollisionResult res;

	if(e->hair)
	{
		for (size_t i = 0; i < Shot::shots.size(); ++i)
		{
			Shot *shot = Shot::shots[i];
			if (shot->isActive() && isEntityCollideWithShot(e, shot))
			{
				CollisionResult tmp = collideHairVsCircle(e->hair, num, shot->position, 8, perc);
				if (tmp.collided)
				{
					res = tmp;
					lastCollidePosition = shot->position; // Important: must be set before hitEntity()
					shot->hitEntity(e, 0);
				}
			}
		}
	}
	return res;
}
