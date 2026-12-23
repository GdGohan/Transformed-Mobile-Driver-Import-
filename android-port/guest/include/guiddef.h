#pragma once
#ifndef GUID_DEFINED
#define GUID_DEFINED
typedef struct _GUID { unsigned long Data1; unsigned short Data2, Data3; unsigned char Data4[8]; } GUID;
#endif
typedef GUID IID, CLSID, UUID, FMTID, *LPGUID, *LPCLSID, *LPIID; typedef const GUID* LPCGUID;
#define REFGUID const GUID&
#define REFIID const IID&
#define REFCLSID const IID&
#define REFFMTID const IID&
inline bool operator==(const GUID& a, const GUID& b) { return __builtin_memcmp(&a, &b, sizeof(GUID)) == 0; }
inline bool operator!=(const GUID& a, const GUID& b) { return !(a == b); }
#define IsEqualGUID(a,b) ((a) == (b))
#define IsEqualIID(a,b) ((a) == (b))
#define DEFINE_GUID(n,l,w1,w2,b1,b2,b3,b4,b5,b6,b7,b8) constexpr GUID n = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }
constexpr GUID GUID_NULL = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
template <class T> constexpr GUID SlUuidOf_() { return T::SlUuid_(); }
