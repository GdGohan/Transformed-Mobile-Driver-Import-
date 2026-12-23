#pragma once
#include "guiddef.h"
typedef struct _tagpropertykey { GUID fmtid; unsigned long pid; } PROPERTYKEY; typedef const PROPERTYKEY& REFPROPERTYKEY;
#ifndef DEFINE_PROPERTYKEY
#define DEFINE_PROPERTYKEY(n,l,w1,w2,b1,b2,b3,b4,b5,b6,b7,b8,p) constexpr PROPERTYKEY n = { { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }, p }
#endif
#define IsEqualPropertyKey(a,b) ((a).pid == (b).pid && IsEqualGUID((a).fmtid, (b).fmtid))
