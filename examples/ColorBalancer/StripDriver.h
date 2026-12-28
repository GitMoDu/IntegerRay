#ifndef _COLOR_BALANCER_STRIP_DRIVER_h
#define _COLOR_BALANCER_STRIP_DRIVER_h

#include <Adafruit_NeoPixel.h>
#include <IntegerRayAdafruit.h>

static constexpr uint16_t Strip1LedCount = 15;
static constexpr uint16_t Strip2LedCount = 15;
static constexpr uint8_t Strip1DataPin = 11;
static constexpr uint8_t Strip2DataPin = 10;

using Strip1DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, IntegerRay::ColorModel::Output::Grb, Strip1LedCount, 1, 0, 2>;
using Strip2DriverType = IntegerRay::Adapters::Adafruit::NeoPixelDriver<
	Adafruit_NeoPixel, IntegerRay::ColorModel::Output::Grb, Strip2LedCount, 1, 0, 2>;

#endif
