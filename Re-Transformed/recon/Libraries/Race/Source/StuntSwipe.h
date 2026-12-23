#pragma once
// Not in the original: a stunt on the Android version's drift button, by the iOS version's rules. A stunt is a flick: the
// touch has to go far enough in a short time. A slower slide, as a thumb makes that holds the button to drift, only moves
// the place that the next flick is measured from, and so does a thumb at rest. A flick counts for one update.
#include <math.h>

class StuntSwipe
{
public:
	StuntSwipe() : m_startX(0.0f), m_startY(0.0f), m_flicked(false), m_angle(0.0f), m_id(0), m_dragging(false), m_dragTime(0.0f), m_heldTime(0.0f) {}

	// a touch on the button: where it began (thousandths of the 16:9 area's width and height)
	void Begin(unsigned int id, float x, float y)
	{
		m_id = id;
		m_startX = x;
		m_startY = y;
		m_dragging = false;
		m_dragTime = 0.0f;
		m_heldTime = 0.0f;
		m_flicked = false;
	}

	void End()
	{
		m_id = 0;
		m_flicked = false;
	}

	bool Follows(unsigned int id) const { return m_id != 0 && m_id == id; }

	// one update: where the touch is now, whether the place it is measured from is on the button, and the time since the last one
	void Update(float x, float y, bool startOnButton, float deltaTime)
	{
		m_flicked = false;
		const float dragX = x - m_startX;
		const float dragY = y - m_startY;
		if (!m_dragging)
		{
			// (the touch pad's drag range and delay: SlSingleTouchTracker)
			m_heldTime += deltaTime;
			if (dragX * dragX + dragY * dragY < kDragRange * kDragRange && m_heldTime < kDragDelay)
			{
				return;
			}
			m_dragging = true;
			m_dragTime = 0.0f;
		}
		else
		{
			m_dragTime += deltaTime;
		}
		if (!startOnButton)
		{
			return;
		}
		const float acrossX = dragX / kUnit;
		const float acrossY = dragY / (kUnit * (16.0f / 9.0f));
		const float distance = sqrtf(acrossX * acrossX + acrossY * acrossY);
		if (distance >= kFlickDistance)
		{
			m_flicked = m_dragTime <= 0.0f || distance / m_dragTime >= kFlickSpeed;
			m_angle = atan2f(acrossY, acrossX);
			Restart(x, y);
		}
		else if (m_dragTime > kRestTime && distance < kRestDistance)
		{
			Restart(x, y);
		}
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

	float m_startX;
	float m_startY;
	bool m_flicked;
	float m_angle;

private:
	void Restart(float x, float y)
	{
		m_startX = x;
		m_startY = y;
		m_dragTime = 0.0f;
	}

	static constexpr float kUnit = 300.0f;  // distances are in 0.3 of the 16:9 area's width
	static constexpr float kFlickDistance = 0.12f * 1.1f;  // (the tenth more is the iOS version's for a phone)
	static constexpr float kFlickSpeed = 0.75f;  // a second
	static constexpr float kRestTime = 0.25f;
	static constexpr float kRestDistance = 0.05f;
	static constexpr float kDragRange = 10.0f;
	static constexpr float kDragDelay = 0.6f;

	unsigned int m_id;
	bool m_dragging;
	float m_dragTime;  // since the touch began to move, or since the last restart
	float m_heldTime;
};
