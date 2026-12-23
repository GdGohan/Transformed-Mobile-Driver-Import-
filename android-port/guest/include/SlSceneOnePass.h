#pragma once
// Not in the original: the shadow mask, the sun, the ambient volumes, the occlusion and the fog drawn as one quad instead of each
// as its own pass over the whole screen (see guest/src/SlSceneOnePass.cpp)
class SlRenderContext; class SlSceneManager; class SlSceneTask;
class SlScenePSSMMaskTask; class SlSceneDeferredShadingTask; class SlSceneDeferredGIShadingTask; class SlSceneSSAOFogTask;
// the tasks of the window about to be drawn
void SlSceneOnePass_Begin(SlScenePSSMMaskTask*, SlSceneDeferredShadingTask*, SlSceneDeferredGIShadingTask*, SlSceneSSAOFogTask*);
// ... and the two that follow: the lit scene copied to another picture, for the water to read while it is drawn in that other one
class SlSceneCopyRenderTargetTask; class SlTexture;
void SlSceneOnePass_BeginCopy(SlSceneCopyRenderTargetTask*, SlSceneTask* water, SlTexture* from, SlTexture* to);
// at each task of the list: true when it is done already (the first of the four draws them all, if it can)
bool SlSceneOnePass_Handle(SlRenderContext&, SlSceneManager*, SlSceneTask*);
