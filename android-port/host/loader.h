// Loading the game's image and starting its code. The work is divided over loader.cpp (the file, and running it),
// imports.cpp (the functions of the host that it calls), guest_threads.cpp and function_names.cpp.
#pragma once
#include "guest.h"
#include <map>

void LoadGame(const char* imagePath, const char* mapPath); // the map is optional: names in the crash report

// Both on a thread of RunGuestThread.
void RunGameConstructors();
int RunGameMain();

extern u32 g_constructor; // the one that runs now, or 0: for the crash report

// ---- imports.cpp

void MakeRoomForThunks();
u32 MissingThunk(const char* name);                 // what the game gets when the host has no such function
const std::map<std::string, u32>& MissingImports(); // those asked for so far

// ---- crt_files.cpp

void RegisterStreams(); // the game's stdout and stderr, before LoadGame

// ---- guest_threads.cpp

// The game's thread-local variables: the values they start with, and the size of all of them.
void SetThreadStorage(const u8* startValues, u32 startValuesSize, u32 size);

// ---- function_names.cpp

void SetImagePlace(u32 start, u32 size);
size_t ReadFunctionNames(const char* mapPath); // how many
