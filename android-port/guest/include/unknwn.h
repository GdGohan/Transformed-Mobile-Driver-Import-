#pragma once
#include "windows.h"
#define interface struct
#define PURE = 0
#define THIS_
#define THIS void
#define STDMETHOD(m) virtual HRESULT m
#define STDMETHOD_(t,m) virtual t m
#define DECLARE_INTERFACE(i) struct i
#define DECLARE_INTERFACE_(i,b) struct i : public b
#define DECLARE_INTERFACE_IID_(i,b,g) struct i : public b
#define MIDL_INTERFACE(x) struct
#define BEGIN_INTERFACE
#define END_INTERFACE
#define DUMMYUNIONNAME
#define DUMMYSTRUCTNAME
#define __C89_NAMELESS
#define __C89_NAMELESSSTRUCTNAME
#define __C89_NAMELESSUNIONNAME
#define EXTERN_C extern "C"
#define STDAPI extern "C" HRESULT
#ifndef __CRT_UUID_DECL
#define __CRT_UUID_DECL(t,a,b,c,d,e,f,g,h,i,j,k) extern "C++" { template <> constexpr GUID SlUuidOf_<t>() { return GUID{a,b,c,{d,e,f,g,h,i,j,k}}; } }
#endif
#ifndef __IUnknown_INTERFACE_DEFINED__
#define __IUnknown_INTERFACE_DEFINED__
struct IUnknown { virtual HRESULT QueryInterface(REFIID, void**) = 0; virtual ULONG AddRef() = 0; virtual ULONG Release() = 0; };
typedef IUnknown* LPUNKNOWN;
DEFINE_GUID(IID_IUnknown, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46);
#endif
#ifndef DEFINE_ENUM_FLAG_OPERATORS
#define DEFINE_ENUM_FLAG_OPERATORS(t)
#endif
