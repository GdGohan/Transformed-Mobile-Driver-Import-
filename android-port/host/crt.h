// What the files with the C library's functions share (crt_*.cpp). They pass on to Android's own C library, with sizes
// and longs of 32 bits; what differs in Visual C++'s library, or needs more, is told at the function.
// Functions with variable arguments, such as printf, are compiled with the game: guest/src.
#pragma once
#include "guest.h"

// An entry of a table for EXPORTS: the game's name for C_name.
#define CRT_EXPORT(name) {"_" #name, (void*)&C_##name}
