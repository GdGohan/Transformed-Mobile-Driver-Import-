// Runs the game from a shell, without an app: the picture goes to an image reader, which can be saved to files.
//   sasrt <game folder> <image> [arguments for the game...]     environment: SASRT_SIZE=1280x720, SASRT_SHOTS=<seconds between pictures>
#include "guest.h"
#include "run.h"
#include <atomic>
#include <math.h>
#include <media/NdkImageReader.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>
static AImageReader* g_reader; static std::atomic<int> g_frames;
void HostFrameShown() { ++g_frames; } bool HostInFront() { return true; }
static int h_CameBack() { return 0; }
static int h_BackKey() { return 0; }
static void h_Racing() {}
// SASRT_TILT: a tilt for a test, "degrees to the right,degrees back"
static int h_HasTilt() { return getenv("SASRT_TILT") != 0; }
static void h_WantTilt() {}
static int h_Tilt(float* down)
{
	const char* const tilt = getenv("SASRT_TILT");
	float right = 0, back = 0;
	if (!tilt) return 0;
	sscanf(tilt, "%f,%f", &right, &back);
	right *= float(M_PI) / 180;
	back *= float(M_PI) / 180;
	down[0] = sinf(right);
	down[1] = -cosf(right) * cosf(back);
	down[2] = -cosf(right) * sinf(back);
	return 1;
}
static const Export alone[] = { { "_h_CameBack", (void*)&h_CameBack }, { "_h_BackKey", (void*)&h_BackKey }, { "_h_Racing", (void*)&h_Racing }, { "_h_HasTilt", (void*)&h_HasTilt }, { "_h_WantTilt", (void*)&h_WantTilt }, { "_h_Tilt", (void*)&h_Tilt } };
EXPORTS(alone);
void HostFrameWait() {}
static void* Pictures(void*)
{
	const char* every = getenv("SASRT_SHOTS"); const double gap = every ? atof(every) : 0; double next = gap, report = 5; int number = 0, before = 0;
	for (;;)
	{
		usleep(4000); AImage* image = 0; const double now = Seconds(); if (now >= report) { const int f = g_frames; Log("frames: %d (%.1f a second)", f, (f - before) / 5.0); HostD3DReport(f - before); before = f; report += 5; }
		if (AImageReader_acquireLatestImage(g_reader, &image) != AMEDIA_OK || !image) continue;
		if (gap > 0 && now >= next)
		{
			next = now + gap; u8* d = 0; int size = 0; i32 stride = 0, w = 0, h = 0; AImage_getPlaneData(image, 0, &d, &size); AImage_getPlaneRowStride(image, 0, &stride); AImage_getWidth(image, &w); AImage_getHeight(image, &h);
			char name[64]; snprintf(name, sizeof name, "/shot_%03d.ppm", number++); FILE* f = d ? fopen((g_saveFolder + name).c_str(), "wb") : 0; if (f) { fprintf(f, "P6 %d %d 255\n", w, h); std::string row(size_t(w) * 3, 0); for (int y = 0; y < h; ++y) { const u8* s = d + size_t(stride) * y; for (int x = 0; x < w; ++x) memcpy(&row[size_t(x) * 3], s + x * 4, 3); fwrite(row.data(), 1, row.size(), f); } fclose(f); Log("picture %s, frame %d", name, int(g_frames)); }
		}
		AImage_delete(image);
	}
}
// SASRT_TOUCH: fingers for a test, "start,x,y,x2,y2,seconds;...": each goes down at its start time (seconds since the start), slides
// from x,y to x2,y2 (thousandths of the picture) in the first third of its time and stays there until it ends
static void* Fingers(void*)
{
	struct Finger { double at; double x, y, x2, y2, time; int state; }; std::vector<Finger> all; for (const char* t = getenv("SASRT_TOUCH"); t && *t; ) { Finger f = {}; if (sscanf(t, "%lf,%lf,%lf,%lf,%lf,%lf", &f.at, &f.x, &f.y, &f.x2, &f.y2, &f.time) != 6) Fatal("SASRT_TOUCH: %s", t); all.push_back(f); t = strchr(t, ';'); if (t) ++t; }
	for (;;)
	{
		usleep(4000); const double now = Seconds(); int v[40], n = 0;
		for (size_t i = 0; i < all.size() && n < 10; ++i)
		{
			Finger& f = all[i]; if (f.state == 2 || now < f.at) continue; const bool end = now > f.at + f.time; double part = (now - f.at) / (f.time / 3); if (part > 1) part = 1; if (!f.state) part = 0;
			v[n * 4] = int(i) + 1; v[n * 4 + 1] = int((f.x + (f.x2 - f.x) * part) * g_windowWidth / 1000); v[n * 4 + 2] = int((f.y + (f.y2 - f.y) * part) * g_windowHeight / 1000); v[n * 4 + 3] = !f.state ? 2 | 8 : end ? 4 : 1 | 8;
			if (!f.state || end) Log("finger %d %s at %d, %d", int(i) + 1, end ? "up" : "down", v[n * 4 + 1], v[n * 4 + 2]); f.state = end && f.state ? 2 : 1; ++n;
		}
		if (n) HostTouch(v, n);
	}
}
int main(int argc, char** argv)
{ setenv("SASRT_SOUND", "null", 0);  // (test runs are silent)
	Seconds(); if (argc < 3) { puts("sasrt <game folder> <image> [arguments]"); return 2; } g_gameFolder = argv[1]; if (const char* s = getenv("SASRT_SIZE")) sscanf(s, "%dx%d", &g_windowWidth, &g_windowHeight);
	if (AImageReader_newWithUsage(g_windowWidth, g_windowHeight, AIMAGE_FORMAT_RGBA_8888, 1ull << 8 | 3, 8, &g_reader) || AImageReader_getWindow(g_reader, &g_window)) Fatal("no picture surface");
	pthread_t p; pthread_create(&p, 0, Pictures, 0); if (getenv("SASRT_TOUCH")) { pthread_t q; pthread_create(&q, 0, Fingers, 0); } StartGame(argv[2], std::vector<std::string>(argv + 3, argv + argc)); for (;;) pause();
}
