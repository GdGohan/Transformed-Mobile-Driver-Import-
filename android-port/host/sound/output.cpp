#include "output.h"
#include "../guest.h"
#include "../run.h"
#include "sound.h"
#include <unistd.h>

namespace sound
{
	namespace
	{
		const int kCapacity = 4096, kKeptReady = 2048; // frames
		const int kBuffersBetweenTries = 100;
		const int64_t kLongestWait = 200000000; // nanoseconds

		void OnError(AAudioStream*, void* output, aaudio_result_t)
		{
			static_cast<Output*>(output)->SetLost();
		}
	} // namespace

	void Output::Start(bool isPlayed, FILE* file, double mostBehind)
	{
		m_isPlayed = isPlayed;
		m_file = file;
		m_mostBehind = mostBehind;
		m_buffersToNextTry = 0;
		m_due = Seconds();
	}

	void Output::KeepOpen()
	{
		if (m_isLost) // headphones went in or out, for one
		{
			m_gapsBefore = Gaps();
			Close(); // (and another one is opened at once)
			m_isLost = false;
		}
		if (m_isPlayed && !m_stream && m_buffersToNextTry-- <= 0)
		{
			Open();
			m_buffersToNextTry = kBuffersBetweenTries;
		}
	}

	void Output::Open()
	{
		AAudioStreamBuilder* builder = nullptr;
		if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK)
		{
			return;
		}
		AAudioStreamBuilder_setSampleRate(builder, kSampleRate);
		AAudioStreamBuilder_setChannelCount(builder, 2);
		AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
		AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
		AAudioStreamBuilder_setContentType(builder, AAUDIO_CONTENT_TYPE_SONIFICATION);
		AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
		AAudioStreamBuilder_setBufferCapacityInFrames(builder, kCapacity);
		AAudioStreamBuilder_setErrorCallback(builder, OnError, this);
		const aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &m_stream);
		AAudioStreamBuilder_delete(builder);
		if (result != AAUDIO_OK)
		{
			m_stream = nullptr;
			Log("sound: no output (%s)", AAudio_convertResultToText(result));
			return;
		}
		const int size = AAudioStream_setBufferSizeInFrames(m_stream, kKeptReady);
		AAudioStream_requestStart(m_stream);
		Log("sound: output open, %d frames kept ready of %d", size, AAudioStream_getBufferCapacityInFrames(m_stream));
	}

	void Output::Write(const float* samples)
	{
		if (!m_stream)
		{
			WriteToFile(samples);
			WaitForTime();
		}
		else if (AAudioStream_write(m_stream, samples, kBufferFrames, kLongestWait) < 0)
		{
			m_isLost = true;
		}
	}

	void Output::WriteToFile(const float* samples)
	{
		if (!m_file)
		{
			return;
		}
		int16_t whole[2 * kBufferFrames];
		for (int i = 0; i < 2 * kBufferFrames; ++i)
		{
			whole[i] = int16_t(samples[i] * 32767);
		}
		fwrite(whole, sizeof(whole), 1, m_file);
	}

	void Output::WaitForTime()
	{
		m_due += double(kBufferFrames) / kSampleRate;
		const double wait = m_due - Seconds();
		if (wait > 0)
		{
			usleep(useconds_t(wait * 1e6));
		}
		else if (wait < -m_mostBehind)
		{
			m_due = Seconds();
		}
	}

	void Output::Close()
	{
		if (m_stream)
		{
			AAudioStream_close(m_stream);
			m_stream = nullptr;
		}
		m_buffersToNextTry = 0;
		m_due = Seconds();
	}

	void Output::FinishAndClose()
	{
		if (m_stream)
		{
			AAudioStream_requestStop(m_stream);
			usleep(60000);
		}
		Close();
	}

	int Output::Gaps() const
	{
		return m_gapsBefore + (m_stream ? AAudioStream_getXRunCount(m_stream) : 0);
	}
} // namespace sound
