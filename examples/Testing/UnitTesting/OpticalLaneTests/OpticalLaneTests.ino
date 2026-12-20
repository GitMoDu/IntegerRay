#include <Arduino.h>
#include <IntegerRayOpticalOutput.h>

void ReportLaneFailure(uint16_t line)
{
	Serial.print(F("FAIL LaneChecks.h:"));
	Serial.println(line);
}

void ReportCheckFailure(uint16_t line, const __FlashStringHelper* file)
{
	Serial.print(F("FAIL "));
	Serial.print(file);
	Serial.print(':');
	Serial.println(line);
}

#include <../examples/Testing/UnitTesting/OpticalOutputTests/OpticalChecks.h>
#include "LaneChecks.h"

void setup()
{
	Serial.begin(115200);
	uint8_t failed = 0;
#define RUN_LANES(count, profileId) do { \
	Serial.print(F("Lanes: ")); Serial.print(count); \
	const bool ok = OpticalLaneChecks::Run<count>(profileId); \
	Serial.println(ok ? F(" PASS") : F(" FAIL")); if (!ok) { ++failed; } \
} while (false)
	RUN_LANES(1, 0x00);
	RUN_LANES(2, 0x01);
	RUN_LANES(4, 0x02);
	RUN_LANES(8, 0x03);
	RUN_LANES(16, 0x04);
	RUN_LANES(32, 0x05);
	RUN_LANES(64, 0x06);
#undef RUN_LANES
	if (!OpticalLaneChecks::RunOneLaneEquivalence()) { ++failed; }
	if (!LegacyOpticalChecks::TestLayoutTimingAndSnapshot()) { ++failed; }
	if (!LegacyOpticalChecks::TestFailuresAndStalls()) { ++failed; }
	if (!LegacyOpticalChecks::TestCameraRateAndTimestampWrap()) { ++failed; }
	Serial.print(F("RESULT failed: "));
	Serial.println(failed);
}

void loop() {}
