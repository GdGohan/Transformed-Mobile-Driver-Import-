#pragma once
// Not in the original: a stunt on the Android version's drift button, a flick of the thumb that may lie on it to drift.
//
// How far and how fast a flick has to go is the iOS version's. How it is measured is not: iOS measures from one place that
// it sets anew every quarter of a second under a resting thumb and again within a long flick. So a short flick was missed
// when it began late in that quarter, and a long one counted twice, which breaks off the stunt that it started. Here a
// flick is looked for in the last moments of the touch, counts once however long it is, and the thumb's way back to where
// the flick began is none.
#include <math.h>

class StuntSwipe
{
public:
	StuntSwipe() : m_flicked(false), m_angle(0.0f), m_id(0), m_count(0), m_swiping(false), m_hasFlicked(false), m_originX(0.0f), m_originY(0.0f) {}

	// a touch that began on the button: where (thousandths of the 16:9 area's width and height)
	void Begin(unsigned int id, float x, float y)
	{
		m_id = id;
		m_flicked = false;
		m_swiping = false;
		m_hasFlicked = false;
		m_count = 0;
		Add(x, y, true);
	}

	void End()
	{
		m_id = 0;
		m_flicked = false;
	}

	bool Follows(unsigned int id) const { return m_id != 0 && m_id == id; }

	// one update: where the touch is, whether that is on the button (a flick has to begin there), and the time since the last one
	void Update(float x, float y, bool onButton, float deltaTime)
	{
		m_flicked = false;
		for (int i = 0; i < m_count; ++i)
		{
			m_places[i].m_age += deltaTime;
		}
		Add(x, y, onButton);
		if (m_swiping)
		{
			// the rest of a flick that has counted, until the thumb slows down
			if (HasSlowed())
			{
				m_swiping = false;
				m_count = 0;
				Add(x, y, onButton);
			}
			return;
		}
		const Place* const from = FindFlick();
		if (from == 0)
		{
			return;
		}
		const float acrossX = Across(x - from->m_x);
		const float acrossY = Down(y - from->m_y);
		if (IsWayBack(x, y, acrossX, acrossY))
		{
			m_count = 0;
			Add(x, y, onButton);
			return;
		}
		m_flicked = true;
		m_swiping = true;
		m_hasFlicked = true;
		m_angle = atan2f(acrossY, acrossX);
		m_originX = from->m_x;
		m_originY = from->m_y;
	}

	// whether the flick went within range of an angle (0 to the right, a quarter turn down)
	bool IsTowards(float angle, float range) const
	{
		if (!m_flicked)
		{
			return false;
		}
		float off = fabsf(m_angle - angle);
		if (off > 3.14159265f)
		{
			off = 6.28318531f - off;
		}
		return off <= range;
	}

	bool m_flicked;
	float m_angle;

private:
	struct Place
	{
		float m_x;
		float m_y;
		float m_age;  // seconds
		bool m_onButton;
	};

	// distances in 0.3 of the 16:9 area's width
	static float Across(float x) { return x / 300.0f; }
	static float Down(float y) { return y / (300.0f * (16.0f / 9.0f)); }

	void Add(float x, float y, bool onButton)
	{
		if (m_count == kMostPlaces)
		{
			for (int i = 1; i < kMostPlaces; ++i)
			{
				m_places[i - 1] = m_places[i];
			}
			--m_count;
		}
		const Place place = { x, y, 0.0f, onButton };
		m_places[m_count++] = place;
	}

	float DistanceFrom(const Place& from) const
	{
		const Place& now = m_places[m_count - 1];
		const float x = Across(now.m_x - from.m_x);
		const float y = Down(now.m_y - from.m_y);
		return sqrtf(x * x + y * y);
	}

	// the farthest place on the button that the touch has left far and fast enough, or 0
	const Place* FindFlick() const
	{
		const Place* found = 0;
		float farthest = 0.0f;
		for (int i = 0; i < m_count - 1; ++i)
		{
			const float distance = DistanceFrom(m_places[i]);
			if (m_places[i].m_onButton && distance >= kFlickDistance && distance >= kFlickSpeed * m_places[i].m_age && distance > farthest)
			{
				farthest = distance;
				found = &m_places[i];
			}
		}
		return found;
	}

	bool HasSlowed() const
	{
		for (int i = m_count - 2; i >= 0; --i)
		{
			if (m_places[i].m_age >= kSlowTime)
			{
				return DistanceFrom(m_places[i]) < kFlickSpeed * m_places[i].m_age;
			}
		}
		return false;
	}

	// against the last flick, and not yet past the place where that one began
	bool IsWayBack(float x, float y, float acrossX, float acrossY) const
	{
		if (!m_hasFlicked)
		{
			return false;
		}
		const float outX = cosf(m_angle);
		const float outY = sinf(m_angle);
		return acrossX * outX + acrossY * outY < 0.0f && Across(x - m_originX) * outX + Down(y - m_originY) * outY > 0.0f;
	}

	static constexpr float kFlickDistance = 0.12f * 1.1f;  // (the tenth more is the iOS version's for a phone)
	static constexpr float kFlickSpeed = 0.75f;  // a second
	static constexpr float kSlowTime = 0.045f;  // over which the thumb has to be slower than a flick for the flick to be over
	static const int kMostPlaces = 24;

	unsigned int m_id;
	Place m_places[kMostPlaces];  // of the touch in the last updates, the newest last
	int m_count;
	bool m_swiping;
	bool m_hasFlicked;  // in this touch; m_angle and the origin are that flick's
	float m_originX;
	float m_originY;
};
