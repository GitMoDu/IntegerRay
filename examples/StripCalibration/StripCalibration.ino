#define _TASK_OO_CALLBACKS
#define _TASK_SLEEP_ON_IDLE_RUN
#include <TScheduler.hpp>

#include <IntegerRay.h>
#include <stdlib.h>
#include <string.h>

// Select exactly one strip adapter and output type.
#define STRIP_CALIBRATION_INERTIA_RGBW
//#define STRIP_CALIBRATION_INERTIA_RGB
//#define STRIP_CALIBRATION_ADAFRUIT_RGBW
//#define STRIP_CALIBRATION_ADAFRUIT_RGB

#if (defined(STRIP_CALIBRATION_INERTIA_RGBW) + defined(STRIP_CALIBRATION_INERTIA_RGB) \
	+ defined(STRIP_CALIBRATION_ADAFRUIT_RGBW) + defined(STRIP_CALIBRATION_ADAFRUIT_RGB)) != 1
#error Select exactly one StripCalibration adapter option.
#endif

#if defined(STRIP_CALIBRATION_ADAFRUIT_RGBW) || defined(STRIP_CALIBRATION_ADAFRUIT_RGB)
#include <Adafruit_NeoPixel.h>
#include <IntegerRayAdafruit.h>
#else
#include <IntegerRayInertia.h>
#endif

#include "Tcs3200.h"

static constexpr uint16_t LedCount = 15;
static constexpr uint8_t LedPin = 9;
static constexpr uint8_t SensorS0Pin = 2;
static constexpr uint8_t SensorS1Pin = 3;
static constexpr uint8_t SensorS2Pin = 4;
static constexpr uint8_t SensorS3Pin = 5;
static constexpr uint8_t SensorOutputPin = 6;
static constexpr uint32_t TargetPeriodMicros = 10000;
static constexpr uint32_t AutoSampleIntervalMillis = 250;
static constexpr uint8_t StableSampleCount = 5;
static constexpr uint16_t StableRatioTolerancePermille = 30;
static constexpr uint8_t StableIntensityTolerancePercent = 5;
static constexpr uint8_t CommandCapacity = 24;
static constexpr uint16_t StripWhiteKelvin = IntegerRay::ColorModel::Whitepoint::Temperature::NEUTRAL_WHITE_4500K;

#if defined(STRIP_CALIBRATION_ADAFRUIT_RGBW)
using StripFormat = IntegerRay::ColorModel::Output::TemplateRgbw<
	IntegerRay::ColorModel::Output::Grbw, StripWhiteKelvin>;
using DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, StripFormat, LedCount, 1, 0, 2, 3>;
Adafruit_NeoPixel HardwareStrip(LedCount, LedPin, NEO_GRBW + NEO_KHZ800);
DriverType StripDriver(HardwareStrip);
#elif defined(STRIP_CALIBRATION_ADAFRUIT_RGB)
using DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, IntegerRay::ColorModel::Output::Grb, LedCount, 1, 0, 2>;
Adafruit_NeoPixel HardwareStrip(LedCount, LedPin, NEO_GRB + NEO_KHZ800);
DriverType StripDriver(HardwareStrip);
#elif defined(STRIP_CALIBRATION_INERTIA_RGBW)
using StripFormat = IntegerRay::Adapters::Inertia::IntegerRayFormat::TemplateRgbw<
	IntegerRay::ColorModel::Output::Grbw, StripWhiteKelvin>;
using HardwareDriverType = Inertia::Drivers::Light::LedStrip::Sk6812::Avr::BitBangRgbwDriver<LedPin, LedCount>;
using DriverType = IntegerRay::Adapters::Inertia::StripDriver<HardwareDriverType,
	StripFormat, IntegerRay::Adapters::Inertia::OutputFormat::Rgbw, LedCount>;
HardwareDriverType HardwareStrip{};
DriverType StripDriver(HardwareStrip);
#else
using HardwareDriverType = Inertia::Drivers::Light::LedStrip::Ws2812b::Avr::BitBangDriver<LedPin, LedCount>;
using DriverType = IntegerRay::Adapters::Inertia::StripDriver<HardwareDriverType,
	IntegerRay::Adapters::Inertia::IntegerRayFormat::Rgb,
	Inertia::Drivers::Light::LedStrip::Ws2812b::OutputFormat::Grb, LedCount>;
HardwareDriverType HardwareStrip{};
DriverType StripDriver(HardwareStrip);
#endif

using internal_color_t = IntegerRay::ColorModel::Internal::color_t;
using component_t = IntegerRay::ColorModel::Internal::component_t;
using UFraction16 = IntegerSignal::FixedPoint::ScalarFraction::UFraction16;

class CalibrationDrawer : public IntegerRay::IRayDrawer
{
private:
	internal_color_t Color = IntegerRay::ColorModel::Internal::BLACK;

public:
	void SetColor(const internal_color_t color)
	{
		Color = color;
	}

	bool OnDraw(IntegerRay::IRayBuffer& buffer, const uint32_t, const uint16_t) override
	{
		for (uint16_t index = 0; index < buffer.GetCount(); ++index)
			buffer.Set(Color, index);
		return true;
	}
};

TS::Scheduler SchedulerBase{};
IntegerRay::Engine::TemplateRayEngine<DriverType::color_t, LedCount,
	IntegerRay::Engine::ConversionMode::SeparateOutputBuffer, DriverType> RayEngine(
	SchedulerBase, StripDriver, TargetPeriodMicros);
CalibrationDrawer Drawer{};
Tcs3200 Sensor(SensorS0Pin, SensorS1Pin, SensorS2Pin, SensorS3Pin, SensorOutputPin);

char Command[CommandCapacity]{};
uint8_t CommandLength = 0;
bool CommandOverflow = false;
bool AutoCapture = false;
uint8_t AutoGainPercent = 100;
uint8_t StableCount = 0;
uint32_t NextAutoSampleMillis = 0;
uint16_t PreviousRedPermille = 0;
uint16_t PreviousGreenPermille = 0;
uint16_t PreviousBluePermille = 0;
uint32_t PreviousClearFrequencyHz = 0;

struct SensorColorRatio
{
	uint16_t red;
	uint16_t green;
	uint16_t blue;
};

void halt()
{
	while (true)
		;
}

internal_color_t ScaleColor(const internal_color_t color, const uint8_t gainPercent)
{
	const component_t gain = UFraction16::GetScalar<uint8_t>(gainPercent, uint8_t(100));
	return {
		UFraction16::Fraction(gain, color.red),
		UFraction16::Fraction(gain, color.green),
		UFraction16::Fraction(gain, color.blue)
	};
}

internal_color_t FullWhiteColor()
{
#if defined(STRIP_CALIBRATION_INERTIA_RGBW) || defined(STRIP_CALIBRATION_ADAFRUIT_RGBW)
	return IntegerRay::ColorModel::Whitepoint::Planckian::GetLinearRgb(StripWhiteKelvin);
#else
	return IntegerRay::ColorModel::Internal::WHITE;
#endif
}

internal_color_t MirrorColor(const Tcs3200Reading& reading)
{
	const uint32_t maximum = IntegerSignal::MaxValue(reading.red.frequencyHz,
		IntegerSignal::MaxValue(reading.green.frequencyHz, reading.blue.frequencyHz));
	if (maximum == 0)
		return IntegerRay::ColorModel::Internal::BLACK;

	return {
		UFraction16::GetScalar<uint32_t>(reading.red.frequencyHz, maximum),
		UFraction16::GetScalar<uint32_t>(reading.green.frequencyHz, maximum),
		UFraction16::GetScalar<uint32_t>(reading.blue.frequencyHz, maximum)
	};
}

SensorColorRatio GetColorRatio(const Tcs3200Reading& reading)
{
	const uint32_t total = reading.red.frequencyHz + reading.green.frequencyHz + reading.blue.frequencyHz;
	if (total == 0)
		return { 0, 0, 0 };

	return {
		uint16_t(UFraction16::Fraction(UFraction16::GetScalar<uint32_t>(reading.red.frequencyHz, total), uint16_t(1000))),
		uint16_t(UFraction16::Fraction(UFraction16::GetScalar<uint32_t>(reading.green.frequencyHz, total), uint16_t(1000))),
		uint16_t(UFraction16::Fraction(UFraction16::GetScalar<uint32_t>(reading.blue.frequencyHz, total), uint16_t(1000)))
	};
}

void PrintChannel(const __FlashStringHelper* name, const Tcs3200ChannelReading& channel)
{
	Serial.print(name);
	Serial.print(F(" pulse-high-us="));
	Serial.print(channel.highPulseMicros);
	Serial.print(F(" frequency-hz="));
	Serial.println(channel.frequencyHz);
}

void PrintReading(const Tcs3200Reading& reading)
{
	const SensorColorRatio ratio = GetColorRatio(reading);
	PrintChannel(F("R"), reading.red);
	PrintChannel(F("G"), reading.green);
	PrintChannel(F("B"), reading.blue);
	PrintChannel(F("C"), reading.clear);
	Serial.print(F("RGB ratio permille R="));
	Serial.print(ratio.red);
	Serial.print(F(" G="));
	Serial.print(ratio.green);
	Serial.print(F(" B="));
	Serial.println(ratio.blue);
}

bool ReadSensor(Tcs3200Reading& reading)
{
	if (!Sensor.Read(reading))
	{
		Serial.println(F("No sensor pulses; check sensor power, OE, and wiring."));
		return false;
	}
	return true;
}

bool ParseGain(char* text, uint8_t& gainPercent)
{
	while (*text == ' ' || *text == '\t')
		++text;
	if (*text == '\0')
	{
		gainPercent = 100;
		return true;
	}

	char* end = nullptr;
	const long value = strtol(text, &end, 10);
	while (*end == ' ' || *end == '\t')
		++end;
	if (end == text || *end != '\0' || value < 0 || value > 100)
		return false;

	gainPercent = uint8_t(value);
	return true;
}

void SkipWhitespace(char*& text)
{
	while (*text == ' ' || *text == '\t')
		++text;
}

bool IsClose(const uint16_t left, const uint16_t right)
{
	const uint16_t difference = left > right ? left - right : right - left;
	return difference <= StableRatioTolerancePermille;
}

bool IsIntensityClose(const uint32_t current, const uint32_t previous)
{
	if (current == 0 || previous == 0)
		return false;
	const uint32_t difference = current > previous ? current - previous : previous - current;
	return difference * 100UL <= previous * StableIntensityTolerancePercent;
}

void PrintUsage()
{
	Serial.println(F("Commands: white [gain%], sample, auto [gain%], off, ?"));
	Serial.println(F("white displays white; sample logs sensor RGB; auto waits for stable RGB, logs it, then mirrors it."));
}

void ProcessCommand()
{
	Command[CommandLength] = '\0';
	if (CommandOverflow)
	{
		Serial.println(F("Command too long."));
		return;
	}

	char* text = Command;
	SkipWhitespace(text);
	if (*text == '?' && text[1] == '\0')
	{
		PrintUsage();
		return;
	}

	char* argument = text;
	while (*argument != '\0' && *argument != ' ' && *argument != '\t')
		++argument;
	if (*argument != '\0')
		*argument++ = '\0';
	SkipWhitespace(argument);

	if (strcmp(text, "white") == 0 || strcmp(text, "w") == 0)
	{
		uint8_t gainPercent;
		if (!ParseGain(argument, gainPercent))
		{
			Serial.println(F("Gain must be an integer from 0 to 100."));
			return;
		}
		AutoCapture = false;
		Drawer.SetColor(ScaleColor(FullWhiteColor(), gainPercent));
		Serial.print(F("Displaying white at "));
		Serial.print(gainPercent);
		Serial.println(F("% gain."));
		return;
	}

	if (strcmp(text, "sample") == 0 || strcmp(text, "s") == 0)
	{
		if (*argument != '\0')
		{
			PrintUsage();
			return;
		}
		Tcs3200Reading reading{};
		if (ReadSensor(reading))
			PrintReading(reading);
		return;
	}

	if (strcmp(text, "auto") == 0 || strcmp(text, "a") == 0)
	{
		if (!ParseGain(argument, AutoGainPercent))
		{
			Serial.println(F("Gain must be an integer from 0 to 100."));
			return;
		}
		Drawer.SetColor(ScaleColor(FullWhiteColor(), AutoGainPercent));
		AutoCapture = true;
		StableCount = 0;
		NextAutoSampleMillis = millis() + 250;
		Serial.println(F("Displaying white; waiting for stable sensor RGB readings."));
		return;
	}

	if (strcmp(text, "off") == 0)
	{
		if (*argument != '\0')
		{
			PrintUsage();
			return;
		}
		AutoCapture = false;
		Drawer.SetColor(IntegerRay::ColorModel::Internal::BLACK);
		Serial.println(F("Strip off."));
		return;
	}

	PrintUsage();
}

void ReadSerialCommands()
{
	while (Serial.available() > 0)
	{
		const char character = char(Serial.read());
		if (character == '\r')
			continue;
		if (character == '\n')
		{
			ProcessCommand();
			CommandLength = 0;
			CommandOverflow = false;
			continue;
		}
		if (CommandLength < CommandCapacity - 1)
			Command[CommandLength++] = character;
		else
			CommandOverflow = true;
	}
}

void PrintStableReading(const Tcs3200Reading& reading)
{
	Serial.println(F("Stable sensor reading:"));
	PrintReading(reading);
}

void UpdateAutoCapture()
{
	if (!AutoCapture || int32_t(millis() - NextAutoSampleMillis) < 0)
		return;
	NextAutoSampleMillis = millis() + AutoSampleIntervalMillis;

	Tcs3200Reading reading{};
	if (!ReadSensor(reading))
	{
		StableCount = 0;
		return;
	}

	const SensorColorRatio ratio = GetColorRatio(reading);
	if (StableCount == 0
		|| !IsClose(ratio.red, PreviousRedPermille)
		|| !IsClose(ratio.green, PreviousGreenPermille)
		|| !IsClose(ratio.blue, PreviousBluePermille)
		|| !IsIntensityClose(reading.clear.frequencyHz, PreviousClearFrequencyHz))
	{
		StableCount = 1;
	}
	else if (StableCount < StableSampleCount)
	{
		++StableCount;
	}

	PreviousRedPermille = ratio.red;
	PreviousGreenPermille = ratio.green;
	PreviousBluePermille = ratio.blue;
	PreviousClearFrequencyHz = reading.clear.frequencyHz;

	if (StableCount >= StableSampleCount)
	{
		AutoCapture = false;
		PrintStableReading(reading);
		Drawer.SetColor(ScaleColor(MirrorColor(reading), AutoGainPercent));
		Serial.println(F("Mirroring the measured RGB ratio on the strip."));
	}
}

void setup()
{
	Serial.begin(115200);
	Sensor.Begin();
	if (!StripDriver.Setup() || !RayEngine.Setup())
		halt();
	RayEngine.Start(&Drawer);
	PrintUsage();
	Serial.println(F("Use a fixed sensor distance and shield it from ambient light for comparable readings."));
}

void loop()
{
	SchedulerBase.execute();
	ReadSerialCommands();
	UpdateAutoCapture();
}
