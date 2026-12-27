// The start screen's test (LauncherActivity, Options): how much a race costs this device.
//
// SASRT_TEST names the file for the result. Once the race has gone on for some seconds it takes, over 25 s, what a
// frame costs the video chip and the busiest thread. After that, for the log alone, the time of each step of drawing over
// some more frames; then the game ends.
#include "frame_cost.h"
#include "run.h"
#include <algorithm>
#include <atomic>
#include <stdlib.h>
#include <unistd.h>

namespace
{
	const double kSecondsBefore = 8, kSecondsMeasured = 25;
	const double kSecondsOfPasses = 5, kMostSecondsOfPasses = 15;

	std::atomic<int> g_isRacing;

	// The game's race is on (RaceHandler.cpp).
	void h_Racing()
	{
		++g_isRacing;
	}

	const Export speedTest[] = {{"_h_Racing", (void*)&h_Racing}};
	EXPORTS(speedTest);

	class SpeedTest
	{
	public:
		void FrameShown()
		{
			if (!m_resultPath || !g_isRacing)
			{
				return;
			}
			const double now = Seconds();
			if (m_isDone)
			{
				if (!g_measurePasses(0) || now - m_start > kMostSecondsOfPasses)
				{
					usleep(200000); // (the last lines are on their way to the log)
					_exit(0);
				}
				return;
			}
			if (m_start == 0)
			{
				m_start = now + kSecondsBefore;
				return;
			}
			if (now < m_start)
			{
				return;
			}
			if (m_threads.empty())
			{
				Begin(now);
				return;
			}
			++m_frames;
			if (now - m_start >= kSecondsMeasured)
			{
				Finish(now - m_start);
				MeasurePasses(now);
			}
		}

	private:
		void Begin(double now)
		{
			m_start = now;
			m_threads = WorkThreads();
			for (int32_t thread : m_threads)
			{
				m_threadTimes.push_back(ThreadTime(thread));
			}
			m_idle = VideoChipIdle();
		}

		// All times in milliseconds a frame.
		void Finish(double seconds)
		{
			double processor = 0;
			for (size_t i = 0; i < m_threads.size(); ++i)
			{
				processor = std::max(processor, (ThreadTime(m_threads[i]) - m_threadTimes[i]) / 1e6 / m_frames);
			}
			const double frame = seconds * 1000 / m_frames;
			const double videoChip = g_gpuIdleTime ? frame - (g_gpuIdleTime() - m_idle) / 1e3 / m_frames : frame;
			Log("the test: a frame %.2f ms, the video chip %.2f, the busiest thread %.2f", frame, videoChip, processor);
			if (FILE* const file = fopen(m_resultPath, "w"))
			{
				fprintf(file, "frame=%.2f\ngpu=%.2f\ncpu=%.2f\n", frame, videoChip, processor);
				fclose(file);
			}
		}

		// The result is there already: this makes each frame a little slower.
		void MeasurePasses(double now)
		{
			if (!g_measurePasses)
			{
				_exit(0);
			}
			const double frames = m_frames / (now - m_start) * kSecondsOfPasses;
			g_measurePasses(u32(std::clamp(frames, 4.0, 200.0)));
			m_start = now;
			m_isDone = true;
		}

		static int64_t VideoChipIdle() { return g_gpuIdleTime ? g_gpuIdleTime() : 0; }

		const char* const m_resultPath = getenv("SASRT_TEST");
		double m_start = 0; // of the measuring
		int m_frames = 0;
		bool m_isDone = false; // the result is written
		int64_t m_idle = 0;
		std::vector<int32_t> m_threads;
		std::vector<int64_t> m_threadTimes; // at the start
	};
} // namespace

void TestFrame()
{
	static SpeedTest test;
	test.FrameShown();
}
