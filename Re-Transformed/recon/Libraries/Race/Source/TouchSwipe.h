#pragma once
// Not in the original: a touch button that also takes a swipe, for the Android version's item button. A tap uses the
// item its normal way, a swipe up sends it forwards and a swipe down backwards. The button reports nothing until the
// touch has shown which of the three it is: it has moved far enough, has been held, or has ended.

class TouchSwipe
{
public:
	enum Direction
	{
		kDirection_None = 0,  // a tap or a hold
		kDirection_Up,
		kDirection_Down
	};

	TouchSwipe() : m_phase(kPhase_Idle), m_direction(kDirection_None), m_time(0.0f), m_pressed(0), m_held(0), m_released(0) {}

	// one update: whether the button's touch is down, how far it has moved since it began (thousandths of the
	// screen, down is positive) and the time since the last update
	void Update(bool down, float moveX, float moveY, float deltaTime)
	{
		m_pressed = 0;
		m_held = 0;
		m_released = 0;
		switch (m_phase)
		{
		case kPhase_Idle:
			if (!down)
			{
				return;
			}
			m_phase = kPhase_Deciding;
			m_direction = kDirection_None;
			m_time = 0.0f;
			// fall through
		case kPhase_Deciding:
		{
			const float distance = moveY < 0.0f ? -moveY : moveY;
			const float side = (moveX < 0.0f ? -moveX : moveX) * (16.0f / 9.0f);  // in the height's unit
			if (distance >= kSwipeDistance && distance > side)
			{
				m_direction = moveY < 0.0f ? kDirection_Up : kDirection_Down;
			}
			else if (down && m_time < kHoldTime)
			{
				m_time += deltaTime < kLongestStep ? deltaTime : kLongestStep;
				return;
			}
			m_phase = kPhase_Fired;
			m_pressed = 1;
			m_held = 1;
			return;
		}
		case kPhase_Fired:
			if (down)
			{
				m_held = 1;
				return;
			}
			m_phase = kPhase_Idle;
			m_released = 1;
			return;
		}
	}

	int m_direction;
	unsigned int m_pressed;
	unsigned int m_held;
	unsigned int m_released;

private:
	enum Phase
	{
		kPhase_Idle,
		kPhase_Deciding,
		kPhase_Fired
	};
	static constexpr float kSwipeDistance = 25.0f;  // thousandths of the screen's height
	static constexpr float kHoldTime = 0.18f;  // seconds; longer is a hold
	static constexpr float kLongestStep = 0.05f;  // a slow frame counts for no more, so a swipe across it is still seen

	int m_phase;
	float m_time;
};
