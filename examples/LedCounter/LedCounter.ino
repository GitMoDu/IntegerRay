/*
 * IntegerRay LED Counter
 *
 * Enter a pixel count followed by newline, for example `42`, or use `COUNT 42`.
 * Pixels 0 through N-1 stay lit; pixel N flashes as the boundary marker.
 * Configure LedCount to include that marker pixel.
 */

#define _TASK_OO_CALLBACKS
#define _TASK_SLEEP_ON_IDLE_RUN
#include <TScheduler.hpp>

#include <IntegerRay.h>

#include "StripDriver.h"

static constexpr uint32_t SerialBaudRate = 115200;
static constexpr uint32_t TargetPeriodMicros = 10000;
static constexpr uint32_t FlashPeriodMicros = 500000;

class LedCounterDrawer : public IntegerRay::IRayDrawer
{
private:
	uint16_t LitCount = 0;
	bool HasCommand = false;

public:
	void SetLitCount(const uint16_t count)
	{
		LitCount = count;
		HasCommand = true;
	}

	bool OnDraw(IntegerRay::IRayBuffer& buffer, const uint32_t timestamp, const uint16_t)
	{
		const uint16_t count = buffer.GetCount();
		if (!HasCommand)
		{
			return true;
		}

		const bool markerOn = ((timestamp / FlashPeriodMicros) & 1) == 0;
		const IntegerRay::color_t on = IntegerSignal::RgbFraction16::WHITE;
		for (uint16_t index = 0; index < count; index++)
		{
			buffer.Set(index < LitCount || (index == LitCount && markerOn)
				? on
				: IntegerRay::ColorModel::Internal::BLACK, index);
		}
		return true;
	}
};

TS::Scheduler SchedulerBase{};
Adafruit_NeoPixel HardwareStrip(LedCount, LedPin, NEO_GRB + NEO_KHZ800);
DriverType StripDriver(HardwareStrip);
IntegerRay::Engine::TemplateRayEngine<DriverType::color_t, LedCount,
	IntegerRay::Engine::ConversionMode::SeparateOutputBuffer, DriverType> RayEngine(
	SchedulerBase, StripDriver, TargetPeriodMicros);
LedCounterDrawer Drawer{};

static constexpr uint8_t CommandCapacity = 12;
char Command[CommandCapacity]{};
uint8_t CommandLength = 0;
bool CommandOverflow = false;

void ProcessCommand()
{
	Command[CommandLength] = '\0';
	char* value = Command;
	while (*value == ' ' || *value == '\t')
	{
		value++;
	}
	if (value[0] == 'C' && value[1] == 'O' && value[2] == 'U' && value[3] == 'N' && value[4] == 'T')
	{
		if (value[5] != ' ' && value[5] != '\t')
		{
			Serial.println(F("Invalid command. Enter N or COUNT N."));
			return;
		}
		value += 5;
		while (*value == ' ' || *value == '\t')
		{
			value++;
		}
	}

	if (CommandOverflow || *value == '\0')
	{
		Serial.println(F("Invalid command. Enter N or COUNT N."));
		return;
	}

	uint32_t count = 0;
	for (; *value != '\0'; value++)
	{
		if (*value < '0' || *value > '9')
		{
			Serial.println(F("Invalid command. Enter N or COUNT N."));
			return;
		}
		const uint8_t digit = uint8_t(*value - '0');
		if (digit > LedCount - 1 || count > (uint32_t(LedCount - 1 - digit) / 10))
		{
			Serial.print(F("Count must be 0.."));
			Serial.println(LedCount - 1);
			return;
		}
		count = count * 10 + digit;
	}

	Drawer.SetLitCount(uint16_t(count));
	Serial.print(F("Lit LEDs: "));
	Serial.print(count);
	Serial.print(F("; flashing boundary index: "));
	Serial.println(count);
}

void ReadSerialCommand()
{
	while (Serial.available() > 0)
	{
		const char character = char(Serial.read());
		if (character == '\r')
		{
			continue;
		}
		if (character == '\n')
		{
			ProcessCommand();
			CommandLength = 0;
			CommandOverflow = false;
			continue;
		}
		if (CommandLength < CommandCapacity - 1)
		{
			Command[CommandLength++] = character;
		}
		else
		{
			CommandOverflow = true;
		}
	}
}

void setup()
{
	Serial.begin(SerialBaudRate);

	if (!StripDriver.Setup())
	{
		Serial.println(F("Strip driver setup failed."));
		while (true)
		{
		}
	}

	if (!RayEngine.Setup())
	{
		Serial.println(F("Ray engine setup failed."));
		while (true)
		{
		}
	}

	RayEngine.Start(&Drawer);
	Serial.println(F("Enter N or COUNT N, then newline. N pixels stay on; pixel N flashes."));
}

void loop()
{
	ReadSerialCommand();
	SchedulerBase.execute();
}
