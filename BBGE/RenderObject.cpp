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
#include "RenderObject.h"
#include "Core.h"
#include "MathFunctions.h"
#include "RenderBase.h"

#include <assert.h>
#include <algorithm>


bool	RenderObject::renderCollisionShape			= false;
size_t	RenderObject::lastTextureApplied			= 0;
bool	RenderObject::renderPaths					= false;


MotionBlurData::MotionBlurData()
	: transition(false), frameOffsetCounter(0), frameOffset(0), transitionTimer(0)
{
}


void RenderObject::toggleAlpha(float t)
{
	if (alpha.x < 0.5f)
		alpha.interpolateTo(1,t);
	else
		alpha.interpolateTo(0,t);
}

int RenderObject::getTopLayer() const
{
	if (parent)
	{
		return parent->getTopLayer();
	}
	return layer;
}

RenderObject::RenderObject()
{
	addType(SCO_RENDEROBJECT);
	useOldDT = false;

	ignoreUpdate = false;
	renderPass = 0;
	overrideCullRadiusSqr = 0;
	repeatTexture = false;
	alphaMod = 1;
	motionBlur = 0;
	idx = -1;
	_fv = false;
	_fh = false;
	_markedForDelete = false;
	updateCull = -1;
	roflags = 0;

	layer = LR_NONE;
	cull = true;

	pm = PM_NONE;

	texture = 0;
	width = 0;
	height = 0;
	scale = Vector(1,1,1);
	color = Vector(1,1,1);
	alpha.x = 1;

	life = maxLife = 1;
	decayRate = 0;
	_dead = false;
	fadeAlphaWithLife = false;
	_blendType = BLEND_DEFAULT;

	followCamera = 0;
	parent = 0;

	renderBeforeParent = false;

	shareAlphaWithChildren = false;
	shareColorWithChildren = false;
	neverFollowCamera = false;
}

RenderObject::~RenderObject()
{
	freeMotionBlur();
	assert(children.empty()); // if this fires some objects were not deleted and will leak
}

Vector RenderObject::getWorldPosition() const
{
	return getWorldCollidePosition();
}

RenderObject* RenderObject::getTopParent()
{
	RenderObject *p = this;
	RenderObject *lastp;
	do
	{
		lastp = p;
		p = p->parent;
	}
	while(p);
	return lastp;
}

const RenderObject* RenderObject::getTopParent() const
{
	const RenderObject *p = this;
	const RenderObject *lastp;
	do
	{
		lastp = p;
		p = p->parent;
	}
	while(p);
	return lastp;
}

static mat4 matrixChain(const RenderObject *ro)
{
	mat4 tranformMatrix = ro->getParent() ? matrixChain(ro->getParent()) : mat4();
	tranformMatrix.translate(vec3(ro->position.x+ro->offset.x, ro->position.y+ro->offset.y, 0));
	tranformMatrix.rotateZ(tinyvec::radians(ro->rotation.z + ro->rotationOffset.z));
	tranformMatrix.scale(vec3(ro->scale.x, ro->scale.y, 0.0f));

	if (ro->isfh())
		tranformMatrix.scale(vec3(-1.0f, 1.0f, -1.0f)); // rotate 180 around y

	tranformMatrix.translate(vec3(ro->internalOffset.x, ro->internalOffset.y, 0.0f));
	return tranformMatrix;
}

float RenderObject::getWorldRotation() const
{
	return getWorldPositionAndRotation().z;
}

Vector RenderObject::getWorldPositionAndRotation() const
{
	// Column 1 is where the local up vector (0,1) points in world space
	const mat4 m = matrixChain(this);
	Vector orig(m[3][0], m[3][1], 0);
	MathFunctions::calculateAngleBetweenVectorsInDegrees(Vector(0,0,0), Vector(m[1][0], m[1][1]), orig.z);
	return orig;
}

Vector RenderObject::getWorldCollidePosition(const Vector &vec) const
{
	mat4 transformMatrix = matrixChain(this);
	transformMatrix.translate(vec3(vec.x, vec.y, 0.0f));

	return Vector(transformMatrix[3][0], transformMatrix[3][1], 0);
}

Vector RenderObject::worldToLocalPosition(const Vector &world) const
{
	const mat4 m = matrixChain(this);
	const float a = m[0][0], b = m[0][1], c = m[1][0], d = m[1][1];
	const float det = a * d - b * c;
	if (det == 0.0f)
		return Vector(0, 0, 0);

	const float invdet = 1.0f / det;

	const float x = world.x - m[3][0], y = world.y - m[3][1];
	return Vector((d * x - c * y) * invdet, (a * y - b * x) * invdet, 0);
}

Vector RenderObject::worldToLocalPositionAndRotation(const Vector &world) const
{
	// The chain scales z by 0, so only its 2D linear part can be inverted
	const mat4 m = matrixChain(this);
	const float a = m[0][0], b = m[0][1], c = m[1][0], d = m[1][1];
	const float det = a * d - b * c;
	if (det == 0.0f)
		return Vector(0, 0, 0);

	const float invdet = 1.0f / det;

	const float x = world.x - m[3][0], y = world.y - m[3][1];
	Vector local((d * x - c * y) * invdet, (a * y - b * x) * invdet, 0);

	// Inverse of getWorldRotation(): a root object's up vector at rotation r is (-sin r, cos r)
	const float r = tinyvec::radians(world.z);
	const float ux = -sinf(r), uy = cosf(r);
	const Vector up((d * ux - c * uy) * invdet, (a * uy - b * ux) * invdet, 0);
	MathFunctions::calculateAngleBetweenVectorsInDegrees(Vector(0,0,0), up, local.z);
	return local;
}

void RenderObject::fhTo(bool fh)
{
	if (fh != _fh)
	{
		flipHorizontal();
	}
}

void RenderObject::flipHorizontal()
{
	_fh = !_fh;
	onFH();

}

void RenderObject::flipVertical()
{

	_fv = !_fv;

}

void RenderObject::destroy()
{
	for (Children::iterator i = children.begin(); i != children.end(); i++)
	{
		// must do this first
		// otherwise child will try to remove THIS
		(*i)->parent = 0;
		(*i)->destroy();
		if((*i)->pm == PM_POINTER)
			delete (*i);
	}
	children.clear();

	if (parent)
	{
		parent->removeChild(this);
		parent = 0;
	}

	texture = NULL;
}

Vector RenderObject::getRealPosition() const
{
	if (parent)
	{
		return position + offset + parent->getRealPosition();
	}
	return position + offset;
}

Vector RenderObject::getRealScale() const
{
	if (parent)
	{
		return scale * parent->getRealScale();
	}
	return scale;
}

void RenderObject::toggleCull(bool value)
{
	cull = value;
}

void RenderObject::moveToFront()
{
	if(RenderObject *p = parent)
	{
		if(p->children.size() && p->children[p->children.size()-1] != this)
		{
			p->removeChild(this);
			p->addChild(this, (ParentManaged)this->pm, RBP_NONE, CHILD_BACK); // To back of list -> rendered on top
		}
	}
	else if (layer != -1)
		core->renderObjectLayers[this->layer].moveToFront(this);
}

void RenderObject::moveToBack()
{
	if(RenderObject *p = parent)
	{
		if(p->children.size() && p->children[0] != this)
		{
			p->removeChild(this);
			p->addChild(this, (ParentManaged)this->pm, RBP_NONE, CHILD_FRONT); // To front of list -> rendered first, below everything else
		}
	}
	else if (layer != -1)
		core->renderObjectLayers[this->layer].moveToBack(this);
}

void RenderObject::enableMotionBlur(int sz, int off)
{
	MotionBlurData *mb = ensureMotionBlur();
	mb->transition = false;
	mb->positions.resize(sz);
	mb->frameOffsetCounter = 0;
	mb->frameOffset = off;
	for (size_t i = 0; i < mb->positions.size(); i++)
	{
		mb->positions[i].position = position;
		mb->positions[i].rotz = rotation.z;
	}
}

void RenderObject::disableMotionBlur()
{
	if(MotionBlurData *mb = this->motionBlur)
	{
		mb->transition = true;
		mb->transitionTimer = 1.0;
	}
}

bool RenderObject::isfhr() const
{
	const RenderObject *p = this;
	bool fh = false;
	do
		if (p->isfh())
			fh = !fh;
	while ((p = p->parent));
	return fh;

}

bool RenderObject::isfvr() const
{
	const RenderObject *p = this;
	bool fv = false;
	do
		if (p->isfv())
			fv = !fv;
	while ((p = p->parent));
	return fv;

}

bool RenderObject::hasRenderPass(const int pass) const
{
	if (pass == renderPass)
		return true;
	for (Children::const_iterator i = children.begin(); i != children.end(); i++)
	{
		if (!(*i)->isDead() && (*i)->hasRenderPass(pass))
			return true;
	}
	return false;
}

bool RenderObject::shouldTryToRender() const
{
	return !parent
		&& alpha.x > 0
		&& (!cull || isOnScreen());
}

bool RenderObject::isVisibleInHierarchy() const
{
	for (const RenderObject *ro = this; ro; ro = ro->parent)
		if (ro->alpha.x <= 0 || ro->alphaMod <= 0)
			return false;
	return true;
}

bool RenderObject::isInputEnabledInHierarchy() const
{
	for (const RenderObject *ro = parent; ro; ro = ro->parent)
		if (!ro->childrenCanReceiveInput())
			return false;
	return true;
}

bool RenderObject::isVisibleInPass(int pass) const
{
	assert(!parent); // This check should be done for root objects only
	assert(pass != RENDER_ALL); // why call this when we already know we don't do passes

	return hasRenderPass(pass);
}

void RenderObject::render(const RenderState& rs) const
{
	assert(parent || layer != LR_NONE);

	/// new (breaks anything?)
	if (alpha.x == 0 || alphaMod == 0) return;

	if (MotionBlurData *mb = this->motionBlur)
	{
		RenderState rx(rs);
		const size_t sz = mb->positions.size();
		const float m = 1.0f / float(sz);
		const float m2 = alpha.x * 0.5f * (mb->transition ? mb->transitionTimer : 1.0f);
		for (size_t i = 0; i < sz; i++)
		{
			const Vector& renderAt = mb->positions[i].position;
			const float renderRotation = mb->positions[i].rotz;
			rx.alpha = (1.0f-(float(i) * m)) * m2;
			renderCall(rx, renderAt, renderRotation);
		}
	}

	renderCall(rs, position, rotation.z);
}

void RenderObject::renderCall(const RenderState& rs, const Vector& renderAt, float renderRotation) const
{
	const Vector renderPos = renderAt + offset;
	renderRotation += rotationOffset.z;

	glPushMatrix();

	if(!parent)
	{
		// Is root object. followCamera has an influence.
		float followCamera = this->followCamera;
		if (!followCamera)
		{
			// Not set for object. Use global layer value
			const RenderObjectLayer& rl = core->renderObjectLayers[layer];
			followCamera = rl.followCamera;
			if(followCamera == 0) // normal object on normal layer
				goto nofollow;
		}

		if (followCamera == 1) // UI overlay or similar; is independent of camera aka stays in the same spot on the screen
		{
			glLoadIdentity();
			glScalef(core->globalResolutionScale.x, core->globalResolutionScale.y,0);
			glTranslatef(renderPos.x, renderPos.y, renderPos.z);
		}
		else // parallax scrolling
		{
			Vector pos = getFollowCameraPosition();
			glTranslatef(pos.x, pos.y, pos.z);
		}
	}
	else
	{
nofollow:
		// The vast majority of objects ends up here. We're a child, or followCamera == 0 and not on a parallax layer.

		glTranslatef(renderPos.x, renderPos.y, renderPos.z);

		if (RenderObject::renderPaths) // TODO: move this to debug render
			debugRenderPaths();
	}

	// Apply rotation and flip
	glRotatef(renderRotation, 0, 0, 1);
	if (isfh())
		glRotatef(180, 0, 1, 0);

	const Vector renderScale = scale * rs.scale;
	glScalef(renderScale.x, renderScale.y, 1);
	glTranslatef(internalOffset.x, internalOffset.y, internalOffset.z);

	for (Children::const_iterator i = children.begin(); i != children.end(); i++)
	{
		if (!(*i)->isDead() && (*i)->renderBeforeParent)
			(*i)->render(rs);
	}


	if (rs.pass == RENDER_ALL || renderPass == RENDER_ALL || rs.pass == renderPass)
	{
		if (texture)
		{
			if (texture->gltexid != lastTextureApplied)
			{
				texture->apply(repeatTexture ? TEX_BORDER_WRAP : TEX_BORDER_CLAMP);
				lastTextureApplied = texture->gltexid;
			}
		}
		else
		{
			if (lastTextureApplied != 0)
			{
				glBindTexture(GL_TEXTURE_2D, 0);
				lastTextureApplied = 0;
			}
		}

		rs.gpu.setBlend(getBlendType());

		// RenderState color applies to everything in the scene graph,
		// so that needs to be multiplied in unconditionally
		{
			Vector col = this->color * rs.color;
			glColor4f(col.x, col.y, col.z, rs.alpha*alpha.x*alphaMod);
		}

		onRender(rs);

		if (renderCollisionShape)
			renderCollision(rs);
	}


	for (Children::const_iterator i = children.begin(); i != children.end(); i++)
	{
		if (!(*i)->isDead() && !(*i)->renderBeforeParent)
			(*i)->render(rs);
	}


	glPopMatrix();
}

void RenderObject::renderCollision(const RenderState& rs) const
{
}

void RenderObject::debugRenderPaths() const
{
	if(!position.data)
		return;

	const size_t N = position.data->path.getNumPathNodes();
	if(!N)
		return;

	glLineWidth(4);

	glColor4f(1.0f, 1.0f, 1.0f, 0.5f);
	glBindTexture(GL_TEXTURE_2D, 0);

	glBegin(GL_LINES);
	for (size_t i = 0; i < N-1; i++)
	{
		const VectorPathNode a = position.data->path[i];
		const VectorPathNode b = position.data->path[i+1];
		glVertex2f(a.value.x-position.x, a.value.y-position.y);
		glVertex2f(b.value.x-position.x, b.value.y-position.y);
	}
	glEnd();

	glPointSize(20);
	glBegin(GL_POINTS);
	glColor4f(0.5,0.5,1,1);
	for (size_t i = 0; i < N; i++)
	{
		const VectorPathNode& a = position.data->path[i];
		glVertex2f(a.value.x-position.x, a.value.y-position.y);
	}
	glEnd();
}

void RenderObject::addDeathNotify(RenderObject *r)
{
	deathNotifications.remove(r);
	deathNotifications.push_back(r);
}

void RenderObject::deathNotify(RenderObject *r)
{
	deathNotifications.remove(r);
}

void RenderObject::lookAt(const Vector &pos, float t, float minAngle, float maxAngle, float offset)
{
	Vector myPos = this->getWorldPosition();
	float angle = 0;

	if (myPos.x == pos.x && myPos.y == pos.y)
	{
		return;
	}
	MathFunctions::calculateAngleBetweenVectorsInDegrees(myPos, pos, angle);

	RenderObject *p = parent;
	while (p)
	{
		angle -= p->rotation.z;
		p = p->parent;
	}

	const bool ishfh = this->isfhr();

	if (ishfh)
	{
		angle = 180-angle;



		offset = -offset;
	}
	angle += offset;
	if (angle < minAngle)
		angle = minAngle;
	if (angle > maxAngle)
		angle = maxAngle;

	int amt = 10;
	if (ishfh)
	{
		if (pos.x < myPos.x-amt)
		{
			angle = 0;
		}
	}
	else
	{
		if (pos.x > myPos.x+amt)
		{
			angle = 0;
		}
	}

	rotation.interpolateTo(Vector(0,0,angle), t);
}

void RenderObject::update(float dt)
{
	if (ignoreUpdate)
	{
		return;
	}
	if (useOldDT)
	{
		dt = core->get_old_dt();
	}
	if (!isDead())
	{
		onUpdate(dt);
	}
}

void RenderObject::removeChild(RenderObject *r)
{
	r->parent = 0;
	Children::iterator oldend = children.end();
	Children::iterator newend = std::remove(children.begin(), oldend, r);
	if(oldend != newend)
	{
		children.resize(std::distance(children.begin(), newend));
		return;
	}

	for (Children::iterator i = children.begin(); i != children.end(); i++)
	{
		(*i)->removeChild(r);
	}
}

void RenderObject::safeKill()
{
	alpha = 0;
	life = 0;
	onEndOfLife();

	for (RenderObjectList::iterator i = deathNotifications.begin(); i != deathNotifications.end(); i++)
	{
		(*i)->deathNotify(this);
	}

	if (this->parent)
	{
		_markedForDelete = true;
	}
	else
	{
		core->enqueueRenderObjectDeletion(this);
	}
}

Vector RenderObject::getNormal() const
{
	float a = MathFunctions::toRadians(getAbsoluteRotation().z);
	return Vector(sinf(a),cosf(a));
}

void RenderObject::rotateToVec(const Vector &addVec, float time, float offsetAngle)
{
	if (addVec.x == 0 && addVec.y == 0)
	{
		rotation.interpolateTo(Vector(0,0,0), time, 0);
		return;
	}

	const float angle = MathFunctions::getAngleToVector(addVec, offsetAngle);

	// Make the interpolation take the short way around
	if (rotation.z <= -90 && angle >= 90)
		rotation.z += 360;
	if (rotation.z >= 90 && angle <= -90)
		rotation.z -= 360;

	if (time == 0)
		rotation = Vector(0,0,angle); // also stops a running interpolation // FIXME: Why does op= do this and interpolateTo(..., 0) not? Should be unified
	else
		rotation.interpolateTo(Vector(0,0,angle), time, 0);
}

Vector RenderObject::getForward() const
{
	const mat4 m = matrixChain(this);
	Vector r(-m[1][0], -m[1][1]);
	r.normalize2D();
	return r;
}

Vector RenderObject::getAbsoluteRotation() const
{
	Vector r = rotation;
	if (parent)
	{
		return parent->getAbsoluteRotation() + r;
	}
	return r;
}

void RenderObject::onUpdate(float dt)
{
	if (isDead()) return;

	if(!updateLife(dt))
		return;

	position += velocity * dt;
	velocity += gravity * dt;
	position.update(dt);
	velocity.update(dt);
	gravity.update(dt);
	scale.update(dt);
	rotation.update(dt);
	color.update(dt);
	alpha.update(dt);
	offset.update(dt);
	internalOffset.update(dt);
	rotationOffset.update(dt);

	if(!children.empty())
	{
		bool hasChildrenToDelete = false;
		for (size_t i = 0; i < children.size(); i++)
		{
			RenderObject *ch = children[i];
			if (shareAlphaWithChildren)
				ch->alpha.x = this->alpha.x;
			if (shareColorWithChildren)
				ch->color = this->color;

			if (ch->pm != PM_NONE)
			{
				ch->update(dt);
			}
			hasChildrenToDelete |= ch->_markedForDelete;
		}

		if (hasChildrenToDelete)
		{
			size_t w = 0;
			const size_t N = children.size();
			for (size_t i = 0; i < N; ++i)
			{
				RenderObject *ro = children[i];
				if(ro->_markedForDelete)
				{
					ro->parent = NULL;
					ro->destroy();
					if(ro->pm == PM_POINTER)
						delete ro;
				}
				else
					children[w++] = ro;
			}
			children.resize(w);
		}
	}

	if (MotionBlurData *mb = this->motionBlur)
	{
		if(!mb->transition)
		{
			if (mb->frameOffsetCounter >= mb->frameOffset)
			{
				mb->frameOffsetCounter = 0;
				mb->positions[0].position = position;
				mb->positions[0].rotz = rotation.z;
				for (int i = mb->positions.size()-1; i > 0; i--)
				{
					mb->positions[i] = mb->positions[i-1];
				}
			}
			else
				mb->frameOffsetCounter ++;
		}
		else
		{
			mb->transitionTimer -= dt*2;
			if (mb->transitionTimer <= 0)
				freeMotionBlur();
		}
	}
}

bool RenderObject::updateLife(float dt)
{
	if (decayRate > 0)
	{
		life -= decayRate*dt;
		if (life<=0)
		{
			safeKill();
			return false;
		}
	}
	if (fadeAlphaWithLife && !alpha.isInterpolating())
	{

		alpha = life/maxLife;
	}
	return true;
}

void RenderObject::unloadDevice()
{
	for (Children::iterator i = children.begin(); i != children.end(); i++)
	{
		(*i)->unloadDevice();
	}
}

void RenderObject::reloadDevice()
{
	for (Children::iterator i = children.begin(); i != children.end(); i++)
	{
		(*i)->reloadDevice();
	}
}

MotionBlurData* RenderObject::ensureMotionBlur()
{
	MotionBlurData *mb = this->motionBlur;
	if(!mb)
	{
		mb = new MotionBlurData;
		this->motionBlur = mb;
	}
	return mb;
}

void RenderObject::freeMotionBlur()
{
	if(motionBlur)
	{
		delete motionBlur;
		motionBlur = NULL;
	}
}

bool RenderObject::setTexture(const std::string &n)
{
	CountedPtr<Texture> tex = core->getTexture(n);
	setTexturePointer(tex);
	return tex->success;
}

void RenderObject::addChild(RenderObject *r, ParentManaged pm, RenderBeforeParent rbp, ChildOrder order)
{
	if (r->parent)
	{
		errorLog("Engine does not support multiple parents");
		return;
	}

	if (order == CHILD_BACK)
		children.push_back(r);
	else
		children.insert(children.begin(), r);

	r->pm = pm;

	if (rbp == RBP_OFF)
		r->renderBeforeParent = 0;
	else if (rbp == RBP_ON)
		r->renderBeforeParent = 1;

	r->parent = this;
}

void RenderObject::setOverrideCullRadius(float ovr)
{
	overrideCullRadiusSqr = ovr * ovr;
}

bool RenderObject::isCoordinateInRadius(const Vector &pos, float r) const
{
	Vector d = pos-getRealPosition();

	return (d.getSquaredLength2D() < r*r);
}

Vector RenderObject::getFollowCameraPosition(const Vector& v) const
{
	assert(layer != LR_NONE);
	assert(!parent); // this makes no sense when we're not a root object
	if(neverFollowCamera)
		return v;
	const RenderObjectLayer &rl = core->renderObjectLayers[layer];
	Vector M = rl.followCameraMult;
	float F = followCamera;
	if(!F)
		F = rl.followCamera;
	if (F <= 0)
		return v;

	/* Originally, not accounting for parallax lock on an axis, this was:
		pos = v - core->screenCenter;
		pos *= F;
		pos = core->screenCenter + pos;
	*/

	// uppercase are effectively constants that are not per-object
	// lowercase are per-object

	// more concise math:
	//const Vector pos = (v - core->screenCenter) * F + core->screenCenter;
	//return v * (Vector(1,1) - M) + (pos * M); // lerp

	// optimized and rearranged
	const Vector C = core->screenCenter;
	const Vector M1 = Vector(1,1) - M;
	const Vector T = C * (1 - F);

	const Vector pos = T + (F * v);
	return v * M1 + (pos * M); // lerp, used to select whether to use original v or parallax-corrected v
}

bool RenderObject::isRectPartiallyOnScreen() const
{
	Vector p = getTopParent()->getFollowCameraPosition(getWorldPosition());
	p = core->getWindowPosition(p);
	Vector sz = Vector(width, height) * getRealScale();
	return core->isRectInWindowCoordsPartiallyOnScreen(p, sz);
}

bool RenderObject::isRectFullyOnScreen() const
{
	Vector p = getTopParent()->getFollowCameraPosition(getWorldPosition());
	p = core->getWindowPosition(p);
	Vector sz = Vector(width, height) * getRealScale();
	return core->isRectInWindowCoordsFullyOnScreen(p, sz);
}

bool RenderObject::isCenterOnScreenWithMargin(const Vector& margin) const
{
	Vector p = getTopParent()->getFollowCameraPosition(getWorldPosition());
	p = core->getWindowPosition(p);
	return core->isPointInWindowCoordsOnScreenWithMargin(p, margin);
}
