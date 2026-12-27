// How far the device test is, for the bar that the app shows over it (device_test.cpp).
#pragma once

int TestLevel();       // which of the levels is drawn now; -1: the race has not begun
double TestProgress(); // from 0 to 1
void PauseTest(bool isPaused);
