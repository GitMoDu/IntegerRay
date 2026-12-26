/*
 * IntegerRay ColorModels
 *
 * A rotating IntegerSignal color-model showcase for RGB/RGBW LED strip.
 * Requires IntegerSignal, TaskScheduler, and Adafruit NeoPixel.
 * Showcases HSV, OKLCH (absolute chroma, relative and pastel saturation), Evenlab, and Evenlch.
 */

#define _TASK_OO_CALLBACKS
#define _TASK_SLEEP_ON_IDLE_RUN
#include <TScheduler.hpp>

#include <Adafruit_NeoPixel.h>
#include <IntegerRayAdafruit.h>
#include "ColorModelAnimator.h"

// Set to 1 for SK6812 RGBW, or 0 for WS2812B RGB.
#ifndef COLORMODELS_RGBW
#define COLORMODELS_RGBW 1
#endif
#if COLORMODELS_RGBW != 0 && COLORMODELS_RGBW != 1
#error COLORMODELS_RGBW must be 0 or 1.
#endif

static constexpr uint16_t LedCount = 15;
static constexpr uint8_t LedPin = 2;
static constexpr uint32_t TargetPeriodMicros = 10000;
static_assert(LedCount > 0, "Configure at least one LED.");

#if COLORMODELS_RGBW
static constexpr uint16_t StripWhiteKelvin = IntegerRay::ColorModel::Whitepoint::Temperature::NEUTRAL_WHITE_4500K;
using StripFormat = IntegerRay::ColorModel::Output::TemplateRgbw<
	IntegerRay::ColorModel::Output::Grbw, StripWhiteKelvin>;
using DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, StripFormat, LedCount, 1, 0, 2, 3>;
Adafruit_NeoPixel HardwareStrip(LedCount, LedPin, NEO_GRBW + NEO_KHZ800);
#else
using DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, IntegerRay::ColorModel::Output::Grb, LedCount, 1, 0, 2>;
Adafruit_NeoPixel HardwareStrip(LedCount, LedPin, NEO_GRB + NEO_KHZ800);
#endif
DriverType StripDriver(HardwareStrip);
using RayEngineType = IntegerRay::Engine::TemplateRayEngine<DriverType::color_t, LedCount,
	IntegerRay::Engine::ConversionModeEnum::SeparateOutputBuffer, DriverType>;
TS::Scheduler SchedulerBase{};
RayEngineType RayEngine(SchedulerBase, StripDriver, TargetPeriodMicros);
ColorModelAnimator Animator{};

void Halt()
{
	Serial.println(F("ColorModels setup failed."));
	while (true) { ; }
}

void setup()
{
	Serial.begin(115200);
	// Do not wait for Serial: the animation also runs without a USB host.
	if (!StripDriver.Setup())
	{
		Serial.println(F("StripDriver setup failed."));
		Halt();
	}
	if (!RayEngine.Setup())
	{
		Serial.println(F("RayEngine setup failed."));
		Halt();
	}
	RayEngine.Start(&Animator);
}

void loop()
{
	SchedulerBase.execute();
}
