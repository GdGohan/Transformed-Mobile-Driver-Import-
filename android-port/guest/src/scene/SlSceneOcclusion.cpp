// Not in the original: a quicker program for the occlusion, the shade in corners.
//
// It is the original's (material "ssao", technique 3) worked out for the projection that it is always given: eight
// points at a time in two groups of four, instead of a whole matrix for each. The same sums, about a third of the work.
// The game's SlSceneSSAOTask.cpp calls it; SART_OCCLUSION=0 leaves the original's program in place.
#include "SlSceneOcclusion.h"
#include "SlSceneShortcuts.h"
#include "SlRender/PcDx9/SlRenderContext.h"
#include <d3d9.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdlib.h>

// The program. scripts/shader_variants.py and make_shaders.py compile it beforehand, and on the phone it is found by a
// sum of its text: not a byte may change on its own.
// clang-format off
//   rawDepth, depthMap   the depth as it was drawn, and as the distance along the view (as Hidden compares it)
//   turns                directions to turn the points by
//   points               the eight points: 0 to 3 near, 4 to 7 far; their x is all that differs
//   nearScale, farScale  y: how far in front something may be and still hide
static const char kOcclusion[] = R"hlsl(sampler2D rawDepth : register(s0);
sampler2D turns : register(s1);
sampler2D depthMap : register(s2);
float4 projection[4] : register(c1);
float4 inverse[4] : register(c5);
float4 turnScale : register(c10);
float4 points[8] : register(c11);
float4 nearScale : register(c20);
float4 farScale : register(c21);
)hlsl"
	// The four points at one distance: up or down by it, and to the four sides. How much is hidden, from 0 to 4.
	R"hlsl(half Hidden(float3 position, half3 turn, half reach, half up, float scale)
{
	const half4 sideX = half4(1, -1, -1, 1);
	const half4 sideZ = half4(-1, -1, 1, 1);
	half4 along = 2 * reach * (turn.x * sideX + turn.y * up + turn.z * sideZ);
	float4 x = position.x + (reach * sideX - along * turn.x);
	float4 y = position.y + (reach * up - along * turn.y);
	float4 z = position.z + (reach * sideZ - along * turn.z);
	float4 over = 0.5 / (z * projection[2].w);
	float4 u = x * projection[0].x * over + 0.5;
	float4 v = 0.5 - y * projection[1].y * over;
	float4 there = float4(tex2Dlod(depthMap, float4(u.x, v.x, 0, 0)).x, tex2Dlod(depthMap, float4(u.y, v.y, 0, 0)).x,
		tex2Dlod(depthMap, float4(u.z, v.z, 0, 0)).x, tex2Dlod(depthMap, float4(u.w, v.w, 0, 0)).x);
	float4 before = (there - z) / scale;
	before = before <= 0 ? before * 1.2 : before;
	return dot((half4)(before <= 1 ? max(before, -64) : 0), 1);
}
)hlsl"
	R"hlsl(float4 main(float2 at : TEXCOORD0) : COLOR0
{
	float2 screen = float2(at.x * 2 - 1, 1 - at.y * 2);
	float raw = tex2Dlod(rawDepth, float4(at, 0, 0)).x;
	float3 position = float3(screen * float2(inverse[0].x, inverse[1].y), inverse[3].z) / (raw * inverse[2].w + inverse[3].w);
	half3 turn = normalize((half3)(tex2Dlod(turns, float4(at * turnScale.xy, 0, 0)).xyz * 2 - 1));
	half hidden = Hidden(position, turn, points[4].x, 1, farScale.y) + Hidden(position, turn, points[0].x, -1, nearScale.y);
	return float4((1 - saturate(hidden * 0.25)).xxx, 1);
}
)hlsl";
// clang-format on

static bool s_off;

void SlSceneOcclusion_Off(bool off)
{
	s_off = off;
}

// False: the original's program stays.
bool SlSceneOcclusion_Set(SlRenderContext& context, const float (*projection)[4], const float (*inverse)[4])
{
	static IDirect3DPixelShader9* s_program = 0;
	static bool s_broken = getenv("SART_OCCLUSION") != 0 && getenv("SART_OCCLUSION")[0] == '0';
	if (s_broken || s_off || !SlSceneShortcut::IsTaken(SlSceneShortcut::kQuickOcclusion))
	{
		return false;
	}
	// only for the usual projection: nothing in the places that the program doesn't look at
	float other = 0.0f;
	for (int i = 0; i < 4; ++i)
	{
		for (int j = 0; j < 4; ++j)
		{
			const bool isUsed = (i == j && i < 2) || (i >= 2 && j >= 2);
			other += isUsed ? 0.0f : fabsf(projection[i][j]) + fabsf(inverse[i][j]);
		}
	}
	other += fabsf(projection[3][3]) + fabsf(inverse[2][2]);
	if (other > 1e-5f)
	{
		return false;
	}
	if (s_program == 0)
	{
		ID3DBlob* code = 0;
		s_broken = D3DCompile(kOcclusion, sizeof(kOcclusion) - 1, 0, 0, 0, "main", "ps_3_0", 0, 0, &code, 0) != S_OK ||
				   context.m_pDevice->CreatePixelShader(
					   static_cast<const DWORD*>(code->GetBufferPointer()), &s_program) != D3D_OK;
		if (code != 0)
		{
			code->Release();
		}
		if (s_broken)
		{
			return false;
		}
	}
	context.m_pDevice->SetPixelShader(s_program);
	return true;
}

void SlSceneOcclusion_Done(SlRenderContext& context)
{
	context.m_pDevice->SetPixelShader(context.m_pPixelShader);
}
