#pragma once
#include <string>
#include <vector>
extern int g_logFile;  // where the log goes: 1, or the app's file
double Seconds();  // since the start
void StartGame(const char* image, const std::vector<std::string>& arguments);  // g_gameFolder is set
void HostD3DReport(int frames); void HostKey(int code, bool down); void HostTouch(const int* idXYFlags, int count);
void HostPad(int slot, int buttons, const float* triggersAndSticks);
