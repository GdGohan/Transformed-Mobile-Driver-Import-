#pragma once
#include "guest.h"
void LoadGame(const char* imagePath, const char* mapPath);  // the map is optional: names in the crash report
void RunGameConstructors();  // on a guest thread, as RunGameMain
int RunGameMain();
extern u32 g_constructor;
extern "C" thread_local u64 t_guestTls;
