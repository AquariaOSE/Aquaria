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
#include "GridRender.h"
#include "Game.h"
#include "RenderBase.h"


static void collectRows(std::vector<ObsRow>& rows, ObsType obs)
{
	const TileVector gs = game->getGridSize();
	const size_t endX = std::min(gs.x, MAX_GRID);
	const size_t endY = std::min(gs.y, MAX_GRID);

	for(size_t y = 0; y < endY; ++y)
	{
		bool on = game->getGridRaw(TileVector(0, y)) == obs;
		size_t startx = 0;
		for(size_t x = 1; x < endX; ++x)
		{
			const ObsType ot = game->getGridRaw(TileVector(x, y));
			if(ot == obs)
			{
				if(!on)
				{
					startx = x;
					on = true;
				}
			}
			else
			{
				if(on)
				{
					// previous tile is the last one, so -1
					size_t len = x - startx;
					assert(len);
					rows.push_back(ObsRow(startx, y, len));
					on = false;
				}
			}
		}
		if(on)
		{
			size_t len = endX - startx;
			assert(len);
			rows.push_back(ObsRow(startx, y, len));
		}
	}
}

GridRender::GridRender(ObsType obsType)
	: RenderObject()
	, vbo(GPUBUF_VERTEXBUF | GPUBUF_STATIC)
	, primsToDraw(0)
	, obsType(obsType)
	, markedForRebuild(true)
{
	color = Vector(1, 0, 0);

	position.z = 5;
	cull = false;
	alpha = 0.0f;
	this->scale.x = TILE_SIZE; // See comment about value scaling below
	this->scale.y = TILE_SIZE;
}

void GridRender::rebuildBuffers()
{
	std::vector<ObsRow> rows;
	collectRows(rows, obsType);
	rebuildBuffers(rows);
}

void GridRender::rebuildBuffers(const std::vector<ObsRow>& rows)
{
	markedForRebuild = false;

	const size_t N = rows.size();
	primsToDraw = N * 6;
	if(!N)
		return;

	// Construct lookup table so we know the vertex index to start drawing, for each line
	{
		const size_t H = game->getGridSize().y;
		primIndexInLine.resize(H);
		if(H)
		{
			size_t lasty = 0;
			size_t lastidx = 0;
			for(size_t i = 0; i < N; ++i)
			{
				const ObsRow& row = rows[i];
				assert(row.ty >= lasty); // rows must be sorted, lowest y first
				if(row.ty > lasty)
				{
					// Handle this correctly even if there is no row on some lines
					for(size_t y = lasty; y < row.ty; ++y)
						primIndexInLine[y] = lastidx;
					lasty = row.ty;
					lastidx = i * 6;
				}
			}

			// Don't bother filling the rest, anything beyond the end is eval'd as primsToDraw
			primIndexInLine.resize(lasty);
		}
	}

	// 2 tris = 6 verts  per ObsRow, each vertex is 2x uint16, makes 24b per quad.
	// We could use indexed rendering and use 2 verts less (16b),
	// but the 6 indices would cost another 12b so it's definitely cheaper to send
	// triangle soup to the gpu in this case, since each vertex is only 4 bytes.
	const size_t szv = N * 6 * 2 * sizeof(unsigned short);

	do
	{
		unsigned short *pxy =  (unsigned short*)vbo.beginWrite(GPUBUFTYPE_UVEC2, szv, GPUACCESS_DEFAULT);

		for(size_t i = 0; i < N; ++i)
		{
			const ObsRow& row = rows[i];
			assert(row.len);

			// Don't bother to transform to float. The GPU can do that better.
			// The scale factor of a GridRender is set to TILE_SIZE, that pre-bakes the
			// required scaling multiplication into the object scale so we can get away
			// with using raw, unscaled values here

			const unsigned short x0 = row.tx;
			const unsigned short x1 = row.tx + row.len;
			const unsigned short y0 = row.ty;
			const unsigned short y1 = row.ty + 1;

			// top left triangle
			*pxy++ = x0;
			*pxy++ = y0;

			*pxy++ = x1;
			*pxy++ = y0;

			*pxy++ = x0;
			*pxy++ = y1;

			// bottom right triangle
			*pxy++ = x1;
			*pxy++ = y0;

			*pxy++ = x1;
			*pxy++ = y1;

			*pxy++ = x0;
			*pxy++ = y1;
		}
	}
	while(!vbo.commitWrite());
}

void GridRender::rebuildBuffersIfNecessary()
{
	if(markedForRebuild)
		rebuildBuffers();
}

void GridRender::rebuildBuffersIfNecessary(const std::vector<ObsRow>& rows)
{
	if(markedForRebuild)
		rebuildBuffers(rows);
}

void GridRender::onRender(const RenderState& rs) const
{
	if(!primsToDraw)
		return;

	const int H = (int)primIndexInLine.size();
	if(!H)
		return;

	const float vh = core->getVirtualHeight();
	const float voy = core->getVirtualOffY();
	const float vox = core->getVirtualOffX();

	const Vector topleft = core->getTopLeftCornerInWorldCoords();
	const TileVector ct(topleft);

	int startY = ct.y;

	// Note that it's possible that the scale factor is negative (mods can use this),
	// so this might end up upside down. Still needs to render correctly.

	const int height = int((vh * (core->invGlobalScale))/TILE_SIZE) + 1;
	int endY = ct.y+height;
	if(endY < startY)
		std::swap(startY, endY);

	--startY;
	++endY;

	if(endY < 0 || startY >= H)
		return;
	if(startY < 0)
		startY = 0;

	const size_t beginIdx = primIndexInLine[startY];
	const size_t endIdx = endY < H ? primIndexInLine[endY] : primsToDraw;
	if(beginIdx >= endIdx)
		return;

	vbo.apply();
	glDrawArrays(GL_TRIANGLES, beginIdx, endIdx - beginIdx);
}

static const float SONGLINE_WIDTH = 3;

SongLineRender::SongLineRender()
	: vbo(GPUBUF_VERTEXBUF | GPUBUF_DYNAMIC)
{
	followCamera = 1;
	cull = false;
}

void SongLineRender::newPoint(const Vector &pt, const Vector &color)
{
	size_t maxx = 40;
	bool inRange = true;
	if (pts.size() > 1)
		inRange = (pt - pts[pts.size()-2].pt).isLength2DIn(4);
	if (pts.size()<2 || !inRange)
	{
		SongLinePoint s;
		s.pt = pt;
		s.color = color;
		pts.push_back(s);
		if (pts.size() > maxx)
			pts.erase(pts.begin());
	}
	else if (!pts.empty() && inRange)
	{
		pts[pts.size()-1].color = color;
		pts[pts.size()-1].pt = pt;
	}
	updateVBO();
}

void SongLineRender::clear()
{
	pts.clear();
	vbo.dropBuffer();
}

void SongLineRender::updateVBO()
{
	const size_t N = pts.size();
	if(N < 2)
		return;

	const size_t maxbytes = N * 4 * 6 * sizeof(float);
	size_t used;
	const size_t alphaLine = (N * 9) / 10;
	const float alphaLineInv = 1.0f / float(alphaLine);
	do
	{
		float * const start = (float*)vbo.beginWrite(GPUBUFTYPE_VEC2_RGBA, maxbytes, GPUACCESS_DEFAULT);
		float *p = start;
		for (size_t i = 0; i < N; i++)
		{
			const Vector& pt = pts[i].pt;
			Vector offs[2];
			const size_t n = getWideLineOffsets(offs, pts[i ? i-1 : 0].pt, pt, pts[std::min(i+1, N-1)].pt, SONGLINE_WIDTH * 0.5f);
			const float a = i < alphaLine ? float(i)*alphaLineInv : 1.0f;
			for (size_t k = 0; k < 2 * n; k++)
			{
				const Vector v = (k & 1) ? pt - offs[k/2] : pt + offs[k/2];
				*p++ = v.x;
				*p++ = v.y;

				*p++ = pts[i].color.x;
				*p++ = pts[i].color.y;
				*p++ = pts[i].color.z;
				*p++ = a;
			}
		}
		used = (p - start) * sizeof(float);
	}
	while(!vbo.commitWrite(used));
}

void SongLineRender::onRender(const RenderState& rs) const
{
	const size_t N = pts.size();
	if(N < 2)
		return;

	vbo.apply();
	glDrawArrays(GL_TRIANGLE_STRIP, 0, vbo.size() / (6 * sizeof(float)));
}

