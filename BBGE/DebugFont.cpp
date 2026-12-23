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
#include "DebugFont.h"
#include "RenderBase.h"
#include "Core.h"
#include <ctype.h>

struct GlyphLine
{
	char c;
	unsigned char x1, y1, x2, y2; // in percent of the glyph size
};

// Lines of the same glyph must be consecutive
static const GlyphLine glyphLines[] =
{
	{ '_', 0, 100, 100, 100 },
	{ '-', 0, 50, 100, 50 },
	{ '~', 0, 50, 25, 40 },
	{ '~', 25, 40, 75, 60 },
	{ '~', 75, 60, 100, 50 },
	{ 'A', 0, 0, 100, 0 },
	{ 'A', 100, 0, 100, 100 },
	{ 'A', 0, 0, 0, 100 },
	{ 'A', 0, 50, 100, 50 },
	{ 'B', 0, 0, 100, 0 },
	{ 'B', 100, 0, 100, 100 },
	{ 'B', 0, 0, 0, 100 },
	{ 'B', 0, 50, 100, 50 },
	{ 'B', 0, 100, 100, 100 },
	{ 'C', 0, 0, 100, 0 },
	{ 'C', 0, 0, 0, 100 },
	{ 'C', 0, 100, 100, 100 },
	{ 'D', 0, 0, 100, 20 },
	{ 'D', 0, 0, 0, 100 },
	{ 'D', 0, 100, 100, 100 },
	{ 'D', 100, 20, 100, 100 },
	{ 'E', 0, 0, 100, 0 },
	{ 'E', 0, 0, 0, 100 },
	{ 'E', 0, 50, 100, 50 },
	{ 'E', 0, 100, 100, 100 },
	{ 'F', 0, 0, 100, 0 },
	{ 'F', 0, 0, 0, 100 },
	{ 'F', 0, 50, 100, 50 },
	{ 'G', 0, 0, 100, 0 },
	{ 'G', 0, 0, 0, 100 },
	{ 'G', 0, 100, 100, 100 },
	{ 'G', 100, 50, 100, 100 },
	{ 'H', 0, 0, 0, 100 },
	{ 'H', 0, 50, 100, 50 },
	{ 'H', 100, 0, 100, 100 },
	{ 'I', 50, 0, 50, 100 },
	{ 'I', 0, 0, 100, 0 },
	{ 'I', 0, 100, 100, 100 },
	{ 'J', 100, 0, 100, 100 },
	{ 'J', 0, 0, 100, 0 },
	{ 'J', 0, 100, 100, 100 },
	{ 'J', 0, 100, 0, 75 },
	{ 'K', 0, 0, 0, 100 },
	{ 'K', 0, 25, 100, 0 },
	{ 'K', 0, 25, 100, 100 },
	{ 'L', 0, 0, 0, 100 },
	{ 'L', 0, 100, 100, 100 },
	{ 'M', 0, 0, 0, 100 },
	{ 'M', 100, 0, 100, 100 },
	{ 'M', 0, 0, 50, 50 },
	{ 'M', 100, 0, 50, 50 },
	{ 'N', 0, 0, 0, 100 },
	{ 'N', 100, 0, 100, 100 },
	{ 'N', 0, 0, 100, 100 },
	{ 'O', 0, 0, 0, 100 },
	{ 'O', 100, 0, 100, 100 },
	{ 'O', 0, 100, 100, 100 },
	{ 'O', 0, 0, 100, 0 },
	{ 'P', 0, 0, 100, 0 },
	{ 'P', 0, 0, 0, 100 },
	{ 'P', 0, 50, 100, 50 },
	{ 'P', 100, 50, 100, 0 },
	{ 'Q', 0, 0, 0, 100 },
	{ 'Q', 100, 0, 100, 100 },
	{ 'Q', 0, 100, 100, 100 },
	{ 'Q', 0, 0, 100, 0 },
	{ 'Q', 0, 50, 125, 125 },
	{ 'R', 0, 0, 100, 0 },
	{ 'R', 0, 0, 0, 100 },
	{ 'R', 0, 50, 100, 50 },
	{ 'R', 100, 50, 100, 0 },
	{ 'R', 0, 50, 100, 100 },
	{ 'S', 0, 0, 100, 0 },
	{ 'S', 0, 0, 0, 50 },
	{ 'S', 0, 50, 100, 50 },
	{ 'S', 100, 50, 100, 100 },
	{ 'S', 0, 100, 100, 100 },
	{ 'T', 0, 0, 100, 0 },
	{ 'T', 50, 0, 50, 100 },
	{ 'U', 0, 100, 100, 100 },
	{ 'U', 0, 0, 0, 100 },
	{ 'U', 100, 0, 100, 100 },
	{ 'V', 0, 0, 50, 100 },
	{ 'V', 100, 0, 50, 100 },
	{ 'W', 0, 0, 25, 100 },
	{ 'W', 25, 100, 50, 50 },
	{ 'W', 50, 50, 75, 100 },
	{ 'W', 100, 0, 75, 100 },
	{ 'X', 0, 0, 100, 100 },
	{ 'X', 100, 0, 0, 100 },
	{ 'Y', 0, 0, 50, 50 },
	{ 'Y', 100, 0, 50, 50 },
	{ 'Y', 50, 50, 50, 100 },
	{ 'Z', 0, 0, 100, 0 },
	{ 'Z', 0, 100, 100, 0 },
	{ 'Z', 0, 100, 100, 100 },
	{ '1', 50, 0, 50, 100 },
	{ '1', 0, 100, 100, 100 },
	{ '1', 50, 0, 25, 25 },
	{ '2', 0, 0, 100, 0 },
	{ '2', 100, 0, 100, 50 },
	{ '2', 100, 50, 0, 50 },
	{ '2', 0, 50, 0, 100 },
	{ '2', 0, 100, 100, 100 },
	{ '3', 0, 0, 100, 0 },
	{ '3', 0, 100, 100, 100 },
	{ '3', 0, 50, 100, 50 },
	{ '3', 100, 0, 100, 100 },
	{ '4', 100, 0, 100, 100 },
	{ '4', 100, 0, 0, 50 },
	{ '4', 0, 50, 100, 50 },
	{ '5', 0, 0, 100, 0 },
	{ '5', 0, 0, 0, 50 },
	{ '5', 100, 50, 0, 50 },
	{ '5', 100, 50, 100, 100 },
	{ '5', 0, 100, 100, 100 },
	{ '6', 0, 0, 100, 0 },
	{ '6', 0, 0, 0, 100 },
	{ '6', 100, 50, 0, 50 },
	{ '6', 100, 50, 100, 100 },
	{ '6', 0, 100, 100, 100 },
	{ '7', 100, 0, 50, 100 },
	{ '7', 0, 0, 100, 0 },
	{ '8', 0, 0, 100, 0 },
	{ '8', 100, 0, 100, 100 },
	{ '8', 0, 0, 0, 100 },
	{ '8', 0, 50, 100, 50 },
	{ '8', 0, 100, 100, 100 },
	{ '9', 0, 0, 100, 0 },
	{ '9', 100, 0, 100, 100 },
	{ '9', 0, 50, 100, 50 },
	{ '9', 0, 50, 0, 0 },
	{ '0', 0, 0, 0, 100 },
	{ '0', 100, 0, 100, 100 },
	{ '0', 0, 100, 100, 100 },
	{ '0', 0, 0, 100, 0 },
	{ '0', 0, 0, 100, 100 },
	{ '.', 40, 100, 60, 100 },
	{ ',', 50, 75, 50, 100 },
	{ ',', 50, 100, 20, 125 },
	{ '(', 30, 0, 0, 30 },
	{ '(', 0, 30, 0, 70 },
	{ '(', 0, 70, 30, 100 },
	{ '[', 0, 0, 0, 100 },
	{ '[', 0, 0, 25, 0 },
	{ '[', 0, 100, 25, 100 },
	{ ')', 70, 0, 100, 30 },
	{ ')', 100, 30, 100, 70 },
	{ ')', 100, 70, 70, 100 },
	{ ']', 100, 0, 100, 100 },
	{ ']', 100, 0, 75, 0 },
	{ ']', 100, 100, 75, 100 },
	{ ':', 50, 0, 50, 25 },
	{ ':', 50, 75, 50, 100 },
	{ '/', 0, 100, 100, 0 },
	{ '<', 100, 0, 0, 50 },
	{ '<', 0, 50, 100, 100 },
	{ '>', 0, 0, 100, 50 },
	{ '>', 100, 50, 0, 100 },
	{ '|', 50, 0, 50, 100 },
	{ '#', 30, 0, 30, 100 },
	{ '#', 70, 0, 70, 100 },
	{ '#', 0, 30, 100, 30 },
	{ '#', 0, 70, 100, 70 },
	{ '+', 0, 50, 100, 50 },
	{ '+', 50, 10, 50, 90 },
	{ '*', 50, 20, 50, 80 },
	{ '*', 10, 30, 90, 70 },
	{ '*', 90, 30, 10, 70 },
	{ '\'', 50, 0, 50, 25 },
	{ '!', 50, 0, 50, 75 },
	{ '!', 40, 100, 60, 100 },
	{ '"', 35, 0, 35, 25 },
	{ '"', 65, 0, 65, 25 },
	{ '^', 20, 35, 50, 0 },
	{ '^', 50, 0, 80, 35 },
	{ '=', 0, 35, 100, 35 },
	{ '=', 0, 65, 100, 65 },
	{ '%', 0, 100, 100, 0 },
	{ '%', 0, 0, 30, 0 },
	{ '%', 30, 0, 30, 30 },
	{ '%', 30, 30, 0, 30 },
	{ '%', 0, 30, 0, 0 },
	{ '%', 70, 70, 100, 70 },
	{ '%', 100, 70, 100, 100 },
	{ '%', 100, 100, 70, 100 },
	{ '%', 70, 100, 70, 70 },
	{ '&', 100, 100, 20, 25 },
	{ '&', 20, 25, 45, 0 },
	{ '&', 45, 0, 70, 25 },
	{ '&', 70, 25, 0, 75 },
	{ '&', 0, 75, 35, 100 },
	{ '&', 35, 100, 100, 60 },
	{ ';', 50, 0, 50, 25 },
	{ ';', 50, 75, 50, 100 },
	{ ';', 50, 100, 20, 125 },
	{ '?', 0, 25, 0, 0 },
	{ '?', 0, 0, 100, 0 },
	{ '?', 100, 0, 100, 50 },
	{ '?', 100, 50, 50, 50 },
	{ '?', 50, 50, 50, 75 },
	{ '?', 40, 100, 60, 100 },
	{ '@', 100, 100, 0, 100 },
	{ '@', 0, 100, 0, 0 },
	{ '@', 0, 0, 100, 0 },
	{ '@', 100, 0, 100, 70 },
	{ '@', 100, 70, 40, 70 },
	{ '@', 40, 70, 40, 30 },
	{ '@', 40, 30, 100, 30 },
	{ '\\', 0, 0, 100, 100 },
	{ '{', 60, 0, 35, 0 },
	{ '{', 35, 0, 35, 40 },
	{ '{', 35, 40, 10, 50 },
	{ '{', 10, 50, 35, 60 },
	{ '{', 35, 60, 35, 100 },
	{ '{', 35, 100, 60, 100 },
	{ '}', 40, 0, 65, 0 },
	{ '}', 65, 0, 65, 40 },
	{ '}', 65, 40, 90, 50 },
	{ '}', 90, 50, 65, 60 },
	{ '}', 65, 60, 65, 100 },
	{ '}', 65, 100, 40, 100 },
	{ '$', 100, 15, 0, 15 },
	{ '$', 0, 15, 0, 50 },
	{ '$', 0, 50, 100, 50 },
	{ '$', 100, 50, 100, 85 },
	{ '$', 100, 85, 0, 85 },
	{ '$', 50, 0, 50, 100 },
	{ '`', 35, 0, 60, 25 },
};

DebugFont::DebugFont()
	: vbo(GPUBUF_STATIC | GPUBUF_VERTEXBUF)
{
	memset(glyphs, 0, sizeof(glyphs));
	for (size_t i = 0; i < Countof(glyphLines); i++)
	{
		const unsigned char c = glyphLines[i].c;
		Glyph& g = glyphs[c];
		if (!g.count)
			g.first = (unsigned short)(i * 2);
		g.count += 2;
		assert(g.first + g.count == (i + 1) * 2);
		glyphs[tolower(c)] = g;
	}
}

void DebugFont::create()
{
	do
	{
		float *p = (float*)vbo.beginWrite(GPUBUFTYPE_VEC2, Countof(glyphLines) * 4 * sizeof(float), GPUACCESS_DEFAULT);
		for (size_t i = 0; i < Countof(glyphLines); i++)
		{
			const GlyphLine& ln = glyphLines[i];
			*p++ = ln.x1 / 100.0f;
			*p++ = ln.y1 / 100.0f;
			*p++ = ln.x2 / 100.0f;
			*p++ = ln.y2 / 100.0f;
		}
	}
	while (!vbo.commitWrite());
}

void DebugFont::destroy()
{
	vbo.dropBuffer();
}

void DebugFont::renderString(const std::string& s) const
{
	vbo.apply();
	glPushMatrix();
	for (size_t i = 0; i < s.length(); i++)
	{
		const Glyph& g = glyphs[(unsigned char)s[i]];
		if (g.count)
			glDrawArrays(GL_LINES, g.first, g.count);
		glTranslatef(1.4f, 0, 0);
	}
	glPopMatrix();
}

DebugText::DebugText(int initSz, const std::string &initText)
{
	align = ALIGN_LEFT;
	followCamera = 1;
	fontDrawSize = 5;
	textWidth = 800;
	maxW = 0;
	if (initSz)
	{
		setFontSize(initSz);
	}

	if (!initText.empty())
	{
		setText(initText);
	}
}

void DebugText::setWidth(float width)
{
	textWidth = width;
}

void DebugText::setFontSize(float sz)
{
	fontDrawSize = sz;
}

float DebugText::getHeight() const
{
	return fontDrawSize * lines.size() * 1.5f; // vspc in render()
}

float DebugText::getLineHeight() const
{
	return fontDrawSize * 1.5f; // vspc in render()
}

float DebugText::getStringWidth(const std::string& text) const
{
	int maxchars = 0;
	int c = 0;
	for (size_t i = 0; i < text.size(); i++)
	{
		if(text[i] == '\n')
		{
			maxchars = std::max(maxchars, c);
			c = 0;
		}
		else
			++c;
	}
	maxchars = std::max(maxchars, c);
	return fontDrawSize * maxchars * (1.4f * 0.75f);
}

float DebugText::getActualWidth() const
{
	return maxW * (1.4f * 0.75f); // numbers taken from onRender()
}

void DebugText::formatText()
{
	std::string text;
	text = this->text;
	lines.clear();
	std::string currentLine;
	size_t lastSpace = std::string::npos;
	float currentWidth = 0;
	maxW = 0;
	for (size_t i = 0; i < text.size(); i++)
	{
		currentWidth += fontDrawSize;

		if (currentWidth > textWidth || text[i] == '\n')
		{
			if (text[i] == '\n')
			{
				lastSpace = i;
			}
			lines.push_back(text.substr(0, lastSpace));
			size_t tsz = text.size();
			text = text.substr(lastSpace+1, tsz);
			i = 0;
			maxW = std::max(maxW, currentWidth);
			currentWidth = 0;
			lastSpace = 0;
			continue;
		}

		if (text[i] == ' ')
		{
			lastSpace = i;
		}
	}
	maxW = std::max(maxW, currentWidth);
	if (!text.empty() && (text.size() > 1 || text[0] != ' '))
	{
		lines.push_back(text);
	}
}

void DebugText::setText(const std::string &text)
{
	this->text = text;
	formatText();
}

void DebugText::onRender(const RenderState& rs) const
{
	const float vspc = 1.5;
	const DebugFont& font = core->getDebugFont();

	glBindTexture(GL_TEXTURE_2D, 0);
	glLineWidth(1);

	for (size_t i = 0; i < lines.size(); i++)
	{
		float x = 0;
		if (align == ALIGN_CENTER)
			x = lines[i].size() * fontDrawSize * 1.4f * 0.75f * -0.5f;

		// snap to whole units
		const int y = int(i * vspc*fontDrawSize);
		const int shadowY = int((i * vspc*fontDrawSize)+1);

		glPushMatrix();
		glTranslatef(x+1, shadowY - 0.5f*fontDrawSize, 0);
		glScalef(fontDrawSize*0.75f, fontDrawSize, 1);
		glColor4f(0,0,0,alpha.x*alphaMod);
		font.renderString(lines[i]);
		glPopMatrix();

		glPushMatrix();
		glTranslatef(x, y - 0.5f*fontDrawSize, 0);
		glScalef(fontDrawSize*0.75f, fontDrawSize, 1);
		glColor4f(color.x,color.y,color.z,alpha.x*alphaMod);
		font.renderString(lines[i]);
		glPopMatrix();
	}
}

void DebugText::setAlign(Align align)
{
	this->align = align;
}


#include "../BBGE/Quad.h"

DebugButton::DebugButton(int buttonID, DebugButtonReceiver *receiver, int bgWidth, int fsize)
	: RenderObject()
	, label(0)
	, buttonID(buttonID)
	, activeAlpha(0.5f)
	, activeColor(1,1,1)
	, inactiveAlpha(0.5f)
	, inactiveColor(0,0,0)
	, highlight(0)
	, receiver(receiver)
{
	if (bgWidth == 0)
		bgWidth = 150;
	if (fsize == 0)
		fsize = 22;
	int szw = bgWidth;

	highlight = new Quad();
	highlight->setWidthHeight(szw, fsize);
	highlight->position = Vector(szw*0.5f, 0);
	highlight->alpha = inactiveAlpha;
	highlight->color = inactiveColor;
	addChild(highlight, PM_POINTER);

	label = new DebugText(float(fsize)/3.0f, "DebugButton");
	label->position = Vector(20, 0);
	addChild(label, PM_POINTER);

	md = false;

	followCamera = 1;
}

void DebugButton::onUpdate(float dt)
{
	RenderObject::onUpdate(dt);

	if (alpha.x < 1)
		return;

	bool doit = false;


	if (highlight->isCoordinateInsideWorld(core->mouse.position) && ((!md) || (md && !core->mouse.buttons.left)))
	{
		highlight->color.interpolateTo(activeColor, 0.1f);
		highlight->alpha.interpolateTo(activeAlpha, 0.1f);

		if (core->mouse.buttons.left && !md)
			md = true;
		else if (md && !core->mouse.buttons.left)
		{
			doit = true;
			md = false;
		}

		if (doit)
		{
			event.call();
			if (receiver)
				receiver->buttonPress(this);
		}
	}
	else
	{
		if (md && !core->mouse.buttons.left)
		{
			md = false;
		}
		highlight->color.interpolateTo(inactiveColor, 0.1f);
		highlight->alpha.interpolateTo(inactiveAlpha, 0.1f);
	}


}

