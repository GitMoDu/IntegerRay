/*
 * IntegerRay ColorBalancer
 *
 * Display the same reference-white pattern on two LED strips. Adjust each
 * strip's warm/cool color shift independently until their colors match on site.
 * See StripDriver.h for the Adafruit NeoPixel adapter, LED counts, and data pins.
 */

#define _TASK_OO_CALLBACKS
#define _TASK_SLEEP_ON_IDLE_RUN
#include <TScheduler.hpp>

#include <stdlib.h>
#include <IntegerRay.h>

#include "StripDriver.h"

using namespace IntegerRay::ColorModel;
using namespace IntegerRay::ColorModel::Grading;

static constexpr uint32_t TargetPeriodMicros = 50000;
static constexpr uint32_t SerialBaudRate = 115200;
static constexpr uint8_t CommandCapacity = 24;

static constexpr uint8_t ComponentRgb = 64;
static constexpr Internal::color_t WhiteColor = Internal::FromRGB(ComponentRgb, ComponentRgb, ComponentRgb);

char Command[CommandCapacity]{};
uint8_t CommandLength = 0;
bool CommandOverflow = false;

using WhitepointGrader = PlanckianWhitepoint<Identity>;
using Strip1Grader = ColorGraderAdapter<WhitepointGrader>;
using Strip2Grader = ColorGraderAdapter<WhitepointGrader>;

class ReferenceWhiteDrawer : public IntegerRay::IRayDrawer
{
public:
	bool OnDraw(IntegerRay::IRayBuffer& buffer, const uint32_t, const uint16_t) override
	{
		const uint16_t count = buffer.GetCount();
		for (uint16_t index = 0; index < count; index++)
		{
			buffer.Set(WhiteColor, index);
			//buffer.Set(Internal::WHITE, index);
		}
		return true;
	}
};

TS::Scheduler SchedulerBase{};

Adafruit_NeoPixel Strip1Transport(Strip1LedCount, Strip1DataPin, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel Strip2Transport(Strip2LedCount, Strip2DataPin, NEO_GRB + NEO_KHZ800);
Strip1DriverType Strip1Driver(Strip1Transport);
Strip2DriverType Strip2Driver(Strip2Transport);

IntegerRay::Engine::TemplateRayEngine<Strip1DriverType::color_t, Strip1LedCount,
	IntegerRay::Engine::ConversionMode::SeparateOutputBuffer, Strip1DriverType> Strip1Engine(
	SchedulerBase, Strip1Driver, TargetPeriodMicros);
IntegerRay::Engine::TemplateRayEngine<Strip2DriverType::color_t, Strip2LedCount,
	IntegerRay::Engine::ConversionMode::SeparateOutputBuffer, Strip2DriverType> Strip2Engine(
	SchedulerBase, Strip2Driver, TargetPeriodMicros);

Strip1Grader Strip1ColorGrader{};
Strip2Grader Strip2ColorGrader{};
ReferenceWhiteDrawer Drawer{};

void PrintUsage()
{
	Serial.println(F("Set strip whitepoint shift: 1 <percent> or 2 <percent>"));
	Serial.println(F("Range: -100 = 10000 K cool, 0 = 6500 K neutral, 100 = 2700 K warm."));
	Serial.println(F("Each accepted command reports the applied RGB channel gains."));
	Serial.println(F("Send ? for help."));
}

void SkipWhitespace(char*& text)
{
	while (*text == ' ' || *text == '\t')
		++text;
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

	const char strip = *text++;
	if ((strip != '1' && strip != '2') || (*text != ' ' && *text != '\t'))
	{
		PrintUsage();
		return;
	}
	SkipWhitespace(text);

	char* end = nullptr;
	const long percent = strtol(text, &end, 10);
	if (end == text)
	{
		PrintUsage();
		return;
	}
	SkipWhitespace(end);
	if (*end != '\0' || percent < -100 || percent > 100)
	{
		Serial.println(F("Shift must be an integer from -100 to 100."));
		return;
	}

	const int16_t shiftPercent = int16_t(percent);
	WhitepointGrader* grader = strip == '1'
		? static_cast<WhitepointGrader*>(&Strip1ColorGrader)
		: static_cast<WhitepointGrader*>(&Strip2ColorGrader);
	grader->SetShiftPercent(shiftPercent);

	Serial.print(F("Strip "));
	Serial.print(strip);
	Serial.print(F(" shift "));
	Serial.print(percent);
	Serial.print(F("% -> "));
	Serial.print(grader->GetTemperatureKelvin());
	Serial.print(F(" K; RGB channel gains R="));
	Serial.print(grader->GetRedGainPercent());
	Serial.print(F("%, G="));
	Serial.print(grader->GetGreenGainPercent());
	Serial.print(F("%, B="));
	Serial.print(grader->GetBlueGainPercent());
	Serial.println(F("%"));
}

void ReadSerialCommand()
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

void setup()
{
	Serial.begin(SerialBaudRate);
	PrintUsage();

	Strip1ColorGrader.SetTemperatureKelvin(WhitepointGrader::NEUTRAL_TEMPERATURE_KELVIN);
	Strip2ColorGrader.SetTemperatureKelvin(WhitepointGrader::NEUTRAL_TEMPERATURE_KELVIN);
	Strip1Engine.SetColorGrader(Strip1ColorGrader);
	Strip2Engine.SetColorGrader(Strip2ColorGrader);

	if (!Strip1Driver.Setup() || !Strip2Driver.Setup())
		halt();

	if (!Strip1Engine.Setup() || !Strip2Engine.Setup())
		halt();

	Strip1Engine.Start(&Drawer);
	Strip2Engine.Start(&Drawer);
}

void loop()
{
	ReadSerialCommand();
	SchedulerBase.execute();
}

void halt()
{
	while (true)
		;;
}
