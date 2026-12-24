// Not in the original: the light of the scene drawn in one pass over the screen.
//
// The phone's graphics chip pays for every pass over the screen by fetching and storing all of it. The original lights
// the scene in four of them (the shadow mask by splits, the sun, the ambient light volumes, the occlusion and fog into
// another target), each reading the same few textures again. This draws the same sums in one quad: the point and spot
// lights first, then the rest over them, what is there already scaled by the (coloured) occlusion and fog through the
// blending. A task that it can't do it for draws itself as always.
//
// In the same way it saves the pass that copies the scene for the water (SlSceneOnePass_BeginCopy).
//
// Environment variables, for testing and measuring:
//   SART_ONEPASS       0: off, everything as in the original
//                      2: every 60th frame lit both ways, saved as save/lit<n>_one.raw and _apart.raw
//                      3: what neither this nor the sky covers, in purple
//                      5: every 300th frame lit in several ways, saved as save/lit<n>_<way>.raw
//   SART_LIGHTWAYS     a row of ways (enum Way): each frame takes the next
//   SART_ONETEST       1: each frame another kind of the program, with parts left out
//   SART_SHADOWSHARED  how a wide shadow is filtered (Shared)
//   SART_HALFLIMITS    <a>,<b>: when a pixel doesn't take the half size shadow (kHalfMove)
//   SART_COPYSCENE     1: the scene is copied in every frame
#include "SlSceneOnePass.h"
#include "SlSceneManager/Common/SlSceneCamera.h"
#include "SlSceneManager/Common/SlScenePSSMMaskTask.h"
#include "SlSceneManager/Common/SlScenePSSMTask.h"
#include "SlSceneManager/Common/SlSceneDeferredShadingTask.h"
#include "SlSceneManager/Common/SlSceneCopyRenderTargetTask.h"
#include "SlSceneManager/Common/SlSceneSSAOTask.h"
#include "SlSceneManager/Common/SlSceneSSAOFogTask.h"
#include "SlSceneManager/Common/SlSceneManager.h"
#include "SlSceneManager/Common/SlSceneManager.inl"
#include "SlSceneManager/Common/SlSceneLight.h"
#include "SlGI/Common/SlGIDeferredShadingTask.h"
#include "SlRender/Common/SlTexture.h"
#include "SlRender/Common/SlTexture.inl"
#include "SlRender/PcDx9/SlTexture_Platform.h"
#include "SlRender/PcDx9/SlRenderContext.h"
#include "SlRender/PcDx9/SlRenderer_Platform.h"
#include "SlRender/Common/SlRenderer.h"
#include "SlRender/Common/SlRenderStateManager.h"
#include "SlRender/Common/SlRenderTarget.h"
#include "SlRender/Common/SlMaterial2.h"
#include "SlRender/Common/SlDisplay.h"
#include "SlRender/Common/SlLight.h"
#include "SlModel/Common/SlCamera.h"
#include "SlModel/Common/SlModelLibrary.h"
#include "SlMaths/Common/SlMatrix4.h"
#include "SlMaths/Common/SlMatrix4Helpers.h"
#include "SlMaths/Common/SlSimd.h"
#include "SlSceneOnePassShaders.h"
#include <d3d9.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Draw is long, as one function to the compiler; the parts of it that could be put apart are marked with this.
#define PART static inline __attribute__((always_inline))

namespace
{
	// ---- what the programs and this file have to agree about (SlSceneOnePassShaders.h explains them)

	enum Stage
	{
		kHalfStage = 6,    // (the engine's own: put back after)
		kVolume2Stage = 7, // (the last of the engine's own)
		kDepthStage = 8,
		kShadowStage,
		kGlowStage,
		kColourStage,
		kNormalStage,
		kOcclusionStage,
		kVolume0Stage,
		kVolume1Stage,
		kStageCount
	};

	enum Constant
	{
		kDepthTint = 0,
		kSunDirection = 1,
		kSunColour = 2,
		kAmbient = 3,
		kFogRange = 4,
		kFogColour = 5,
		kCellMove = 6,
		kToWorld = 9,
		kDiffuseBlend = 12,
		kShineBlend = 13,
		kSpheres = 14,
		kFades = 17,
		kSplitScale = 18,
		kSplitMove = 21,
		kBias = 27,
		kShadowSize = 28,
		kWeights = 29,
		kTint = 30,
		kFogHeight = 31,
		kPitches = 32,
		kHalfMove = 33,
		kConstantCount
	};

	const unsigned int kSplits = 3; // of the shadow: near, middle, far

	// ---- values of D3DSAMP_MIPMAPLODBIAS that are orders to the port's Direct3D 9 (third_party/dxvk, d3d9_device.cpp)

	const DWORD kReadFour = MAKEFOURCC('G', 'E', 'T', '4'); // one read of this stage gives four texels
	const DWORD kReadOne = MAKEFOURCC('G', 'E', 'T', '1');
	// about the picture of the scene, in stage 6: say from here on whether it is read; make it when something reads it;
	// was it read? (S_FALSE: yes)
	const DWORD kWatchScene = MAKEFOURCC('S', 'C', 'N', 'W');
	const DWORD kCopySceneWhenRead = MAKEFOURCC('S', 'C', 'N', 'L');
	const DWORD kWasSceneRead = MAKEFOURCC('S', 'C', 'N', 'E');

	// ---- ways of drawing, for measuring

	enum Way
	{
		kUsual = '0',
		kNoShadow = '1',
		kNoVolumes = '2',
		kNoShadowNorVolumes = '3',
		kNarrowShadow = '4',
		kNothing = '5',
		kBothSplits = '6',   // those pixels that look for themselves do so in both splits
		kFourTogether = '7', // four pixels looking together
		kByItself = 'R'      // every pixel works out the whole filter itself
	};

	// ---- the programs

	IDirect3DVertexShader9* s_vertex = 0;

	// How a wide shadow is filtered, for BROAD in the program: 1 every pixel looks for itself, 2 four pixels look
	// together, 3 the shadow at half size first. By SART_SHADOWSHARED: 0, 2, or anything else.
	const char* Shared()
	{
		static const char* const s_env = getenv("SART_SHADOWSHARED");
		return s_env == 0 ? "3" : s_env[0] == '0' ? "1" : s_env[0] == '2' ? "2" : "3";
	}

	// whether several ways of drawing are to be told apart
	bool Measuring()
	{
		static const bool s_on =
			getenv("SART_LIGHTWAYS") != 0 || (getenv("SART_ONEPASS") != 0 && getenv("SART_ONEPASS")[0] == '5');
		return s_on;
	}

	// the half size shadow: its program and target
	IDirect3DPixelShader9* s_halfProgram = 0;
	IDirect3DTexture9* s_half = 0;
	unsigned int s_halfWidth = 0;
	unsigned int s_halfHeight = 0;

	bool MakeHalf(IDirect3DDevice9* device, unsigned int width, unsigned int height)
	{
		if (s_halfProgram == 0)
		{
			ID3DBlob* code = 0;
			const D3D_SHADER_MACRO macros[] = {
				{"VOLUMES", "0"}, {"BROAD", "3"}, {"HEIGHT", "0"}, {"HALF", "1"}, {0, 0}};
			if (D3DCompile(kPixel, sizeof(kPixel) - 1, 0, macros, 0, "main", "ps_3_0", 0, 0, &code, 0) != S_OK ||
				device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_halfProgram) !=
					D3D_OK)
			{
				return false;
			}
			code->Release();
		}
		if (s_half != 0 && (s_halfWidth != width || s_halfHeight != height))
		{
			s_half->Release();
			s_half = 0;
		}
		if (s_half == 0)
		{
			s_halfWidth = width;
			s_halfHeight = height;
			return device->CreateTexture(
					   width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_G16R16F, D3DPOOL_DEFAULT, &s_half, 0) == D3D_OK;
		}
		return true;
	}

	// the kinds of the program for the light
	enum
	{
		kVolumes = 1, // with the ambient light volumes
		kBroad = 2,   // with a wide shadow filter
		kHeight = 4,  // with ground fog
		kKinds = 8
	};

	IDirect3DPixelShader9* s_pixel[kKinds];
	bool s_missing[kKinds];

	// the ones for measuring, by their TEST
	const unsigned int kTests = 10;
	IDirect3DPixelShader9* s_tests[kTests];

	bool s_broken = false;

	// (all of them compiled beforehand by scripts/shader_variants.py and make_shaders.py)
	bool MakePrograms(IDirect3DDevice9* device, unsigned int kind)
	{
		if (s_vertex != 0 && s_pixel[kind] != 0)
		{
			return true;
		}
		if (s_broken || s_missing[kind])
		{
			return false;
		}

		ID3DBlob* code = 0;
		if (s_vertex == 0 &&
			D3DCompile(kVertex, sizeof(kVertex) - 1, 0, 0, 0, "main", "vs_3_0", 0, 0, &code, 0) == S_OK)
		{
			device->CreateVertexShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_vertex);
			code->Release();
			code = 0;
		}
		const D3D_SHADER_MACRO macros[] = {{"VOLUMES", (kind & kVolumes) != 0 ? "1" : "0"},
			{"BROAD", (kind & kBroad) == 0 ? "0" : Shared()}, {"HEIGHT", (kind & kHeight) != 0 ? "1" : "0"}, {0, 0}};
		if (D3DCompile(kPixel, sizeof(kPixel) - 1, 0, macros, 0, "main", "ps_3_0", 0, 0, &code, 0) == S_OK)
		{
			device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_pixel[kind]);
			code->Release();
			code = 0;
		}

		// 1 to 6 for SART_ONETEST; 6 and 7 for telling ways apart, where 7 is the usual program with BROAD 2
		if (getenv("SART_ONETEST") != 0 || Measuring())
		{
			static const char* const kDigits[kTests] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
			for (unsigned int i = Measuring() ? 6 : 1; i < (Measuring() ? 8 : 7); ++i)
			{
				const D3D_SHADER_MACRO macros[] = {{"VOLUMES", i == 2 ? "0" : "1"},
					{"BROAD", i == 7   ? "2"
							  : i == 6 ? Shared()
									   : "0"},
					{"HEIGHT", "0"}, {"TEST", kDigits[i == 7 ? 0 : i]}, {0, 0}};
				if (D3DCompile(kPixel, sizeof(kPixel) - 1, 0, macros, 0, "main", "ps_3_0", 0, 0, &code, 0) == S_OK)
				{
					device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_tests[i]);
					code->Release();
					code = 0;
				}
			}
		}
		s_broken = s_vertex == 0;
		s_missing[kind] = s_pixel[kind] == 0;
		return !s_broken && !s_missing[kind];
	}

	// ---- the tasks of the window that is being drawn (SlSceneOnePass_Begin)

	SlScenePSSMMaskTask* s_mask;
	SlSceneDeferredShadingTask* s_shading;
	SlSceneDeferredGIShadingTask* s_volumes;
	SlSceneSSAOFogTask* s_fog;
	bool s_done;

	// ---- drawing

	// The state of Direct3D for the quad, and the values for it. It is drawn at the far end: where nothing has been
	// drawn there is only the sky to come, and no light to work out.
	const D3DRENDERSTATETYPE kStates[] = {D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_STENCILENABLE, D3DRS_ALPHATESTENABLE,
		D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_CULLMODE, D3DRS_FILLMODE,
		D3DRS_COLORWRITEENABLE, D3DRS_SRGBWRITEENABLE, D3DRS_ZFUNC};
	const DWORD kValues[] = {D3DZB_TRUE, FALSE, FALSE, FALSE, TRUE, D3DBLEND_ONE, D3DBLEND_SRCCOLOR2, D3DBLENDOP_ADD,
		D3DCULL_NONE, D3DFILL_SOLID, 0xF, FALSE, D3DCMP_GREATER};
	const unsigned int kStateCount = sizeof(kStates) / sizeof(kStates[0]);

	const unsigned int kSamplerStates = 8;

	// a corner of the quad: its place (4 numbers) and what kPixel gets (4, 3 and 4)
	const unsigned int kCornerFloats = 15;
	const DWORD kCornerFormat =
		D3DFVF_XYZW | D3DFVF_TEX3 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE3(1) | D3DFVF_TEXCOORDSIZE4(2);

	// (the same question as the engine asks before it draws a light)
	bool IsLitBy(const SlSceneDeferredShadingTask* shading, const SlSceneLight* light)
	{
		const unsigned int mask = shading->m_sceneCamera.Get()->m_gatherMask;
		return (shading->m_modelMask & light->m_passFlags) != 0 && mask != 0 && (light->m_layerMask & mask) != 0;
	}

	void SetTexture(
		IDirect3DDevice9* device, unsigned int stage, const SlTexture* texture, bool linear, bool four = false)
	{
		device->SetTexture(
			stage, texture != 0 ? texture->m_platform.m_pTexture : 0); // (none: the occlusion switched off)
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, linear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, linear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, 0);
		device->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, four ? kReadFour : kReadOne);
		if (!four)
		{
			device->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, 0);
		}
	}

	// why the passes are drawn apart after all; the numbers in the log
	enum Reason
	{
		kSwitchedOff = 1,
		kOtherSuns = 2, // more than one, or one without a shadow
		kNoSun = 3,
		kFilterTooWide = 4,
		kNoVertexProgram = 5,
		kSplitsTurned = 6, // the splits' shadow textures don't lie the same way around
		kNoHalfShadow = 7,
		kOtherShadow = 8,
		kTaskOff = 9, // + 1 the sun's, + 2 the volumes', + 4 the fog's
		kNotWholePicture = 20,
		kNoProgram = 30,     // + the kind
		kVolumeMissing = 100 // + 1, 2 and 4 for those that are there
	};

	// always false; in the log when the reason changes
	bool Not(int reason)
	{
		static int s_last = 0;
		if (reason != s_last)
		{
			s_last = reason;
			char text[64];
			snprintf(text, sizeof(text), "one lighting pass: not possible (%d)\n", reason);
			OutputDebugStringA(text);
		}
		return false;
	}

	// The splits' shadow textures lie the same way around, so one ray does for the three: the first one's (toShade),
	// and what the others are of it.
	PART bool CompareSplits(const SlSimdMath::SlMatrix4 (&matrices)[4], float (&toShade)[kSplits][4],
		float (&splitScale)[kSplits][3], float (&splitMove)[kSplits][3])
	{
		for (unsigned int i = 0; i < kSplits; ++i)
		{
			float m[3][4];
			SlMatrix4_StoreTransposed3x4(m[0], matrices[i]);
			if (i == 0)
			{
				memcpy(toShade, m, sizeof(m));
			}
			for (unsigned int j = 0; j < 3; ++j)
			{
				const float* const a = toShade[j];
				const float along =
					(m[j][0] * a[0] + m[j][1] * a[1] + m[j][2] * a[2]) / (a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
				const float off =
					fabsf(m[j][0] - along * a[0]) + fabsf(m[j][1] - along * a[1]) + fabsf(m[j][2] - along * a[2]);
				if (!(off <= 1e-3f * (fabsf(m[j][0]) + fabsf(m[j][1]) + fabsf(m[j][2]))))
				{
					return Not(kSplitsTurned);
				}
				splitScale[i][j] = along;
				splitMove[i][j] = m[j][3];
			}
		}
		return true;
	}

	PART void SetFog(float (&c)[kConstantCount][4], const SlRenderContext& context, bool ground)
	{
		const float fogLength = context.m_fogParams[1] - context.m_fogParams[0];
		c[kFogRange][0] = context.m_fogParams[0];
		c[kFogRange][1] = fogLength != 0.0f ? 1.0f / fogLength : 0.0f;
		c[kFogRange][2] = context.m_fogParams[2];
		if (ground)
		{
			const float high = context.m_groundFog[1] - context.m_groundFog[0];
			c[kFogHeight][0] = context.m_groundFog[0];
			c[kFogHeight][1] = high != 0.0f ? 1.0f / high : 1e30f;
			c[kFogHeight][2] = context.m_groundFog[2];
		}
	}

	// toCell: from a point as the camera sees it to its place in the light volumes
	PART void SetVolumes(float (&c)[kConstantCount][4], const SlSimdMath::SlMatrix4& world, float (&toCell)[3][4])
	{
		for (unsigned int i = 0; i < 3; ++i)
		{
			const float low = (&s_volumes->m_box.m_min.X())[i];
			const float scale = 1.0f / ((&s_volumes->m_box.m_max.X())[i] - low);
			for (unsigned int j = 0; j < 4; ++j)
			{
				c[kToWorld + i][j] = world.row[j][i];
				toCell[i][j] = (world.row[j][i] - (j == 3 ? low : 0.0f)) * scale;
			}
		}
		for (unsigned int i = 0; i < 4; ++i)
		{
			c[kDiffuseBlend][i] = s_volumes->m_vectorA[i];
			c[kShineBlend][i] = s_volumes->m_vectorB[i] * (i == 3 ? 64.0f : 1.0f);
		}
	}

	PART void SetShadow(float (&c)[kConstantCount][4], const SlScenePSSMTask* shadows, const SlTexture* shadow,
		const SlTexture* output, const SlSimdMath::SlMatrix4& world, const float (&toCell)[3][4],
		const float (&splitScale)[kSplits][3], const float (&splitMove)[kSplits][3], const float (&reach)[kSplits])
	{
		for (unsigned int i = 0; i < kSplits; ++i)
		{
			memcpy(c[kSpheres + i], &shadows->m_viewSpheres[i], sizeof(float) * 4);
			c[kFades][i] = 1.0f / (c[kSpheres + i][3] - s_mask->m_fade * c[kSpheres + i][3]);
			c[kWeights][i] = 1.0f / (reach[i] * reach[i]);
		}
		for (unsigned int i = 0; i < kSplits; ++i)
		{
			memcpy(c[kSplitScale + i], splitScale[i], sizeof(splitScale[i]));
			memcpy(c[kSplitMove + i], splitMove[i], sizeof(splitMove[i]));
			c[kCellMove][i] = toCell[i][3];
		}
		c[kCellMove][3] = world.row[3][1];
		c[kBias][3] = s_mask->m_softness == 1.0f ? 1.0f : 0.0f;
		c[kFades][3] = 1.0f - s_mask->m_fade;
		const float extent = shadows->m_extent * 2.0f;
		c[kBias][0] = s_mask->m_softNear / extent;
		c[kBias][1] = s_mask->m_softFar / extent;
		c[kBias][2] = s_mask->m_softness;
		c[kShadowSize][0] = static_cast<float>(shadow->m_width);
		c[kShadowSize][1] = static_cast<float>(shadow->m_height);
		c[kShadowSize][2] = 1.0f / c[kShadowSize][0];
		c[kShadowSize][3] = 1.0f / c[kShadowSize][1];

		c[kHalfMove][0] = 0.5f / static_cast<float>(output->m_width);
		c[kHalfMove][1] = 0.5f / static_cast<float>(output->m_height);
		c[kHalfMove][2] = 0.003f;
		c[kHalfMove][3] = 0.24f;
	}

	// The point and spot lights, by the engine itself; it also leaves in the shared constants what the original does.
	PART void DrawOtherLights(
		SlRenderContext& context, SlSceneManager* scene, const SlSceneLight* sun, SlSimdMath::SlVector4& ambient)
	{
		SlModelLibrary::SetWorldMatrix(context, g_SlMatrix4_Identity);
		ambient = g_SlVector4_Zero;
		for (unsigned int i = 0; i < scene->GetType1LightCount(); ++i)
		{
			const SlSceneRef<SlSceneLight> light = scene->m_type1Lights[i];
			if (IsLitBy(s_shading, light.Get()))
			{
				(SlSimdMath::SlVec(light->m_light.Get()->m_colour) + SlSimdMath::SlVec(ambient)).Store(ambient);
			}
		}
		SlModelLibrary::SetAmbient(context, ambient);
		SlModelLibrary::SetLight(context, sun->m_matrix, 0, const_cast<SlSceneLight*>(sun)->m_light.Get());
		s_shading->RenderLights(context, scene);
	}

	PART void PutBack(SlRenderContext& context, IDirect3DDevice9* device)
	{
		for (unsigned int i = kDepthStage; i < kStageCount; ++i)
		{
			device->SetTexture(i, 0);
		}
		device->SetSamplerState(kShadowStage, D3DSAMP_MIPMAPLODBIAS, kReadOne);
		device->SetSamplerState(kShadowStage, D3DSAMP_MIPMAPLODBIAS, 0);
		device->SetVertexShader(context.m_pVertexShader);
		device->SetPixelShader(context.m_pPixelShader);
		for (unsigned int i = 0; i < kStateCount; ++i)
		{
			if (context.m_renderStates[kStates[i]] != kValues[i])
			{
				device->SetRenderState(kStates[i], context.m_renderStates[kStates[i]]);
			}
		}
		// (the shared constants the engine takes for set)
		context.m_pixelConstantsSet = 0;
	}

	// Draws the light of the whole scene. False: it can't be done in this frame, and nothing has been drawn. asked: a
	// Way, or 0 for the one that SART_LIGHTWAYS says.
	bool Draw(SlRenderContext& context, SlSceneManager* scene, char asked = 0)
	{
		// 1. can it be done?
		static const char* const s_env = getenv("SART_ONEPASS");
		SlSceneSSAOTask* const occlusion = s_fog->m_ssaoTask.Get();
		const SlScenePSSMTask* const shadows = s_mask->m_shadowTask.Get();
		const SlTexture* const output = occlusion != 0 ? occlusion->m_output.Get() : 0;
		if ((s_env != 0 && s_env[0] == '0') || SlRenderer_IsDeferredShading() == 0 || SlScenePSSMTask::s_quality == 0)
		{
			return Not(kSwitchedOff);
		}
		if (shadows == 0 || shadows->m_cascadeCount != 3 || s_mask->m_mode == 1)
		{
			return Not(kOtherShadow);
		}
		if (s_shading->m_enabled == 0 || s_volumes->m_enabled == 0 || s_fog->m_enabled == 0)
		{
			return Not(
				kTaskOff + (s_shading->m_enabled == 0) + 2 * (s_volumes->m_enabled == 0) + 4 * (s_fog->m_enabled == 0));
		}
		if (SlSceneSSAOTask::s_bMultiViewportLowQualityEnabled != 0 || output == 0 ||
			s_shading->m_viewport.m_width != output->m_width || s_shading->m_viewport.m_height != output->m_height)
		{
			return Not(kNotWholePicture);
		}
		const SlSceneLight* sun = 0; // (one, with a shadow)
		for (unsigned int i = 0; i < scene->GetLightCount(); ++i)
		{
			const SlSceneRef<SlSceneLight> light = scene->m_lights[i];
			if (IsLitBy(s_shading, light.Get()))
			{
				if (sun != 0 || light->m_castShadows == 0)
				{
					return Not(kOtherSuns);
				}
				sun = light.Get();
			}
		}
		const bool volumes = s_volumes->m_giEnabled != 0 && s_volumes->m_giTexture0.Get() != 0 &&
							 s_volumes->m_giTexture1.Get() != 0 && s_volumes->m_giTexture2.Get() != 0;
		IDirect3DDevice9* const device = context.m_pDevice;
		if (sun == 0 || (s_volumes->m_giEnabled != 0 && !volumes))
		{
			return Not(sun == 0
						   ? kNoSun
						   : kVolumeMissing + (s_volumes->m_giTexture0.Get() != 0) +
								 2 * (s_volumes->m_giTexture1.Get() != 0) + 4 * (s_volumes->m_giTexture2.Get() != 0));
		}

		// 2. the camera and the shadow
		SlSceneCamera* const view = s_mask->m_sceneCamera.Get();
		SlCamera* const camera = view->m_pCamera.Get();
		SlModelLibrary::SetViewMatrix(context, view->m_viewMatrix);
		camera->Set(context);
		SlSimdMath::SlMatrix4 matrices[4];
		SlSimdMath::SlVector4 scales[4];
		s_mask->SetupShadowConstantsAndMatrices(context, s_mask->m_depth, matrices, scales);
		const SlTexture* const shadow = shadows->m_shadowTexture.Get();
		// how far the filter of each split reaches, and how far apart its groups of four texels are; both in texels. At
		// two texels apart every texel within reach is looked at
		float reach[kSplits];
		float pitches[kSplits];
		const bool ground = context.m_groundFog.Z() > 1e-06f;
		unsigned int kind = (volumes ? kVolumes : 0) | (ground ? kHeight : 0);
		for (unsigned int i = 0; i < kSplits; ++i)
		{
			const float wanted = scales[i][0] * static_cast<float>(shadow->m_width) * 1.25f;
			reach[i] = wanted < 1.5f ? 1.5f : wanted;
			pitches[i] = 0.0f;
			if (reach[i] > (i == 0 ? 2.5f : 2.0f))
			{
				kind |= kBroad;
			}
			pitches[i] = reach[i] > 2.5f ? ceilf((reach[i] + 0.5f) / 1.5f) : 2.0f;
		}
		float toShade[kSplits][4];
		float splitScale[kSplits][3];
		float splitMove[kSplits][3];
		if (!CompareSplits(matrices, toShade, splitScale, splitMove))
		{
			return false;
		}
		// nine groups further apart than that leave a faint pattern in the edge: sixteen, closer together, where it is
		// that wide up close
		const bool wide = reach[0] > 4.0f;
		if (wide)
		{
			pitches[0] = ceilf((reach[0] + 0.5f) * 0.5f);
		}
		const char shared = Shared()[0];
		if (shared != '1') // (sixteen groups for every split)
		{
			kind |= kBroad;
			for (unsigned int i = 0; i < kSplits; ++i)
			{
				const float needed = ceilf((reach[i] + 0.5f) * 0.5f);
				pitches[i] = needed < 2.0f ? 2.0f : needed;
			}
		}
		if (pitches[0] > 8.0f || pitches[1] > 8.0f || pitches[2] > 8.0f)
		{
			return Not(kFilterTooWide);
		}

		// 3. the way of drawing, and its programs. SASRT_PASSTIMES keeps the times of the ways apart, by the TAG
		static const char* const s_ways = getenv("SART_LIGHTWAYS");
		char way = kUsual;
		if (s_ways != 0 && s_ways[0] != 0)
		{
			static unsigned int s_turn = 0;
			way = s_ways[++s_turn % strlen(s_ways)];
			device->SetSamplerState(kShadowStage, D3DSAMP_MIPMAPLODBIAS, MAKEFOURCC('T', 'A', 'G', way));
			kind = way == kNarrowShadow                              ? kind & ~kBroad
				   : way == kNoVolumes || way == kNoShadowNorVolumes ? kind & ~kVolumes
																	 : kind;
		}
		way = asked != 0 ? asked : way;
		if (!MakePrograms(device, kind))
		{
			return Not(s_broken ? kNoVertexProgram : kNoProgram + kind);
		}
		const bool halved = shared == '3' && way != kFourTogether && (output->m_width & 1) == 0 &&
							(output->m_height & 1) == 0 && MakeHalf(device, output->m_width / 2, output->m_height / 2);
		if (shared == '3' && way != kFourTogether && !halved)
		{
			return Not(kNoHalfShadow);
		}

		occlusion->Process(context, scene);

		// 4. the constants
		SlDisplay::BeginScene(context, 0);
		float c[kConstantCount][4];
		memset(c, 0, sizeof(c));
		const float cameraNear = camera->m_near;
		const float cameraFar = camera->m_far;
		c[kDepthTint][0] = cameraFar / (cameraFar - cameraNear);
		c[kDepthTint][1] = -cameraNear * cameraFar / (cameraFar - cameraNear);
		SlSimdMath::SlVector4 direction;
		SlSimdMath::Normalise3(SlSimdMath::SlVec(sun->m_matrix.row[2])).Store(direction);
		float length = 0.0f;
		for (unsigned int i = 0; i < 3; ++i)
		{
			c[kSunDirection][i] = -(direction[0] * context.m_view.row[0][i] + direction[1] * context.m_view.row[1][i] +
									direction[2] * context.m_view.row[2][i]);
			length += c[kSunDirection][i] * c[kSunDirection][i];
		}
		length = sqrtf(length);
		for (unsigned int i = 0; i < 3; ++i)
		{
			c[kSunDirection][i] /= length;
			// (without the occlusion the original has the fog alone)
			c[kTint][i] = occlusion->m_enabled != 0 ? occlusion->m_settings.m_tintColour[i] : 1.0f;
			c[kPitches][i] = pitches[i];
			c[kPitches][3] = wide ? 1.0f : 0.0f;
			c[kSunColour][i] = const_cast<SlSceneLight*>(sun)->m_light.Get()->m_colour[i];
			c[kFogColour][i] = context.m_fogColour[i];
		}
		SetFog(c, context, ground);
		float toCell[3][4];
		SlSimdMath::SlMatrix4 world;
		SlSimdMath::Inverse(SlSimdMath::SlMat(context.m_view)).Store(world);
		SetVolumes(c, world, toCell);
		SetShadow(c, shadows, shadow, output, world, toCell, splitScale, splitMove, reach);
		static const char* const s_limits = getenv("SART_HALFLIMITS");
		if (s_limits != 0)
		{
			sscanf(s_limits, "%f,%f", &c[kHalfMove][2], &c[kHalfMove][3]);
		}
		if (way == kByItself)
		{
			c[kHalfMove][2] = -1.0f;
		}
		if (way == kNoShadow || way == kNoShadowNorVolumes)
		{
			c[kSpheres][3] = c[kSpheres + 1][3] = c[kSpheres + 2][3] = 0.0f; // (no point is within a split)
		}

		// 5. the corners, moved by half a pixel (Direct3D 9's pixel centres), the ray with them; at half size (the
		// lower right one of each four pixels) the ray lies the other way from the pixel
		const float tanX = tanf(camera->GetFovY() * 0.5f);
		const float tanY = tanf(camera->m_fovY * 0.5f);
		const auto corners = [&](float (*quad)[kCornerFloats], bool half)
		{
			const float size = half ? 2.0f : 1.0f;
			const float halfX = size / static_cast<float>(output->m_width);
			const float halfY = size / static_cast<float>(output->m_height);
			for (unsigned int i = 0; i < 4; ++i)
			{
				const float u = (i & 1) != 0 ? 1.0f : 0.0f;
				const float v = (i & 2) != 0 ? 1.0f : 0.0f;
				const float x = u * 2.0f - 1.0f - halfX;
				const float y = 1.0f - v * 2.0f + halfY;
				const float rayX = (half ? u * 2.0f - 1.0f : x) * tanX;
				const float rayY = (half ? 1.0f - v * 2.0f : y) * tanY;
				float corner[kCornerFloats] = {
					x, y, 1.0f, 1.0f, half ? u + c[kHalfMove][0] : u, half ? v + c[kHalfMove][1] : v, rayX, rayY};
				for (unsigned int j = 0; j < 3; ++j)
				{
					corner[8 + j] = toShade[j][0] * rayX + toShade[j][1] * rayY - toShade[j][2];
					corner[11 + j] = toCell[j][0] * rayX + toCell[j][1] * rayY - toCell[j][2];
				}
				corner[14] = world.row[0][1] * rayX + world.row[1][1] * rayY - world.row[2][1];
				memcpy(quad[i], corner, sizeof(corner));
			}
		};
		if (halved)
		{
			// the shadow at half size, in a pass of its own, and the state back
			IDirect3DSurface9* surface = 0;
			s_half->GetSurfaceLevel(0, &surface);
			for (unsigned int i = 1; i < 4; ++i)
			{
				device->SetRenderTarget(i, 0);
			}
			device->SetDepthStencilSurface(0);
			device->SetRenderTarget(0, surface);
			surface->Release();
			D3DVIEWPORT9 before;
			device->GetViewport(&before);
			const D3DVIEWPORT9 all = {0, 0, s_halfWidth, s_halfHeight, 0.0f, 1.0f};
			device->SetViewport(&all);

			// (the scissor test at the end)
			DWORD states[kStateCount + 1];
			for (unsigned int i = 0; i < kStateCount; ++i)
			{
				device->GetRenderState(kStates[i], &states[i]);
				device->SetRenderState(kStates[i],
					kStates[i] == D3DRS_CULLMODE           ? D3DCULL_NONE
					: kStates[i] == D3DRS_FILLMODE         ? D3DFILL_SOLID
					: kStates[i] == D3DRS_COLORWRITEENABLE ? 0xF
					: kStates[i] == D3DRS_SRCBLEND || kStates[i] == D3DRS_DESTBLEND || kStates[i] == D3DRS_BLENDOP ? 1
																												   : 0);
			}
			device->GetRenderState(D3DRS_SCISSORTESTENABLE, &states[kStateCount]);
			device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

			device->Clear(0, 0, D3DCLEAR_TARGET, 0, 1.0f, 0);
			SetTexture(device, kDepthStage, s_mask->m_depth.Get(), false);
			SetTexture(device, kShadowStage, shadow, false, true);
			device->SetVertexShader(s_vertex);
			device->SetPixelShader(s_halfProgram);
			device->SetPixelShaderConstantF(0, c[0], kConstantCount);
			device->SetFVF(kCornerFormat);
			float quad[4][kCornerFloats];
			corners(quad, true);
			device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));

			for (unsigned int i = 0; i < kStateCount; ++i)
			{
				device->SetRenderState(kStates[i], states[i]);
			}
			device->SetRenderState(D3DRS_SCISSORTESTENABLE, states[kStateCount]);
			device->SetViewport(&before);
			device->SetVertexShader(context.m_pVertexShader);
			context.m_pixelConstantsSet = 0;
		}

		// 6. the target, and the lights that the engine draws itself
		SlRenderTarget target = s_shading->m_renderTarget;
		target.m_colour[0].m_texture = occlusion->m_output;
		SlRenderer::SetRenderTarget(context, target, 0, 0);
		SlRenderer::PushViewport(context, s_shading->m_viewport);
		SlRenderStateManager::PushState(context, s_shading->m_renderState, 1);
		// (the depth read from the start, so the driver keeps it for reading only through all of this: a change splits
		// the pass)
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetTexture(kDepthStage, s_mask->m_depth->m_platform.m_pTexture);
		device->SetPixelShader(s_pixel[kind]);
		device->Clear(
			0, 0, D3DCLEAR_TARGET | D3DCLEAR_STENCIL, s_env != 0 && s_env[0] == '3' ? 0xFFFF00FF : 0, 1.0f, 0);
		SlSimdMath::SlVector4 ambient;
		DrawOtherLights(context, scene, sun, ambient);

		// 7. the quad's states, textures and program
		for (unsigned int i = 0; i < 3; ++i)
		{
			c[kAmbient][i] = ambient[i];
		}
		for (unsigned int i = 0; i < kStateCount; ++i)
		{
			if (context.m_renderStates[kStates[i]] != kValues[i])
			{
				device->SetRenderState(kStates[i], kValues[i]);
			}
		}
		SetTexture(device, kDepthStage, s_mask->m_depth.Get(), false);
		SetTexture(device, kShadowStage, shadow, false, true);
		SetTexture(device, kGlowStage, occlusion->m_extra.Get(), false);
		// (4 and 5: the colours and the normals among the textures of the material that the volumes are drawn with)
		SetTexture(device, kColourStage, s_volumes->m_material->GetTexture(context, 4).Get(), false);
		SetTexture(device, kNormalStage, s_volumes->m_material->GetTexture(context, 5).Get(), false);
		SetTexture(device, kOcclusionStage, occlusion->m_result.Get(), true);
		if (volumes)
		{
			SetTexture(device, kVolume0Stage, s_volumes->m_giTexture0.Get(), true);
			SetTexture(device, kVolume1Stage, s_volumes->m_giTexture1.Get(), true);
			// (the last of the engine's own stages: through the engine, so it knows)
			SlSamplerState linear;
			linear.SetAddressU(SlTextureAddress_Clamp);
			linear.SetAddressV(SlTextureAddress_Clamp);
			linear.SetAddressW(SlTextureAddress_Clamp);
			linear.SetMinFilter(SlTextureFilter_Linear);
			linear.SetMagFilter(SlTextureFilter_Linear);
			linear.SetMipFilter(SlTextureFilter_Linear);
			SlRenderer_SetSamplerTexture(context, kVolume2Stage, &linear, &s_volumes->m_giTexture2);
		}
		device->SetVertexShader(s_vertex);
		static unsigned int s_test = 0;
		s_test = s_ways != 0 || Measuring() ? (way == kBothSplits || way == kFourTogether ? way - '0'
												  : way == kByItself                      ? 6
																						  : 0)
											: (s_test + 1) % 7;
		device->SetPixelShader(s_tests[s_test] != 0 ? s_tests[s_test] : s_pixel[kind]);
		if (s_tests[s_test] != 0 && s_test == 5)
		{
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		}
		device->SetPixelShaderConstantF(0, c[0], kConstantCount);
		device->SetFVF(kCornerFormat);
		float quad[4][kCornerFloats];
		corners(quad, false);

		// 8. drawing it, with the half size shadow for as long as that takes in the engine's own stage
		const D3DSAMPLERSTATETYPE kSampler[] = {D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER,
			D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_ADDRESSW, D3DSAMP_SRGBTEXTURE, D3DSAMP_MIPMAPLODBIAS};
		IDirect3DBaseTexture9* textureBefore = 0;
		DWORD samplerBefore[kSamplerStates];
		if (halved)
		{
			device->GetTexture(kHalfStage, &textureBefore);
			for (unsigned int i = 0; i < kSamplerStates; ++i)
			{
				device->GetSamplerState(kHalfStage, kSampler[i], &samplerBefore[i]);
				device->SetSamplerState(kHalfStage, kSampler[i],
					i < 2    ? D3DTEXF_LINEAR
					: i == 2 ? D3DTEXF_NONE
					: i < 6  ? D3DTADDRESS_CLAMP
							 : 0);
			}
			device->SetTexture(kHalfStage, s_half);
		}
		if (way != kNothing)
		{
			device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
		}
		if (halved)
		{
			device->SetTexture(kHalfStage, textureBefore);
			if (textureBefore != 0)
			{
				textureBefore->Release();
			}
			for (unsigned int i = 0; i < kSamplerStates; ++i)
			{
				device->SetSamplerState(kHalfStage, kSampler[i], samplerBefore[i]);
			}
		}

		// 9. everything back as the engine thinks that it is
		PutBack(context, device);
		SlRenderStateManager::PopState(context, 1);
		SlRenderer::PopViewport(context);
		SlDisplay::EndScene(context, 0);
		static int s_times = 0;
		if (++s_times == 1 || s_times == 1000)
		{
			OutputDebugStringA("one lighting pass: drawn\n");
		}
		return true;
	}
} // namespace

// ---- saving the lit scene, for testing (SART_ONEPASS=2 and 5): two numbers, its width and height, then the pixels:
// blue, green, red, alpha

namespace
{
	void Save(SlRenderContext& context, int number, const char* name)
	{
		IDirect3DDevice9* const device = context.m_pDevice;
		IDirect3DTexture9* const texture =
			static_cast<IDirect3DTexture9*>(s_fog->m_ssaoTask->m_output->m_platform.m_pTexture);
		IDirect3DSurface9 *from = 0, *middle = 0, *to = 0;
		D3DSURFACE_DESC size;
		if (texture->GetSurfaceLevel(0, &from) != D3D_OK || from->GetDesc(&size) != D3D_OK ||
			device->CreateRenderTarget(
				size.Width, size.Height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &middle, 0) != D3D_OK ||
			device->CreateOffscreenPlainSurface(size.Width, size.Height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &to, 0) !=
				D3D_OK)
		{
			return;
		}
		device->StretchRect(from, 0, middle, 0, D3DTEXF_POINT);
		device->GetRenderTargetData(middle, to);
		D3DLOCKED_RECT lock;
		char path[80];
		snprintf(path, sizeof(path), "save/lit%d_%s.raw", number, name);
		FILE* const file = fopen(path, "wb");
		if (file != 0 && to->LockRect(&lock, 0, D3DLOCK_READONLY) == D3D_OK)
		{
			const unsigned int head[2] = {size.Width, size.Height};
			fwrite(head, 8, 1, file);
			for (unsigned int y = 0; y < size.Height; ++y)
			{
				fwrite(static_cast<const char*>(lock.pBits) + y * lock.Pitch, size.Width * 4, 1, file);
			}
			to->UnlockRect();
		}
		if (file != 0)
		{
			fclose(file);
		}
		to->Release();
		middle->Release();
		from->Release();
	}
} // namespace

void SlSceneOnePass_Begin(SlScenePSSMMaskTask* mask, SlSceneDeferredShadingTask* shading,
	SlSceneDeferredGIShadingTask* volumes, SlSceneSSAOFogTask* fog)
{
	s_mask = mask;
	s_shading = shading;
	s_volumes = volumes;
	s_fog = fog;
	s_done = false;
}

// ---- the copy of the scene. Only water, glass and heat read it. In a frame without them the two pictures change
// places instead, and the water's part of the frame is drawn on in the same pass. The frame before says which it will
// be; when something reads the copy after all it is made right there (third_party/dxvk, d3d9_device.cpp, PrepareDraw)

static SlSceneTask* s_copyTask;
static SlSceneTask* s_waterTask;
static SlTexture* s_copyFrom;
static SlTexture* s_copyTo;
static bool s_copyRead = true; // whether something read the copy, in the last frames

void SlSceneOnePass_BeginCopy(SlSceneCopyRenderTargetTask* copy, SlSceneTask* water, SlTexture* from, SlTexture* to)
{
	s_copyTask = copy;
	s_waterTask = water;
	s_copyFrom = from;
	s_copyTo = to;
}

PART void ChangePlaces(SlRenderContext& context, SlTexture_Platform& from, SlTexture_Platform& to)
{
	IDirect3DBaseTexture9* const texture = from.m_pTexture;
	IDirect3DSurface9* const surface = from.m_pSurface;
	from.m_pTexture = to.m_pTexture;
	from.m_pSurface = to.m_pSurface;
	to.m_pTexture = texture;
	to.m_pSurface = surface;
	for (int stage = 0; stage < 8; ++stage)
	{
		if (context.m_stageTextures[stage] == s_copyFrom || context.m_stageTextures[stage] == s_copyTo)
		{
			context.m_stageTextures[stage] = 0;
			context.m_pDevice->SetTexture(stage, 0);
		}
	}
}

static bool HandleCopy(SlRenderContext& context, SlSceneManager* scene, SlSceneTask* task)
{
	static const char* const s_env = getenv("SART_COPYSCENE");
	static const bool s_always = s_env != 0 && s_env[0] == '1';
	if (s_always || s_copyFrom == 0 || s_copyTo == 0 || (task != s_copyTask && task != s_waterTask))
	{
		return false;
	}
	if (task == s_copyTask)
	{
		SlTexture_Platform& from = s_copyFrom->m_platform;
		SlTexture_Platform& to = s_copyTo->m_platform;
		const bool alike = s_copyFrom->m_width == s_copyTo->m_width && s_copyFrom->m_height == s_copyTo->m_height &&
						   s_copyFrom->m_format == s_copyTo->m_format && from.m_pTexture != 0 && to.m_pTexture != 0;
		if (!alike || s_copyRead)
		{
			task->Process(context, scene);
			// (after it: it reads the picture itself)
			context.m_pDevice->SetSamplerState(6, D3DSAMP_MIPMAPLODBIAS, kWatchScene);
			return true;
		}
		context.m_pDevice->SetSamplerState(6, D3DSAMP_MIPMAPLODBIAS, kCopySceneWhenRead);
		ChangePlaces(context, from, to);
		return true;
	}

	task->Process(context, scene);
	const bool isRead = context.m_pDevice->SetSamplerState(6, D3DSAMP_MIPMAPLODBIAS, kWasSceneRead) == S_FALSE;
	static int s_told = 0;
	if (isRead && !s_copyRead && s_told < 40)
	{
		++s_told;
		OutputDebugStringA("the copy of the scene: read again\n");
	}
	// (not back at once: a pool or a fire at the edge of the picture comes and goes)
	static int s_quiet = 0;
	s_quiet = isRead ? 0 : s_quiet + 1;
	s_copyRead = isRead || (s_copyRead && s_quiet < 30);
	return true;
}

bool SlSceneOnePass_Handle(SlRenderContext& context, SlSceneManager* scene, SlSceneTask* task)
{
	if (HandleCopy(context, scene, task))
	{
		return true;
	}
	if (s_mask == 0 || s_shading == 0 || s_volumes == 0 || s_fog == 0)
	{
		return false;
	}
	static const char* const s_env = getenv("SART_ONEPASS");
	static const bool s_both = s_env != 0 && s_env[0] == '2';
	static int s_number = 0;
	if (task == s_mask)
	{
		// the first of these ways is the standard to compare the others with
		static int s_shown = 0;
		if (s_env != 0 && s_env[0] == '5' && ++s_shown % 300 == 0)
		{
			const char kWays[] = {kByItself, kBothSplits, kFourTogether, kUsual, 0};
			for (int i = 0; kWays[i] != 0; ++i)
			{
				const char name[2] = {kWays[i], 0};
				if (Draw(context, scene, kWays[i]))
				{
					Save(context, s_shown / 300, name);
				}
			}
		}
		s_done = Draw(context, scene);
		if (s_both)
		{
			static int s_frame = 0;
			s_number = s_done && ++s_frame % 60 == 0 ? s_frame / 60 : 0;
			if (s_number != 0)
			{
				Save(context, s_number, "one");
				s_done = false; // (so that the tasks draw it apart as well)
			}
		}
	}
	else if (s_both && s_number != 0 && task == s_fog)
	{
		task->Process(context, scene);
		Save(context, s_number, "apart");
		s_number = 0;
		return true;
	}
	return s_done && (task == s_mask || task == s_shading || task == s_volumes || task == s_fog);
}
