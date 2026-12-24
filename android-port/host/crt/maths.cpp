// The C library's functions for numbers.
#include "crt.h"
#include <math.h>

namespace
{
	// The compiler makes calls of these three itself, as it does for Apple's systems.
	double C_exp10(double x)
	{
		return pow(10.0, x);
	}

	struct SineAndCosine
	{
		double sine, cosine;
	};

	struct SineAndCosineF
	{
		float sine, cosine;
	};

	SineAndCosine C_sincos(double x)
	{
		return {sin(x), cos(x)};
	}

	SineAndCosineF C_sincosf(float x)
	{
		return {sinf(x), cosf(x)};
	}

	// These take and give what Android's own do. The casts choose one from the functions that share a name in C++.
	typedef float OfFloat(float);
	typedef float OfTwoFloats(float, float);
	typedef float OfFloatAndInt(float, int);
	typedef float OfFloatAndPointer(float, float*);
	typedef double OfDouble(double);
	typedef double OfTwoDoubles(double, double);

#define SAME_FUNCTION(name, type) {"_" #name, (void*)static_cast<type*>(&name)}

	const Export crtMaths[] = {
		{"___exp10", (void*)&C_exp10},
		{"___sincos_stret", (void*)&C_sincos},
		{"___sincosf_stret", (void*)&C_sincosf},
		SAME_FUNCTION(acosf, OfFloat),
		SAME_FUNCTION(asinf, OfFloat),
		SAME_FUNCTION(atanf, OfFloat),
		SAME_FUNCTION(cosf, OfFloat),
		SAME_FUNCTION(sinf, OfFloat),
		SAME_FUNCTION(tanf, OfFloat),
		SAME_FUNCTION(expf, OfFloat),
		SAME_FUNCTION(exp2f, OfFloat),
		SAME_FUNCTION(logf, OfFloat),
		SAME_FUNCTION(atan2f, OfTwoFloats),
		SAME_FUNCTION(fmodf, OfTwoFloats),
		SAME_FUNCTION(powf, OfTwoFloats),
		SAME_FUNCTION(ldexpf, OfFloatAndInt),
		SAME_FUNCTION(modff, OfFloatAndPointer),
		SAME_FUNCTION(atan, OfDouble),
		SAME_FUNCTION(cos, OfDouble),
		SAME_FUNCTION(tan, OfDouble),
		SAME_FUNCTION(exp2, OfDouble),
		SAME_FUNCTION(log10, OfDouble),
		SAME_FUNCTION(atan2, OfTwoDoubles),
		SAME_FUNCTION(fmod, OfTwoDoubles),
		SAME_FUNCTION(pow, OfTwoDoubles),
	};
	EXPORTS(crtMaths);
} // namespace
