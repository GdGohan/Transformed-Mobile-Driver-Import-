// The phone's graphics chip pays for every pass over the screen by fetching and storing all of it. The original lights the scene in
// four of them (the shadow mask by splits, the sun, the ambient light volumes, the occlusion and fog into another target), each
// reading the same few textures again. This draws the same sums in one quad: the point and spot lights first, then the rest over
// them, what is there already scaled by the (coloured) occlusion and fog through the blending.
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
#include <d3d9.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
	const char kVertex[] =
		"struct Vertex { float4 pos : POSITION; float4 at : TEXCOORD0; float3 shade : TEXCOORD1; float4 cell : TEXCOORD2; };\n"
		"Vertex main(Vertex i) { return i; }\n";

	// `at`: the texture coordinate and the view ray at depth 1; `shade`: that ray turned into the first split's shadow texture,
	// `cell`: into the light volumes, and its height in the world
	const char kPixel[] =
		"#ifndef TEST\n"
		"#define TEST 0\n"
		"#endif\n"
		"#ifndef HALF\n"
		"#define HALF 0\n"
		"#endif\n"
		"sampler2D depthMap : register(s8);\n"
		"sampler2D shadowMap : register(s9);\n"
		"sampler2D glowMap : register(s10);\n"       // glow, and how much fog counts
		"sampler2D colourMap : register(s11);\n"     // colour, and shine
		"sampler2D normalMap : register(s12);\n"     // normal, and gloss
		"sampler2D occlusionMap : register(s13);\n"
		"sampler3D volume0 : register(s14);\n"
		"sampler3D volume1 : register(s15);\n"
		"sampler3D volume2 : register(s7);\n"
		"float4 depthTint : register(c0);\n"         // far / (far - near), -near * far / (far - near)
		"float4 sunDirection : register(c1);\n"
		"float4 sunColour : register(c2);\n"
		"float4 ambient : register(c3);\n"
		"float4 fogRange : register(c4);\n"          // start, 1 / length, most
		"float4 fogColour : register(c5);\n"
		"float4 cellMove : register(c6);\n"          // the volumes' coordinates, and the height, of the eye
		"float4 toWorld[3] : register(c9);\n"
		"float4 diffuseBlend : register(c12);\n"
		"float4 shineBlend : register(c13);\n"
		"float4 spheres[3] : register(c14);\n"       // the splits' centres and radii
		"float4 fades : register(c17);\n"            // 1 / the splits' faded bands; how far their middles move for the unfaded part, over the radius
		"float4 splitScale[3] : register(c18);\n"    // the first split's shadow texture to each split's
		"float4 splitMove[3] : register(c21);\n"
		"float4 bias : register(c27);\n"
		"float4 shadowSize : register(c28);\n"
		"float4 weights : register(c29);\n"          // 1 / the splits' filter reach squared
		"float4 tint : register(c30);\n"             // the occlusion's
		"float4 fogHeight : register(c31);\n"       // the ground fog's: bottom, 1 / height, most
		"sampler2D halfMap : register(s6);\n"        // the shadow at half size, and 1 / the depth it was worked out at
		"float4 halfMove : register(c33);\n"        // half a pixel, how far off that depth may be, how far apart the half size ones may lie
		"float4 pitches : register(c32);\n"         // for a wide filter, how far their groups of four are apart
		"half Shadow(float3 uvz, half weight, bool wide)\n"
		"{\n"
		"	float2 where = uvz.xy * shadowSize.xy;\n"
		"	half lit = 0;\n"
		"	[branch] if (wide)\n"
		"	{\n"
		"		float2 corner = floor(where) - 1.5;\n"
		"		half3 across = (half3)(corner.x - where.x + float3(0, 2, 4));\n"
		"		half3 down = (half3)(corner.y - where.y + float3(0, 2, 4));\n"
		"		half3 left = saturate(1 - across * across * weight);\n"
		"		half3 top = saturate(1 - down * down * weight);\n"
		"		across += 1;\n"
		"		down += 1;\n"
		"		half3 right = saturate(1 - across * across * weight);\n"
		"		half3 bottom = saturate(1 - down * down * weight);\n"
		// (the middle and the corners first: all lit or all dark, and the four between them are not looked at)
		"		half4 now = (half4)(tex2Dlod(shadowMap, float4((corner + 2) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"		half seen = dot(now, 1);\n"
		"		lit = dot(now, half4(right.y * top.y, left.y * bottom.y, right.y * bottom.y, left.y * top.y));\n"
		"		[unroll] for (int row = 0; row < 3; row += 2)\n"
		"			[unroll] for (int column = 0; column < 3; column += 2)\n"
		"			{\n"
		"				now = (half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * 2) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"				seen += dot(now, 1);\n"
		"				lit += dot(now, half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"			}\n"
		"		[branch] if (abs(seen - 10) < 9.5)\n"
		"		{\n"
		"			[unroll] for (int i = 0; i < 4; ++i)\n"
		"			{\n"
		"				int column = i == 0 ? 0 : i == 1 ? 2 : 1;\n"
		"				int row = i == 2 ? 0 : i == 3 ? 2 : 1;\n"
		"				now = (half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * 2) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"				lit += dot(now, half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"			}\n"
		"			lit /= (dot(left, 1) + dot(right, 1)) * (dot(top, 1) + dot(bottom, 1));\n"
		"		}\n"
		"		else\n"
		"			lit = seen * 0.05;\n"
		"	}\n"
		"	else\n"  // (a reach under two texels: the four nearest each way are all that count)
		"	{\n"
		"		float2 corner = floor(where - 0.5) - 0.5;\n"
		"		half2 across = (half2)(corner.x - where.x + float2(0, 2));\n"
		"		half2 down = (half2)(corner.y - where.y + float2(0, 2));\n"
		"		half2 left = saturate(1 - across * across * weight);\n"
		"		half2 top = saturate(1 - down * down * weight);\n"
		"		across += 1;\n"
		"		down += 1;\n"
		"		half2 right = saturate(1 - across * across * weight);\n"
		"		half2 bottom = saturate(1 - down * down * weight);\n"
		"		[unroll] for (int row = 0; row < 2; ++row)\n"
		"			[unroll] for (int column = 0; column < 2; ++column)\n"
		"				lit += dot((half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * 2) * shadowSize.zw, 0, 0)) >= uvz.z),\n"
		"					half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"		lit /= (left.x + left.y + right.x + right.y) * (top.x + top.y + bottom.x + bottom.y);\n"
		"	}\n"
		"	return lit;\n"
		"}\n"
		// a wider filter: nine groups of four texels, whole texels apart, the middle one the nearest
		"#if BROAD\n"
		"half Wide(float3 uvz, half weight, float pitch)\n"
		"{\n"
		"#if BROAD != 3 && (TEST == 8 || TEST == 9)\n"
		"	return saturate(uvz.z + weight + pitch);\n"
		"#endif\n"
		"	float2 where = uvz.xy * shadowSize.xy;\n"
		"	float2 corner = (floor(where / pitch) - 1) * pitch - 0.5;\n"
		"	// (the corners and the middle first: all lit or all dark, and there is nothing to weigh)\n"
		"	float4 ends = float4(corner, corner + 3 * pitch) * shadowSize.zwzw;\n"
		"	half4 now0 = (half4)(tex2Dlod(shadowMap, float4(ends.xy, 0, 0)) >= uvz.z);\n"
		"	half4 now1 = (half4)(tex2Dlod(shadowMap, float4(ends.zy, 0, 0)) >= uvz.z);\n"
		"	half4 now2 = (half4)(tex2Dlod(shadowMap, float4(ends.xw, 0, 0)) >= uvz.z);\n"
		"	half4 now3 = (half4)(tex2Dlod(shadowMap, float4(ends.zw, 0, 0)) >= uvz.z);\n"
		"	half4 now = (half4)(tex2Dlod(shadowMap, float4((floor(where) - 0.5) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"	half seen = dot(now0 + now1 + now2 + now3 + now, 0.05);\n"
		"#if BROAD != 3 && TEST == 8\n"
		"	return seen;\n"
		"#endif\n"
		"	[branch] if (abs(seen - 0.5) < 0.48)\n"
		"	{\n"
		"		half4 across = (half4)(corner.x - where.x + float4(0, 1, 2, 3) * pitch);\n"
		"		half4 down = (half4)(corner.y - where.y + float4(0, 1, 2, 3) * pitch);\n"
		"		half4 left = saturate(1 - across * across * weight);\n"
		"		half4 top = saturate(1 - down * down * weight);\n"
		"		across += 1;\n"
		"		down += 1;\n"
		"		half4 right = saturate(1 - across * across * weight);\n"
		"		half4 bottom = saturate(1 - down * down * weight);\n"
		"		half lit = dot(now0, half4(right.x * top.x, left.x * bottom.x, right.x * bottom.x, left.x * top.x))\n"
		"			+ dot(now1, half4(right.w * top.x, left.w * bottom.x, right.w * bottom.x, left.w * top.x))\n"
		"			+ dot(now2, half4(right.x * top.w, left.x * bottom.w, right.x * bottom.w, left.x * top.w))\n"
		"			+ dot(now3, half4(right.w * top.w, left.w * bottom.w, right.w * bottom.w, left.w * top.w));\n"
		"		[unroll] for (int i = 0; i < 12; ++i)\n"
		"		{\n"
		"			int row = i < 2 ? 0 : i < 6 ? 1 : i < 10 ? 2 : 3;\n"
		"			int column = i < 2 ? i + 1 : i < 10 ? (i + 2) % 4 : i - 9;\n"
		"			now = (half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * pitch) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"			lit += dot(now, half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"		}\n"
		"		seen = lit / ((dot(left, 1) + dot(right, 1)) * (dot(top, 1) + dot(bottom, 1)));\n"
		"	}\n"
		"	return seen;\n"
		"}\n"
		"half Broad(float3 uvz, half weight, float pitch)\n"
		"{\n"
		"#if BROAD != 3 && (TEST == 8 || TEST == 9)\n"
		"	return saturate(uvz.z + weight + pitch);\n"
		"#endif\n"
		"	float2 where = uvz.xy * shadowSize.xy;\n"
		"	float2 corner = (floor(where / pitch + 0.5) - 1) * pitch - 0.5;\n"
		"	half3 across = (half3)(corner.x - where.x + float3(0, 1, 2) * pitch);\n"
		"	half3 down = (half3)(corner.y - where.y + float3(0, 1, 2) * pitch);\n"
		"	half3 left = saturate(1 - across * across * weight);\n"
		"	half3 top = saturate(1 - down * down * weight);\n"
		"	across += 1;\n"
		"	down += 1;\n"
		"	half3 right = saturate(1 - across * across * weight);\n"
		"	half3 bottom = saturate(1 - down * down * weight);\n"
		"	half4 now = (half4)(tex2Dlod(shadowMap, float4((corner + pitch) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"	half seen = dot(now, 1);\n"
		"	half lit = dot(now, half4(right.y * top.y, left.y * bottom.y, right.y * bottom.y, left.y * top.y));\n"
		"	[unroll] for (int row = 0; row < 3; row += 2)\n"
		"		[unroll] for (int column = 0; column < 3; column += 2)\n"
		"		{\n"
		"			now = (half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * pitch) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"			seen += dot(now, 1);\n"
		"			lit += dot(now, half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"		}\n"
		"#if BROAD != 3 && TEST == 8\n"
		"	return seen * 0.05;\n"
		"#endif\n"
		"	[branch] if (abs(seen - 10) < 9.5)\n"
		"	{\n"
		"		[unroll] for (int i = 0; i < 4; ++i)\n"
		"		{\n"
		"			int column = i == 0 ? 0 : i == 1 ? 2 : 1;\n"
		"			int row = i == 2 ? 0 : i == 3 ? 2 : 1;\n"
		"			now = (half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * pitch) * shadowSize.zw, 0, 0)) >= uvz.z);\n"
		"			lit += dot(now, half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"		}\n"
		"		return lit / ((dot(left, 1) + dot(right, 1)) * (dot(top, 1) + dot(bottom, 1)));\n"
		"	}\n"
		"	return seen * 0.05;\n"
		"}\n"
		"#endif\n"
		// Sixteen groups of four texels, whole texels apart, of which every pixel looks at four: the four pixels of a square
		// have each other's through their differences (ddx, ddy), so together they see all sixteen
		"#define SHAREDLIMIT (TEST == 7 ? 1e9 : 0.06)\n"
		"#if BROAD == 2\n"
		"half2 Look(float3 uvz, half weight, float pitch, float2 odd)\n"
		"{\n"
		"#if BROAD != 3 && TEST == 8\n"
		"	return half2(saturate(uvz.z + weight + pitch), 1);\n"
		"#endif\n"
		"	float2 where = uvz.xy * shadowSize.xy;\n"
		"	float2 corner = (floor(where / pitch) - 1 + odd) * pitch - 0.5;\n"
		"	half2 across = (half2)(corner.x - where.x + float2(0, 2) * pitch);\n"
		"	half2 down = (half2)(corner.y - where.y + float2(0, 2) * pitch);\n"
		"	half2 left = saturate(1 - across * across * weight);\n"
		"	half2 top = saturate(1 - down * down * weight);\n"
		"	across += 1;\n"
		"	down += 1;\n"
		"	half2 right = saturate(1 - across * across * weight);\n"
		"	half2 bottom = saturate(1 - down * down * weight);\n"
		"	half lit = 0;\n"
		"	[unroll] for (int row = 0; row < 2; ++row)\n"
		"		[unroll] for (int column = 0; column < 2; ++column)\n"
		"			lit += dot((half4)(tex2Dlod(shadowMap, float4((corner + float2(column, row) * 2 * pitch) * shadowSize.zw, 0, 0)) >= uvz.z),\n"
		"				half4(right[column] * top[row], left[column] * bottom[row], right[column] * bottom[row], left[column] * top[row]));\n"
		"	return half2(lit, (left.x + left.y + right.x + right.y) * (top.x + top.y + bottom.x + bottom.y));\n"
		"}\n"
		"#endif\n"
		"#if BROAD == 3\n"
		// the whole filter at one point, faded into the next split's
		"half Own(float3 position, float3 shadeAt, float away)\n"
		"{\n"
		"	half lit = 1;\n"
		"	float3 to0 = position - spheres[0].xyz, to1 = position - spheres[1].xyz, to2 = position - spheres[2].xyz;\n"
		"	float3 far = float3(dot(to0, to0), dot(to1, to1), dot(to2, to2));\n"
		"	float3 radii = float3(spheres[0].w, spheres[1].w, spheres[2].w);\n"
		"	float3 in3 = far < radii * radii;\n"
		"	[branch] if (dot(in3, 1) > 0)\n"
		"	{\n"
		"		float3 pick = in3.x > 0 ? float3(1, 0, 0) : in3.y > 0 ? float3(0, 1, 0) : float3(0, 0, 1);\n"
		"		float radius = dot(pick, radii);\n"
		"		float away2 = dot(pick, far);\n"
		"		float inside = saturate((radius - sqrt(away2)) * dot(pick, fades.xyz));\n"
		"		float moved = radius * fades.w;\n"
		"		inside = away2 - 2 * moved * dot(pick, float3(to0.z, to1.z, to2.z)) + moved * moved < radius * radius ? 1 : inside;\n"
		"		float back = bias.y;\n"
		"		[branch] if (bias.w > 0)\n"
		"			back += away * bias.x;\n"
		"		else\n"
		"			back += pow(away, bias.z) * bias.x;\n"
		"#if HALF || TEST == 6\n"
		"		float3 use = pick;\n"
		"#else\n"
		"		// (for the few that look for themselves: the one of the two splits that counts most)\n"
		"		float3 use = pick.z > 0 || inside >= 0.5 ? pick : float3(0, pick.xy);\n"
		"#endif\n"
		"		float3 in0 = shadeAt * (use.x * splitScale[0].xyz + use.y * splitScale[1].xyz + use.z * splitScale[2].xyz)\n"
		"			+ (use.x * splitMove[0].xyz + use.y * splitMove[1].xyz + use.z * splitMove[2].xyz);\n"
		"		in0.z -= back;\n"
		"		lit = Wide(in0, dot(use, weights.xyz), dot(use, pitches.xyz));\n"
		"#if HALF || TEST == 6\n"
		"		[branch] if (inside < 1)\n"
		"		{\n"
		"			half next = 1;\n"
		"			[branch] if (pick.z == 0)\n"
		"			{\n"
		"				float3 in1 = shadeAt * (pick.x * splitScale[1].xyz + pick.y * splitScale[2].xyz) + (pick.x * splitMove[1].xyz + pick.y * splitMove[2].xyz);\n"
		"				in1.z -= back;\n"
		"				next = Wide(in1, dot(pick.xy, weights.yz), dot(pick.xy, pitches.yz));\n"
		"			}\n"
		"			lit = lerp(next, lit, inside);\n"
		"		}\n"
		"#else\n"
		"		lit = pick.z > 0 ? lerp(1, lit, inside) : lit;\n"
		"#endif\n"
		"	}\n"
		"	return lit;\n"
		"}\n"
		"#endif\n"
		"#if HALF\n"
		// the shadow for one of each four pixels; 0 for the depth where these lie too far apart on the shadow map
		"void main(float4 at : TEXCOORD0, float3 shadeRay : TEXCOORD1, float4 cell : TEXCOORD2, out float4 result : COLOR0)\n"
		"{\n"
		"	float close = (tex2Dlod(depthMap, float4(at.xy, 0, 0)).x - depthTint.x) / depthTint.y;\n"
		"	float away = 1 / close;\n"
		"	float3 position = float3(at.zw * away, -away);\n"
		"	float3 shadeAt = shadeRay * away;\n"
		"	float2 apart = abs(ddx(shadeAt.xy)) + abs(ddy(shadeAt.xy));\n"
		"	float3 to0 = position - spheres[0].xyz, to1 = position - spheres[1].xyz;\n"
		"	float4 split = dot(to0, to0) < spheres[0].w * spheres[0].w ? float4(splitScale[0].xyz, weights.x)\n"
		"		: dot(to1, to1) < spheres[1].w * spheres[1].w ? float4(splitScale[1].xyz, weights.y) : float4(splitScale[2].xyz, weights.z);\n"
		"	apart *= abs(split.xy) * shadowSize.xy;\n"
		"	float most = max(apart.x, apart.y);\n"
		"	result = 0;\n"
		"	[branch] if (most * most * split.w <= halfMove.w)\n"
		"	{\n"
		"		result = float4(Own(position, shadeAt, away), close, 0, 1);\n"
		"	}\n"
		"}\n"
		"#else\n"
		"void main(float4 at : TEXCOORD0, float3 shadeRay : TEXCOORD1, float4 cell : TEXCOORD2, float2 pixel : VPOS, out float4 result : COLOR0, out float4 keep : COLOR1)\n"
		"{\n"
		"	float away = depthTint.y / (tex2Dlod(depthMap, float4(at.xy, 0, 0)).x - depthTint.x);\n"
		"	float3 position = float3(at.zw * away, -away);\n"
		"	float distance = length(position);\n"
		"	half3 toEye = -position / distance;\n"
		"	half4 glow = tex2Dlod(glowMap, float4(at.xy, 0, 0));\n"
		"	half4 colour = tex2Dlod(colourMap, float4(at.xy, 0, 0));\n"
		"	half4 bump = tex2Dlod(normalMap, float4(at.xy, 0, 0));\n"
		"	half3 normal = normalize(bump.xyz * 2 - 1);\n"
		"	half3 paint = colour.rgb * colour.rgb;\n"
		// the sun
		"	half facing = dot(normal, (half3)sunDirection.xyz);\n"
		"	half mirrored = saturate(dot(toEye, 2 * facing * normal - (half3)sunDirection.xyz));\n"
		"	half shine = mirrored >= 1e-4 ? exp2(log2(mirrored) * exp2(10.5 * bump.w)) : 0;\n"
		"	half3 sun = (saturate(facing) * paint + colour.w * 0.5 / (1.001 - colour.w) * shine) * sunColour.rgb;\n"
		"	half lit = 1;\n"
		// (where the four lie far apart on the shadow map, in the distance and across edges, each pixel looks at all sixteen itself)
		"#if TEST != 1 && BROAD == 2\n"
		"	float3 to0 = position - spheres[0].xyz, to1 = position - spheres[1].xyz, to2 = position - spheres[2].xyz;\n"
		"	float3 far = float3(dot(to0, to0), dot(to1, to1), dot(to2, to2));\n"
		"	float3 radii = float3(spheres[0].w, spheres[1].w, spheres[2].w);\n"
		"	float3 in3 = far < radii * radii;\n"
		"	float3 pick = in3.x > 0 ? float3(1, 0, 0) : in3.y > 0 ? float3(0, 1, 0) : float3(0, 0, 1);\n"
		"	float3 shadeAt = shadeRay * away;\n"
		"	float3 scale0 = pick.x * splitScale[0].xyz + pick.y * splitScale[1].xyz + pick.z * splitScale[2].xyz;\n"
		"	float2 weight = float2(dot(pick, weights.xyz), dot(pick.xy, weights.yz));\n"
		"	float2 pitch = float2(dot(pick, pitches.xyz), dot(pick.xy, pitches.yz));\n"
		"	float2 apart = (abs(ddx(shadeAt.xy)) + abs(ddy(shadeAt.xy))) * abs(scale0.xy) * shadowSize.xy;\n"
		"	float shaded = max(sun.r, max(sun.g, sun.b)) > 0.0005 && dot(in3, 1) > 0;\n"
		"	float alone = shaded * (max(apart.x, apart.y) * max(apart.x, apart.y) * weight.x > SHAREDLIMIT);\n"
		"	float2 odd = frac(pixel * 0.5) > 0.25;\n"
		"	float2 side = 0.5 - odd;\n"
		"	alone += side.x * ddx(alone);\n"
		"	alone += side.y * ddy(alone);\n"
		"	float2 sums = 0;\n"
		"	[branch] if (shaded > 0)\n"
		"	{\n"
		"		float radius = dot(pick, radii);\n"
		"		float away2 = dot(pick, far);\n"
		"		float inside = saturate((radius - sqrt(away2)) * dot(pick, fades.xyz));\n"
		"		float moved = radius * fades.w;\n"
		"		inside = away2 - 2 * moved * dot(pick, float3(to0.z, to1.z, to2.z)) + moved * moved < radius * radius ? 1 : inside;\n"
		"		float back = bias.y;\n"
		"		[branch] if (bias.w > 0)\n"
		"			back += away * bias.x;\n"
		"		else\n"
		"			back += pow(away, bias.z) * bias.x;\n"
		"		float3 in0 = shadeAt * scale0 + (pick.x * splitMove[0].xyz + pick.y * splitMove[1].xyz + pick.z * splitMove[2].xyz);\n"
		"		in0.z -= back;\n"
		"		float3 in1 = shadeAt * (pick.x * splitScale[1].xyz + pick.y * splitScale[2].xyz) + (pick.x * splitMove[1].xyz + pick.y * splitMove[2].xyz);\n"
		"		in1.z -= back;\n"
		"		[branch] if (alone > 0.1)\n"
		"			sums = float2(Wide(in0, weight.x, pitch.x), 1);\n"
		"		else\n"
		"			sums = Look(in0, weight.x, pitch.x, odd);\n"
		"		[branch] if (inside < 1)\n"
		"		{\n"
		"			float2 more = sums.y;\n"
		"			[branch] if (pick.z == 0)\n"
		"			{\n"
		"				[branch] if (alone > 0.1)\n"
		"					more = float2(Wide(in1, weight.y, pitch.y), 1);\n"
		"				else\n"
		"					more = Look(in1, weight.y, pitch.y, odd);\n"
		"			}\n"
		"			sums = lerp(more, sums, inside);\n"
		"		}\n"
		"	}\n"
		"	float2 all = sums + side.x * ddx(sums);\n"
		"	all += side.y * ddy(all);\n"
		"	sums = alone > 0.1 ? sums : all;\n"
		"	lit = sums.y > 0.01 ? sums.x / sums.y : 1;\n"
		"#elif BROAD == 3\n"
		"	[branch] if (max(sun.r, max(sun.g, sun.b)) > 0.0005)\n"
		"	{\n"
		"		float2 there = tex2Dlod(halfMap, float4(at.xy - halfMove.xy, 0, 0)).xy;\n"
		"		lit = there.x;\n"
		"#if TEST != 8\n"
		"		[branch] if (abs(there.y * away - 1) > halfMove.z)\n"
		"			lit = Own(position, shadeRay * away, away);\n"
		"#endif\n"
		"	}\n"
		"#elif TEST != 1\n"
		"	[branch] if (max(sun.r, max(sun.g, sun.b)) > 0.0005)\n"
		"	{\n"
		"		float3 to0 = position - spheres[0].xyz, to1 = position - spheres[1].xyz, to2 = position - spheres[2].xyz;\n"
		"		float3 far = float3(dot(to0, to0), dot(to1, to1), dot(to2, to2));\n"
		"		float3 radii = float3(spheres[0].w, spheres[1].w, spheres[2].w);\n"
		"		float3 in3 = far < radii * radii;\n"
		"		[branch] if (dot(in3, 1) > 0)\n"
		"		{\n"
		"			float3 pick = in3.x > 0 ? float3(1, 0, 0) : in3.y > 0 ? float3(0, 1, 0) : float3(0, 0, 1);\n"
		"			float radius = dot(pick, radii);\n"
		"			float away2 = dot(pick, far);\n"
		"			float inside = saturate((radius - sqrt(away2)) * dot(pick, fades.xyz));\n"
		"			float moved = radius * fades.w;\n"  // (the middle moved to the eye)
		"			inside = away2 - 2 * moved * dot(pick, float3(to0.z, to1.z, to2.z)) + moved * moved < radius * radius ? 1 : inside;\n"
		"			float3 shadeAt = shadeRay * away;\n"
		"			float back = bias.y;\n"
		"			[branch] if (bias.w > 0)\n"
		"				back += away * bias.x;\n"
		"			else\n"
		"				back += pow(away, bias.z) * bias.x;\n"
		"			float3 in0 = shadeAt * (pick.x * splitScale[0].xyz + pick.y * splitScale[1].xyz + pick.z * splitScale[2].xyz)\n"
		"				+ (pick.x * splitMove[0].xyz + pick.y * splitMove[1].xyz + pick.z * splitMove[2].xyz);\n"
		"			in0.z -= back;\n"
		"#if BROAD\n"
		"			[branch] if (pick.x * pitches.w > 0)\n"
		"				lit = Wide(in0, weights.x, pitches.x);\n"
		"			else\n"
		"				lit = Broad(in0, dot(pick, weights.xyz), dot(pick, pitches.xyz));\n"
		"#else\n"
		"			lit = Shadow(in0, dot(pick, weights.xyz), pick.x > 0 && TEST != 3);\n"
		"#endif\n"
		"			[branch] if (inside < 1)\n"
		"			{\n"
		"				float next = 1;\n"
		"				[branch] if (pick.z == 0)\n"
		"				{\n"
		"					float3 in1 = shadeAt * (pick.x * splitScale[1].xyz + pick.y * splitScale[2].xyz) + (pick.x * splitMove[1].xyz + pick.y * splitMove[2].xyz);\n"
		"					in1.z -= back;\n"
		"#if BROAD\n"
		"					next = Broad(in1, dot(pick.xy, weights.yz), dot(pick.xy, pitches.yz));\n"
		"#else\n"
		"					next = Shadow(in1, dot(pick.xy, weights.yz), false);\n"
		"#endif\n"
		"				}\n"
		"				lit = lerp(next, lit, inside);\n"
		"			}\n"
		"		}\n"
		"	}\n"
		"#endif\n"
		"	half3 sum = glow.rgb * 0.5 / (1.001 - glow.rgb) + paint * (half3)ambient.rgb + sun * lit;\n"
		// the ambient light volumes
		"#if VOLUMES\n"
		"	float4 cellAt = float4(cell.xyz * away + cellMove.xyz, 0);\n"
		"	half4 a = tex3Dlod(volume0, cellAt);\n"
		"	half4 b = tex3Dlod(volume1, cellAt);\n"
		"	half4 c = tex3Dlod(volume2, cellAt);\n"
		"	half3 up = half3(dot((half3)toWorld[0].xyz, normal), dot((half3)toWorld[1].xyz, normal), dot((half3)toWorld[2].xyz, normal));\n"
		"	half3 light = max(0, (half3(a.w, b.w, c.w) - a.rgb * up.y - b.rgb * up.z - c.rgb * up.x) * (half3)diffuseBlend.rgb);\n"
		"	light = lerp(light, light * paint, (half)diffuseBlend.w);\n"
		"	half middle = saturate(dot(normal, normalize(toEye + normal)));\n"
		"	middle = middle >= 1e-5 ? exp2(log2(middle) * bump.w * shineBlend.w) : exp2(-16.6096401 * bump.w * shineBlend.w);\n"
		"	sum += light + light * (middle * colour.w) * (half3)shineBlend.rgb;\n"
		"#endif\n"
		// the occlusion and the fog
		"	half seen = tex2Dlod(occlusionMap, float4(at.xy, 0, 0)).x;\n"
		"	half3 shade = lerp((half3)tint.rgb, 1, seen * seen);\n"
		"	half fog = saturate((distance - fogRange.x) * fogRange.y) * fogRange.z * glow.w;\n"
		"#if HEIGHT\n"
		"	fog = max(fog, (half)(saturate((cell.w * away + cellMove.w - fogHeight.x) * fogHeight.y) * fogHeight.z));\n"
		"#endif\n"
		"	shade *= 1 - fog;\n"
		"	result = float4(sum * shade + fogColour.rgb * fog, 1);\n"
		"	keep = float4(shade, 1);\n"
		"#if TEST == 4\n"
		"	result = keep = at.xyxy;\n"
		"#endif\n"
				"}\n"
		"#endif\n";

	IDirect3DVertexShader9* s_vertex = 0;
	// SART_SHADOWSHARED: 0 every pixel looks for itself, 2 four pixels look together, else the shadow at half size first
	const char* Shared()
	{
		static const char* const s_env = getenv("SART_SHADOWSHARED");
		return s_env == 0 ? "3" : s_env[0] == '0' ? "1" : s_env[0] == '2' ? "2" : "3";
	}

	// whether several ways of drawing are to be told apart
	bool Measuring()
	{
		static const bool s_on = getenv("SART_LIGHTWAYS") != 0 || (getenv("SART_ONEPASS") != 0 && getenv("SART_ONEPASS")[0] == '5');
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
			const D3D_SHADER_MACRO macros[] = { { "VOLUMES", "0" }, { "BROAD", "3" }, { "HEIGHT", "0" }, { "HALF", "1" }, { 0, 0 } };
			if (D3DCompile(kPixel, sizeof(kPixel) - 1, 0, macros, 0, "main", "ps_3_0", 0, 0, &code, 0) != S_OK
				|| device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_halfProgram) != D3D_OK)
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
			return device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_G16R16F, D3DPOOL_DEFAULT, &s_half, 0) == D3D_OK;
		}
		return true;
	}

	enum { kVolumes = 1, kBroad = 2, kHeight = 4, kKinds = 8 };  // the light volumes, a wide shadow filter, ground fog
	IDirect3DPixelShader9* s_pixel[kKinds];
	bool s_missing[kKinds];
	const unsigned int kTests = 10;
	IDirect3DPixelShader9* s_tests[kTests];
	bool s_broken = false;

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
		if (s_vertex == 0 && D3DCompile(kVertex, sizeof(kVertex) - 1, 0, 0, 0, "main", "vs_3_0", 0, 0, &code, 0) == S_OK)
		{
			device->CreateVertexShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_vertex);
			code->Release();
			code = 0;
		}
		// (all of them compiled beforehand by shader_variants.py and make_shaders.py)
		const D3D_SHADER_MACRO macros[] = { { "VOLUMES", (kind & kVolumes) != 0 ? "1" : "0" }, { "BROAD", (kind & kBroad) == 0 ? "0" : Shared() },
			{ "HEIGHT", (kind & kHeight) != 0 ? "1" : "0" }, { 0, 0 } };
		if (D3DCompile(kPixel, sizeof(kPixel) - 1, 0, macros, 0, "main", "ps_3_0", 0, 0, &code, 0) == S_OK)
		{
			device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()), &s_pixel[kind]);
			code->Release();
			code = 0;
		}
		// SART_ONETEST=1, for measuring: each frame another kind, the parts of the program left out
		if (getenv("SART_ONETEST") != 0 || Measuring())
		{
			static const char* const kDigits[kTests] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
			for (unsigned int i = Measuring() ? 6 : 1; i < (Measuring() ? 8 : 7); ++i)
			{
				const D3D_SHADER_MACRO macros[] = { { "VOLUMES", i == 2 ? "0" : "1" }, { "BROAD", i == 7 ? "2" : i == 6 ? Shared() : "0" }, { "HEIGHT", "0" }, { "TEST", kDigits[i == 7 ? 0 : i] }, { 0, 0 } };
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

	SlScenePSSMMaskTask* s_mask;
	SlSceneDeferredShadingTask* s_shading;
	SlSceneDeferredGIShadingTask* s_volumes;
	SlSceneSSAOFogTask* s_fog;
	bool s_done;

	const D3DRENDERSTATETYPE kStates[] = { D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_STENCILENABLE, D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE,
		D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_CULLMODE, D3DRS_FILLMODE, D3DRS_COLORWRITEENABLE, D3DRS_SRGBWRITEENABLE, D3DRS_ZFUNC };
	// (drawn at the far end: where nothing has been drawn there is only the sky to come, and no light to work out)
	const DWORD kValues[] = { D3DZB_TRUE, FALSE, FALSE, FALSE, TRUE, D3DBLEND_ONE, D3DBLEND_SRCCOLOR2, D3DBLENDOP_ADD, D3DCULL_NONE, D3DFILL_SOLID, 0xF, FALSE, D3DCMP_GREATER };
	const unsigned int kStateCount = sizeof(kStates) / sizeof(kStates[0]);

	bool Lights(const SlSceneDeferredShadingTask* shading, const SlSceneLight* light)
	{
		const unsigned int mask = shading->m_sceneCamera.Get()->m_gatherMask;
		return (shading->m_modelMask & light->m_passFlags) != 0 && mask != 0 && (light->m_layerMask & mask) != 0;
	}

	void SetTexture(IDirect3DDevice9* device, unsigned int stage, const SlTexture* texture, bool linear, bool four = false)
	{
		device->SetTexture(stage, texture != 0 ? texture->m_platform.m_pTexture : 0);  // (none: the occlusion switched off)
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, linear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, linear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, 0);
		device->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, four ? MAKEFOURCC('G', 'E', 'T', '4') : MAKEFOURCC('G', 'E', 'T', '1'));
		if (!four)
		{
			device->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, 0);
		}
	}

	// the passes drawn apart after all: which of the reasons below, in the log when it changes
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

	bool Draw(SlRenderContext& context, SlSceneManager* scene, char asked = 0)
	{
		static const char* const s_env = getenv("SART_ONEPASS");
		SlSceneSSAOTask* const occlusion = s_fog->m_ssaoTask.Get();
		const SlScenePSSMTask* const shadows = s_mask->m_shadowTask.Get();
		const SlTexture* const output = occlusion != 0 ? occlusion->m_output.Get() : 0;
		if ((s_env != 0 && s_env[0] == '0') || SlRenderer_IsDeferredShading() == 0 || SlScenePSSMTask::s_quality == 0)
		{
			return Not(1);
		}
		if (shadows == 0 || shadows->m_cascadeCount != 3 || s_mask->m_mode == 1)
		{
			return Not(8);
		}
		if (s_shading->m_enabled == 0 || s_volumes->m_enabled == 0 || s_fog->m_enabled == 0)
		{
			return Not(9 + (s_shading->m_enabled == 0) + 2 * (s_volumes->m_enabled == 0) + 4 * (s_fog->m_enabled == 0));
		}
		if (SlSceneSSAOTask::s_bMultiViewportLowQualityEnabled != 0 || output == 0
			|| s_shading->m_viewport.m_width != output->m_width || s_shading->m_viewport.m_height != output->m_height)
		{
			return Not(20);
		}
		// one sun with a shadow
		const SlSceneLight* sun = 0;
		for (unsigned int i = 0; i < scene->GetLightCount(); ++i)
		{
			const SlSceneRef<SlSceneLight> light = scene->m_lights[i];
			if (Lights(s_shading, light.Get()))
			{
				if (sun != 0 || light->m_castShadows == 0)
				{
					return Not(2);
				}
				sun = light.Get();
			}
		}
		const bool volumes = s_volumes->m_giEnabled != 0 && s_volumes->m_giTexture0.Get() != 0 && s_volumes->m_giTexture1.Get() != 0 && s_volumes->m_giTexture2.Get() != 0;
		IDirect3DDevice9* const device = context.m_pDevice;
		if (sun == 0 || (s_volumes->m_giEnabled != 0 && !volumes))
		{
			return Not(sun == 0 ? 3 : 100 + (s_volumes->m_giTexture0.Get() != 0) + 2 * (s_volumes->m_giTexture1.Get() != 0) + 4 * (s_volumes->m_giTexture2.Get() != 0));
		}

		SlSceneCamera* const view = s_mask->m_sceneCamera.Get();
		SlCamera* const camera = view->m_pCamera.Get();
		SlModelLibrary::SetViewMatrix(context, view->m_viewMatrix);
		camera->Set(context);
		SlSimdMath::SlMatrix4 matrices[4];
		SlSimdMath::SlVector4 scales[4];
		s_mask->SetupShadowConstantsAndMatrices(context, s_mask->m_depth, matrices, scales);
		const SlTexture* const shadow = shadows->m_shadowTexture.Get();
		float reach[3];
		float pitches[3];
		const bool ground = context.m_groundFog.Z() > 1e-06f;
		unsigned int kind = (volumes ? kVolumes : 0) | (ground ? kHeight : 0);
		for (unsigned int i = 0; i < 3; ++i)
		{
			const float wanted = scales[i][0] * static_cast<float>(shadow->m_width) * 1.25f;
			reach[i] = wanted < 1.5f ? 1.5f : wanted;
			pitches[i] = 0.0f;
			if (reach[i] > (i == 0 ? 2.5f : 2.0f))
			{
				kind |= kBroad;
			}
			pitches[i] = reach[i] > 2.5f ? ceilf((reach[i] + 0.5f) / 1.5f) : 2.0f;  // (at two texels apart every texel within reach is looked at)
		}
		// (nine groups further apart than that leave a faint pattern in the edge: sixteen, closer together, where it is that wide up close)
		// the splits' textures lie the same way around, so one ray does for the three
		float toShade[3][4];
		float splitScale[3][3];
		float splitMove[3][3];
		for (unsigned int i = 0; i < 3; ++i)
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
				const float along = (m[j][0] * a[0] + m[j][1] * a[1] + m[j][2] * a[2]) / (a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
				const float off = fabsf(m[j][0] - along * a[0]) + fabsf(m[j][1] - along * a[1]) + fabsf(m[j][2] - along * a[2]);
				if (!(off <= 1e-3f * (fabsf(m[j][0]) + fabsf(m[j][1]) + fabsf(m[j][2]))))
				{
					return Not(6);
				}
				splitScale[i][j] = along;
				splitMove[i][j] = m[j][3];
			}
		}
		const bool wide = reach[0] > 4.0f;
		if (wide)
		{
			pitches[0] = ceilf((reach[0] + 0.5f) * 0.5f);
		}
		const char shared = Shared()[0];
		if (shared != '1')
		{
			kind |= kBroad;
			for (unsigned int i = 0; i < 3; ++i)
			{
				const float needed = ceilf((reach[i] + 0.5f) * 0.5f);
				pitches[i] = needed < 2.0f ? 2.0f : needed;
			}
		}
		if (pitches[0] > 8.0f || pitches[1] > 8.0f || pitches[2] > 8.0f)
		{
			return Not(4);
		}
		// for measuring: SART_LIGHTWAYS=<ways> takes a turn with each a frame, and SASRT_PASSTIMES keeps their times apart (ways.py):
		// 0 as always, 1 without shadows, 2 without the ambient volumes, 3 neither, 4 narrow shadows, 5 nothing drawn,
		// 6 those that look for themselves in both splits, 7 four pixels looking together
		// R (SART_ONEPASS=5) every pixel working out the whole filter itself
		static const char* const s_ways = getenv("SART_LIGHTWAYS");
		char way = '0';
		if (s_ways != 0 && s_ways[0] != 0)
		{
			static unsigned int s_turn = 0;
			way = s_ways[++s_turn % strlen(s_ways)];
			device->SetSamplerState(9, D3DSAMP_MIPMAPLODBIAS, MAKEFOURCC('T', 'A', 'G', way));
			kind = way == '4' ? kind & ~kBroad : way == '2' || way == '3' ? kind & ~kVolumes : kind;
		}
		way = asked != 0 ? asked : way;
		if (!MakePrograms(device, kind))
		{
			return Not(s_broken ? 5 : 30 + kind);
		}

		const bool halved = shared == '3' && way != '7' && (output->m_width & 1) == 0 && (output->m_height & 1) == 0
			&& MakeHalf(device, output->m_width / 2, output->m_height / 2);
		if (shared == '3' && way != '7' && !halved)
		{
			return Not(7);
		}

		occlusion->Process(context, scene);

		SlDisplay::BeginScene(context, 0);
		float c[34][4];
		memset(c, 0, sizeof(c));
		const float cameraNear = camera->m_near;
		const float cameraFar = camera->m_far;
		c[0][0] = cameraFar / (cameraFar - cameraNear);
		c[0][1] = -cameraNear * cameraFar / (cameraFar - cameraNear);
		SlSimdMath::SlVector4 direction;
		SlSimdMath::Normalise3(SlSimdMath::SlVec(sun->m_matrix.row[2])).Store(direction);
		float length = 0.0f;
		for (unsigned int i = 0; i < 3; ++i)
		{
			c[1][i] = -(direction[0] * context.m_view.row[0][i] + direction[1] * context.m_view.row[1][i] + direction[2] * context.m_view.row[2][i]);
			length += c[1][i] * c[1][i];
		}
		length = sqrtf(length);
		for (unsigned int i = 0; i < 3; ++i)
		{
			c[1][i] /= length;
			c[30][i] = occlusion->m_enabled != 0 ? occlusion->m_settings.m_tintColour[i] : 1.0f;  // (without it the original has the fog alone)
			c[32][i] = pitches[i];
			c[32][3] = wide ? 1.0f : 0.0f;
			c[2][i] = const_cast<SlSceneLight*>(sun)->m_light.Get()->m_colour[i];
			c[5][i] = context.m_fogColour[i];
		}
		const float fogLength = context.m_fogParams[1] - context.m_fogParams[0];
		c[4][0] = context.m_fogParams[0];
		c[4][1] = fogLength != 0.0f ? 1.0f / fogLength : 0.0f;
		c[4][2] = context.m_fogParams[2];
		if (ground)
		{
			const float high = context.m_groundFog[1] - context.m_groundFog[0];
			c[31][0] = context.m_groundFog[0];
			c[31][1] = high != 0.0f ? 1.0f / high : 1e30f;
			c[31][2] = context.m_groundFog[2];
		}
		float toCell[3][4];
		SlSimdMath::SlMatrix4 world;
		SlSimdMath::Inverse(SlSimdMath::SlMat(context.m_view)).Store(world);
		for (unsigned int i = 0; i < 3; ++i)
		{
			const float low = (&s_volumes->m_box.m_min.X())[i];
			const float scale = 1.0f / ((&s_volumes->m_box.m_max.X())[i] - low);
			for (unsigned int j = 0; j < 4; ++j)
			{
				c[9 + i][j] = world.row[j][i];
				toCell[i][j] = (world.row[j][i] - (j == 3 ? low : 0.0f)) * scale;
			}
		}
		for (unsigned int i = 0; i < 4; ++i)
		{
			c[12][i] = s_volumes->m_vectorA[i];
			c[13][i] = s_volumes->m_vectorB[i] * (i == 3 ? 64.0f : 1.0f);
		}
		for (unsigned int i = 0; i < 3; ++i)
		{
			memcpy(c[14 + i], &shadows->m_viewSpheres[i], sizeof(float) * 4);
			c[17][i] = 1.0f / (c[14 + i][3] - s_mask->m_fade * c[14 + i][3]);
			c[29][i] = 1.0f / (reach[i] * reach[i]);
		}
		for (unsigned int i = 0; i < 3; ++i)
		{
			memcpy(c[18 + i], splitScale[i], sizeof(splitScale[i]));
			memcpy(c[21 + i], splitMove[i], sizeof(splitMove[i]));
			c[6][i] = toCell[i][3];
		}
		c[6][3] = world.row[3][1];
		c[27][3] = s_mask->m_softness == 1.0f ? 1.0f : 0.0f;
		c[17][3] = 1.0f - s_mask->m_fade;
		const float extent = shadows->m_extent * 2.0f;
		c[27][0] = s_mask->m_softNear / extent;
		c[27][1] = s_mask->m_softFar / extent;
		c[27][2] = s_mask->m_softness;
		c[28][0] = static_cast<float>(shadow->m_width);
		c[28][1] = static_cast<float>(shadow->m_height);
		c[28][2] = 1.0f / c[28][0];
		c[28][3] = 1.0f / c[28][1];

		c[33][0] = 0.5f / static_cast<float>(output->m_width);
		c[33][1] = 0.5f / static_cast<float>(output->m_height);
		c[33][2] = 0.003f;
		c[33][3] = 0.24f;
		static const char* const s_limits = getenv("SART_HALFLIMITS");  // (for measuring)
		if (s_limits != 0)
		{
			sscanf(s_limits, "%f,%f", &c[33][2], &c[33][3]);
		}
		if (way == 'R')
		{
			c[33][2] = -1.0f;
		}
		if (way == '1' || way == '3')
		{
			c[14][3] = c[15][3] = c[16][3] = 0.0f;
		}
		// the corners, moved by half a pixel (Direct3D 9's pixel centres), the ray with them; at half size (the lower right one
		// of each four pixels) the ray lies the other way from the pixel
		const float tanX = tanf(camera->GetFovY() * 0.5f);
		const float tanY = tanf(camera->m_fovY * 0.5f);
		const auto corners = [&](float (*quad)[15], bool half)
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
				float corner[15] = { x, y, 1.0f, 1.0f, half ? u + c[33][0] : u, half ? v + c[33][1] : v, rayX, rayY };
				for (unsigned int j = 0; j < 3; ++j)
				{
					corner[8 + j] = toShade[j][0] * rayX + toShade[j][1] * rayY - toShade[j][2];
					corner[11 + j] = toCell[j][0] * rayX + toCell[j][1] * rayY - toCell[j][2];
				}
				corner[14] = world.row[0][1] * rayX + world.row[1][1] * rayY - world.row[2][1];
				memcpy(quad[i], corner, sizeof(corner));
			}
		};
		const DWORD kFormat = D3DFVF_XYZW | D3DFVF_TEX3 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE3(1) | D3DFVF_TEXCOORDSIZE4(2);
		if (halved)
		{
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
			const D3DVIEWPORT9 all = { 0, 0, s_halfWidth, s_halfHeight, 0.0f, 1.0f };
			device->SetViewport(&all);
			DWORD states[kStateCount + 1];
			for (unsigned int i = 0; i < kStateCount; ++i)
			{
				device->GetRenderState(kStates[i], &states[i]);
				device->SetRenderState(kStates[i], kStates[i] == D3DRS_CULLMODE ? D3DCULL_NONE : kStates[i] == D3DRS_FILLMODE ? D3DFILL_SOLID : kStates[i] == D3DRS_COLORWRITEENABLE ? 0xF
					: kStates[i] == D3DRS_SRCBLEND || kStates[i] == D3DRS_DESTBLEND || kStates[i] == D3DRS_BLENDOP ? 1 : 0);
			}
			device->GetRenderState(D3DRS_SCISSORTESTENABLE, &states[kStateCount]);
			device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
			device->Clear(0, 0, D3DCLEAR_TARGET, 0, 1.0f, 0);
			SetTexture(device, 8, s_mask->m_depth.Get(), false);
			SetTexture(device, 9, shadow, false, true);
			device->SetVertexShader(s_vertex);
			device->SetPixelShader(s_halfProgram);
			device->SetPixelShaderConstantF(0, c[0], 34);
			device->SetFVF(kFormat);
			float quad[4][15];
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

		SlRenderTarget target = s_shading->m_renderTarget;
		target.m_colour[0].m_texture = occlusion->m_output;
		SlRenderer::SetRenderTarget(context, target, 0, 0);
		SlRenderer::PushViewport(context, s_shading->m_viewport);
		SlRenderStateManager::PushState(context, s_shading->m_renderState, 1);
		// (the depth read from the start, so the driver keeps it for reading only through all of this: a change splits the pass)
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetTexture(8, s_mask->m_depth->m_platform.m_pTexture);
		device->SetPixelShader(s_pixel[kind]);
		device->Clear(0, 0, D3DCLEAR_TARGET | D3DCLEAR_STENCIL, s_env != 0 && s_env[0] == '3' ? 0xFFFF00FF : 0, 1.0f, 0);  // (SART_ONEPASS=3, for testing: what neither this nor the sky covers, in purple)

		// what the original leaves in the shared light constants
		SlModelLibrary::SetWorldMatrix(context, g_SlMatrix4_Identity);
		SlSimdMath::SlVector4 ambient;
		ambient = g_SlVector4_Zero;
		for (unsigned int i = 0; i < scene->GetType1LightCount(); ++i)
		{
			const SlSceneRef<SlSceneLight> light = scene->m_type1Lights[i];
			if (Lights(s_shading, light.Get()))
			{
				(SlSimdMath::SlVec(light->m_light.Get()->m_colour) + SlSimdMath::SlVec(ambient)).Store(ambient);
			}
		}
		SlModelLibrary::SetAmbient(context, ambient);
		SlModelLibrary::SetLight(context, sun->m_matrix, 0, const_cast<SlSceneLight*>(sun)->m_light.Get());
		s_shading->RenderLights(context, scene);

		for (unsigned int i = 0; i < 3; ++i)
		{
			c[3][i] = ambient[i];
		}
		for (unsigned int i = 0; i < kStateCount; ++i)
		{
			if (context.m_renderStates[kStates[i]] != kValues[i])
			{
				device->SetRenderState(kStates[i], kValues[i]);
			}
		}
		SetTexture(device, 8, s_mask->m_depth.Get(), false);
		SetTexture(device, 9, shadow, false, true);
		SetTexture(device, 10, occlusion->m_extra.Get(), false);
		SetTexture(device, 11, s_volumes->m_material->GetTexture(context, 4).Get(), false);
		SetTexture(device, 12, s_volumes->m_material->GetTexture(context, 5).Get(), false);
		SetTexture(device, 13, occlusion->m_result.Get(), true);
		if (volumes)
		{
			SetTexture(device, 14, s_volumes->m_giTexture0.Get(), true);
			SetTexture(device, 15, s_volumes->m_giTexture1.Get(), true);
			// (the last of the engine's own stages: through the engine, so it knows)
			SlSamplerState linear;
			linear.SetAddressU(SlTextureAddress_Clamp);
			linear.SetAddressV(SlTextureAddress_Clamp);
			linear.SetAddressW(SlTextureAddress_Clamp);
			linear.SetMinFilter(SlTextureFilter_Linear);
			linear.SetMagFilter(SlTextureFilter_Linear);
			linear.SetMipFilter(SlTextureFilter_Linear);
			SlRenderer_SetSamplerTexture(context, 7, &linear, &s_volumes->m_giTexture2);
		}
		device->SetVertexShader(s_vertex);
		static unsigned int s_test = 0;
		s_test = s_ways != 0 || Measuring() ? (way == '6' || way == '7' ? way - '0' : way == 'R' ? 6 : 0) : (s_test + 1) % 7;
		device->SetPixelShader(s_tests[s_test] != 0 ? s_tests[s_test] : s_pixel[kind]);
		if (s_tests[s_test] != 0 && s_test == 5)
		{
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		}
		device->SetPixelShaderConstantF(0, c[0], 34);
		device->SetFVF(kFormat);
		float quad[4][15];
		corners(quad, false);
		// (stage 6 is the engine's own: put back after)
		const D3DSAMPLERSTATETYPE kSampler[] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_ADDRESSW, D3DSAMP_SRGBTEXTURE, D3DSAMP_MIPMAPLODBIAS };
		IDirect3DBaseTexture9* texture6 = 0;
		DWORD sampler6[8];
		if (halved)
		{
			device->GetTexture(6, &texture6);
			for (unsigned int i = 0; i < 8; ++i)
			{
				device->GetSamplerState(6, kSampler[i], &sampler6[i]);
				device->SetSamplerState(6, kSampler[i], i < 2 ? D3DTEXF_LINEAR : i == 2 ? D3DTEXF_NONE : i < 6 ? D3DTADDRESS_CLAMP : 0);
			}
			device->SetTexture(6, s_half);
		}
		if (way != '5')
		{
			device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
		}

		if (halved)
		{
			device->SetTexture(6, texture6);
			if (texture6 != 0)
			{
				texture6->Release();
			}
			for (unsigned int i = 0; i < 8; ++i)
			{
				device->SetSamplerState(6, kSampler[i], sampler6[i]);
			}
		}
		for (unsigned int i = 8; i < 16; ++i)
		{
			device->SetTexture(i, 0);
		}
		device->SetSamplerState(9, D3DSAMP_MIPMAPLODBIAS, MAKEFOURCC('G', 'E', 'T', '1'));
		device->SetSamplerState(9, D3DSAMP_MIPMAPLODBIAS, 0);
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
}

// SART_ONEPASS=2, for testing: every 60th frame lit both ways, saved as save/lit<n>_one.raw and _apart.raw (blue, green, red, alpha)
namespace
{
	void Save(SlRenderContext& context, int number, const char* name)
	{
		IDirect3DDevice9* const device = context.m_pDevice;
		IDirect3DTexture9* const texture = static_cast<IDirect3DTexture9*>(s_fog->m_ssaoTask->m_output->m_platform.m_pTexture);
		IDirect3DSurface9 *from = 0, *middle = 0, *to = 0;
		D3DSURFACE_DESC size;
		if (texture->GetSurfaceLevel(0, &from) != D3D_OK || from->GetDesc(&size) != D3D_OK
			|| device->CreateRenderTarget(size.Width, size.Height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &middle, 0) != D3D_OK
			|| device->CreateOffscreenPlainSurface(size.Width, size.Height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &to, 0) != D3D_OK)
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
			const unsigned int head[2] = { size.Width, size.Height };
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
}

void SlSceneOnePass_Begin(SlScenePSSMMaskTask* mask, SlSceneDeferredShadingTask* shading, SlSceneDeferredGIShadingTask* volumes, SlSceneSSAOFogTask* fog)
{
	s_mask = mask;
	s_shading = shading;
	s_volumes = volumes;
	s_fog = fog;
	s_done = false;
}

// The copy of the scene: only water, glass and heat read it. In a frame without them the two pictures change places instead,
// and the water's part of the frame is drawn on in the same pass. The frame before says which it will be; when something
// reads the copy after all it is made right there (d3d9_device.cpp, PrepareDraw).
static SlSceneTask* s_copyTask; static SlSceneTask* s_waterTask; static SlTexture* s_copyFrom; static SlTexture* s_copyTo; static bool s_copyRead = true;

void SlSceneOnePass_BeginCopy(SlSceneCopyRenderTargetTask* copy, SlSceneTask* water, SlTexture* from, SlTexture* to)
{
	s_copyTask = copy;
	s_waterTask = water;
	s_copyFrom = from;
	s_copyTo = to;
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
		const bool alike = s_copyFrom->m_width == s_copyTo->m_width && s_copyFrom->m_height == s_copyTo->m_height
			&& s_copyFrom->m_format == s_copyTo->m_format && from.m_pTexture != 0 && to.m_pTexture != 0;
		if (!alike || s_copyRead)
		{
			task->Process(context, scene);
			context.m_pDevice->SetSamplerState(6, D3DSAMP_MIPMAPLODBIAS, MAKEFOURCC('S', 'C', 'N', 'W'));  // (after it: it reads the picture itself)
			return true;
		}
		context.m_pDevice->SetSamplerState(6, D3DSAMP_MIPMAPLODBIAS, MAKEFOURCC('S', 'C', 'N', 'L'));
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
		return true;
	}
	task->Process(context, scene);
	const bool read = context.m_pDevice->SetSamplerState(6, D3DSAMP_MIPMAPLODBIAS, MAKEFOURCC('S', 'C', 'N', 'E')) == S_FALSE;
	static int s_told = 0;
	if (read && !s_copyRead && s_told < 40)
	{
		++s_told;
		OutputDebugStringA("the copy of the scene: read again\n");
	}
	// (not back at once: a pool or a fire at the edge of the picture comes and goes)
	static int s_quiet = 0;
	s_quiet = read ? 0 : s_quiet + 1;
	s_copyRead = read || (s_copyRead && s_quiet < 30);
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
		// SART_ONEPASS=5, for testing: each 300th frame in several ways, the first the standard to go by (way_compare.py)
		static int s_shown = 0;
		if (s_env != 0 && s_env[0] == '5' && ++s_shown % 300 == 0)
		{
			const char kWays[] = "R67" "0";
			for (int i = 0; kWays[i] != 0; ++i)
			{
				const char name[2] = { kWays[i], 0 };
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
				s_done = false;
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
