// Not in the original: its occlusion program (material "ssao", technique 3) worked out for the projection it is always given, eight
// points at a time in two groups of four instead of a whole matrix for each. The same sums, about a third of the work.
#include "SlSceneOcclusion.h"
#include "SlRender/PcDx9/SlRenderContext.h"
#include <d3d9.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdlib.h>

static const char kOcclusion[] =
	"sampler2D rawDepth : register(s0);\n"
	"sampler2D turns : register(s1);\n"
	"sampler2D depthMap : register(s2);\n"
	"float4 projection[4] : register(c1);\n"
	"float4 inverse[4] : register(c5);\n"
	"float4 turnScale : register(c10);\n"
	"float4 points[8] : register(c11);\n"
	"float4 nearScale : register(c20);\n"
	"float4 farScale : register(c21);\n"
	// the four at one distance: up or down by it, and to the four sides
	"half Hidden(float3 position, half3 turn, half reach, half up, float scale)\n"
	"{\n"
	"	const half4 sideX = half4(1, -1, -1, 1);\n"
	"	const half4 sideZ = half4(-1, -1, 1, 1);\n"
	"	half4 along = 2 * reach * (turn.x * sideX + turn.y * up + turn.z * sideZ);\n"
	"	float4 x = position.x + (reach * sideX - along * turn.x);\n"
	"	float4 y = position.y + (reach * up - along * turn.y);\n"
	"	float4 z = position.z + (reach * sideZ - along * turn.z);\n"
	"	float4 over = 0.5 / (z * projection[2].w);\n"
	"	float4 u = x * projection[0].x * over + 0.5;\n"
	"	float4 v = 0.5 - y * projection[1].y * over;\n"
	"	float4 there = float4(tex2Dlod(depthMap, float4(u.x, v.x, 0, 0)).x, tex2Dlod(depthMap, float4(u.y, v.y, 0, 0)).x,\n"
	"		tex2Dlod(depthMap, float4(u.z, v.z, 0, 0)).x, tex2Dlod(depthMap, float4(u.w, v.w, 0, 0)).x);\n"
	"	float4 before = (there - z) / scale;\n"
	"	before = before <= 0 ? before * 1.2 : before;\n"
	"	return dot((half4)(before <= 1 ? max(before, -64) : 0), 1);\n"
	"}\n"
	"float4 main(float2 at : TEXCOORD0) : COLOR0\n"
	"{\n"
	"	float2 screen = float2(at.x * 2 - 1, 1 - at.y * 2);\n"
	"	float raw = tex2Dlod(rawDepth, float4(at, 0, 0)).x;\n"
	"	float3 position = float3(screen * float2(inverse[0].x, inverse[1].y), inverse[3].z) / (raw * inverse[2].w + inverse[3].w);\n"
	"	half3 turn = normalize((half3)(tex2Dlod(turns, float4(at * turnScale.xy, 0, 0)).xyz * 2 - 1));\n"
	"	half hidden = Hidden(position, turn, points[4].x, 1, farScale.y) + Hidden(position, turn, points[0].x, -1, nearScale.y);\n"
	"	return float4((1 - saturate(hidden * 0.25)).xxx, 1);\n"
	"}\n";

static bool s_off;

void SlSceneOcclusion_Off(bool off)
{
	s_off = off;
}

bool SlSceneOcclusion_Set(SlRenderContext& context, const float (*projection)[4], const float (*inverse)[4])
{
	static IDirect3DPixelShader9* s_program = 0;
	static bool s_broken = getenv("SART_OCCLUSION") != 0 && getenv("SART_OCCLUSION")[0] == '0';
	if (s_broken || s_off)
	{
		return false;
	}
	// only what the usual projection has
	float other = 0.0f;
	for (int i = 0; i < 4; ++i)
	{
		for (int j = 0; j < 4; ++j)
		{
			const bool usual = (i == j && i < 2) || (i >= 2 && j >= 2);
			other += usual ? 0.0f : fabsf(projection[i][j]) + fabsf(inverse[i][j]);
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
		s_broken = D3DCompile(kOcclusion, sizeof(kOcclusion) - 1, 0, 0, 0, "main", "ps_3_0", 0, 0, &code, 0) != S_OK
			|| context.m_pDevice->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_program) != D3D_OK;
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
