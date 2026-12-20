#ifndef _STRIP_CALIBRATION_TCS3200_h
#define _STRIP_CALIBRATION_TCS3200_h

#include <Arduino.h>

struct Tcs3200ChannelReading
{
	uint32_t highPulseMicros;
	uint32_t frequencyHz;
};

struct Tcs3200Reading
{
	Tcs3200ChannelReading red;
	Tcs3200ChannelReading green;
	Tcs3200ChannelReading blue;
	Tcs3200ChannelReading clear;
};

class Tcs3200
{
private:
	const uint8_t S0Pin;
	const uint8_t S1Pin;
	const uint8_t S2Pin;
	const uint8_t S3Pin;
	const uint8_t OutputPin;

	static constexpr uint8_t PulseSampleCount = 4;
	static constexpr uint16_t FilterSettleMicros = 100;
	static constexpr uint32_t PulseTimeoutMicros = 5000;

	void SelectFilter(const bool s2, const bool s3)
	{
		digitalWrite(S2Pin, s2 ? HIGH : LOW);
		digitalWrite(S3Pin, s3 ? HIGH : LOW);
		delayMicroseconds(FilterSettleMicros);
	}

	Tcs3200ChannelReading ReadFilter(const bool s2, const bool s3)
	{
		SelectFilter(s2, s3);

		uint32_t pulseTotal = 0;
		uint8_t pulseCount = 0;
		for (uint8_t sample = 0; sample < PulseSampleCount; ++sample)
		{
			const uint32_t pulse = uint32_t(pulseIn(OutputPin, HIGH, PulseTimeoutMicros));
			if (pulse > 0)
			{
				pulseTotal += pulse;
				++pulseCount;
			}
		}

		if (pulseCount == 0)
			return { 0, 0 };

		const uint32_t averageHighPulseMicros = pulseTotal / pulseCount;
		return { averageHighPulseMicros, 500000UL / averageHighPulseMicros };
	}

public:
	Tcs3200(const uint8_t s0Pin, const uint8_t s1Pin, const uint8_t s2Pin,
		const uint8_t s3Pin, const uint8_t outputPin)
		: S0Pin(s0Pin)
		, S1Pin(s1Pin)
		, S2Pin(s2Pin)
		, S3Pin(s3Pin)
		, OutputPin(outputPin)
	{}

	void Begin()
	{
		pinMode(S0Pin, OUTPUT);
		pinMode(S1Pin, OUTPUT);
		pinMode(S2Pin, OUTPUT);
		pinMode(S3Pin, OUTPUT);
		pinMode(OutputPin, INPUT);

		// TCS3200 output scaling: S0=LOW, S1=HIGH selects 2%.
		digitalWrite(S0Pin, LOW);
		digitalWrite(S1Pin, HIGH);
		SelectFilter(false, false);
	}

	bool Read(Tcs3200Reading& reading)
	{
		reading.red = ReadFilter(false, false);
		reading.blue = ReadFilter(false, true);
		reading.clear = ReadFilter(true, false);
		reading.green = ReadFilter(true, true);
		return reading.red.frequencyHz > 0
			|| reading.green.frequencyHz > 0
			|| reading.blue.frequencyHz > 0;
	}
};

#endif
