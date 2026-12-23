// Inline functions some game files call without including their bodies (Visual C++ finds them in another file's object):
// taking part of them here puts a copy in this one.
#include "SlCore/Common/SlStringT.h"
#include "SlRender/Common/SlTexture.h"
#include "SlRender/Common/SlTexture.inl"
#include "SeParticle/Common/SeParticleAffectorNode.inl"
void (SlTexture::*g_slInlineBodies_textureCreate)(SlRenderContext&, const SlTextureCreationParams&) = &SlTexture::Create;
struct SlInlineBodies_Definition : SeDefinitionParticleAffectorNode { __attribute__((used, optnone, noinline)) ~SlInlineBodies_Definition(); };
SlInlineBodies_Definition::~SlInlineBodies_Definition() {}
struct SlInlineBodies_Instance : SeInstanceParticleAffectorNode { __attribute__((used, optnone, noinline)) ~SlInlineBodies_Instance(); };
SlInlineBodies_Instance::~SlInlineBodies_Instance() {}
