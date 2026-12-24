// Not in the original: a quicker program for the occlusion (guest/src/scene/SlSceneOcclusion.cpp), in place of the one
// that the material has just set. Called by the game's SlSceneSSAOTask.cpp.
#pragma once

class SlRenderContext;

// Before the drawing. False: this projection is not the usual one, and the material's own program stays.
bool SlSceneOcclusion_Set(SlRenderContext& context, const float (*projection)[4], const float (*inverse)[4]);

// After the drawing: the material's program back.
void SlSceneOcclusion_Done(SlRenderContext& context);

// Off for now, to compare the two.
void SlSceneOcclusion_Off(bool off);
