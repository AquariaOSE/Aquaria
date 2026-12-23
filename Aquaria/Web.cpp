/*
Copyright (C) 2007, 2010 - Bit-Blot

This file is part of Aquaria.

Aquaria is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#include "Web.h"
#include "DSQ.h"
#include "Game.h"
#include "Collision.h"
#include "Avatar.h"
#include "RenderBase.h"

Web::Webs Web::webs;

static const float WEB_WIDTH = 4;

Web::Web()
	: RenderObject()
	, vbo(GPUBUF_VERTEXBUF | GPUBUF_DYNAMIC)
{
	addType(SCO_WEB);
	webs.push_back(this);
	cull = false;
	parentEntity = 0;
	existence = 0;
	dirtyvbo = false;
}

void Web::setParentEntity(Entity *e)
{
	parentEntity = e;
}

void Web::killAllWebs()
{
	Webs websToDelete = webs; // copy
	for (Webs::iterator it = websToDelete.begin(); it != websToDelete.end(); it++)
		if(Web *s = *it)
			s->safeKill();

	webs.clear();
}

void Web::onEndOfLife()
{
	RenderObject::onEndOfLife();
	webs.remove(this);
}

void Web::setExistence(float t)
{
	existence = t;
}

size_t Web::addPoint(const Vector &point)
{
	points.push_back(point);
	dirtyvbo = true;
	return points.size()-1;
}

void Web::setPoint(size_t pt, const Vector &v)
{
	if (pt >= points.size()) return;
	points[pt] = v;
	dirtyvbo = true;
}

Vector Web::getPoint(size_t pt) const
{
	Vector v;
	if ( pt < points.size())
		v = points[pt];
	return v;
}

size_t Web::getNumPoints() const
{
	return points.size();
}

void Web::onUpdate(float dt)
{
	RenderObject::onUpdate(dt);

	// Web is much more unpredictably updated than most other objects,
	// so it's guarded behind a dirty flag instead of doing it on every change.
	if(dirtyvbo)
	{
		dirtyvbo = false;
		updateVBO();
	}

	if (!game->isPaused())
	{
		if (existence > 0)
		{
			existence -= dt;
			if (existence <= 0)
			{
				existence = 0;
				setLife(1);
				setDecayRate(1);
				fadeAlphaWithLife = 1;
				dsq->sound->playSfx("spiderweb");
			}
		}

		if (game->avatar && game->avatar->isInputEnabled())
		{
			FOR_ENTITIES(i)
			{
				bool hit = false;
				Entity *e = (*i);
				if ((e->getEntityType() == ET_ENEMY || e->getEntityType() == ET_AVATAR) && e->isDamageTarget(DT_ENEMY_WEB))
				{
					if (parentEntity != e && points.size() > 0)
					{
						for (size_t j = 0; j < points.size()-1; j++)
						{
							if (collideCircleVsLine(e, points[j], points[j+1], 4).collided)
							{
								hit = true;
								break;
							}
						}
					}
				}
				if (hit)
				{

					e->vel /= float(e->getv(EV_WEBSLOW)) * dt;
				}
			}
		}
	}
}

void Web::updateVBO()
{
	const size_t N = points.size();
	if(!N)
		return;
	const size_t maxbytes = N * 4 * 2 * sizeof(float);
	size_t used;

	do
	{
		float * const start = (float*)vbo.beginWrite(GPUBUFTYPE_VEC2, maxbytes, GPUACCESS_DEFAULT);
		float *p = start;

		for (size_t i = 0; i < N; i++)
		{
			const Vector& pt = points[i];
			Vector offs[2];
			const size_t n = getWideLineOffsets(offs, points[i ? i-1 : 0], pt, points[std::min(i+1, N-1)], WEB_WIDTH * 0.5f);
			for (size_t k = 0; k < n; k++)
			{
				*p++ = pt.x + offs[k].x;
				*p++ = pt.y + offs[k].y;
				*p++ = pt.x - offs[k].x;
				*p++ = pt.y - offs[k].y;
			}
		}
		used = (p - start) * sizeof(float);
	}
	while(!vbo.commitWrite(used));
}

void Web::onRender(const RenderState& rs) const
{
	// points may have been added since the last update
	const size_t verts = vbo.size() / (2 * sizeof(float));
	if(!verts)
		return;

	glBindTexture(GL_TEXTURE_2D, 0);
	RenderObject::lastTextureApplied = 0;

	glColor4f(1, 1, 1, 0.5f*alpha.x);

	vbo.apply();
	glDrawArrays(GL_TRIANGLE_STRIP, 0, verts);
}
