#ifndef _COLOR_BALANCER_STRIP_DRIVER_h
#define _COLOR_BALANCER_STRIP_DRIVER_h

#include <IntegerRayInertia.h>

static constexpr uint16_t Strip1LedCount = 15;
static constexpr uint16_t Strip2LedCount = 15;
static constexpr uint8_t Strip1DataPin = 11;
static constexpr uint8_t Strip2DataPin = 10;

using Strip1HardwareDriverType = Inertia::Drivers::Light::LedStrip::Ws2812b::Avr::BitBangDriver<Strip1DataPin, Strip1LedCount>;
using Strip2HardwareDriverType = Inertia::Drivers::Light::LedStrip::Ws2812b::Avr::BitBangDriver<Strip2DataPin, Strip2LedCount>;
using Strip1DriverType = IntegerRay::Adapters::Inertia::StripDriver<Strip1HardwareDriverType,
	IntegerRay::Adapters::Inertia::IntegerRayFormat::Rgb,
	Inertia::Drivers::Light::LedStrip::Ws2812b::OutputFormat::Grb,
	Strip1LedCount>;
using Strip2DriverType = IntegerRay::Adapters::Inertia::StripDriver<Strip2HardwareDriverType,
	IntegerRay::Adapters::Inertia::IntegerRayFormat::Rgb,
	Inertia::Drivers::Light::LedStrip::Ws2812b::OutputFormat::Grb,
	Strip2LedCount>;

#endif
