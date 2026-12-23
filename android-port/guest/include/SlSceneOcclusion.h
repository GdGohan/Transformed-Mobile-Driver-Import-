#pragma once
// Not in the original: a quicker program for the occlusion (guest/src/SlSceneOcclusion.cpp), in place of the one the material has just set
class SlRenderContext;
bool SlSceneOcclusion_Set(SlRenderContext& context, const float (*projection)[4], const float (*inverse)[4]);
void SlSceneOcclusion_Done(SlRenderContext& context);
void SlSceneOcclusion_Off(bool off);  // (to compare)
