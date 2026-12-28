#ifndef _LED_COUNTER_STRIP_DRIVER_h
#define _LED_COUNTER_STRIP_DRIVER_h

#include <Adafruit_NeoPixel.h>
#include <IntegerRayAdafruit.h>

static constexpr uint16_t LedCount = 150;
static constexpr uint8_t LedPin = 3;

using DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, IntegerRay::ColorModel::Output::Grb, LedCount, 1, 0, 2>;

#endif
