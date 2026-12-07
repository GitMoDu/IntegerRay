#ifndef _LED_COUNTER_STRIP_DRIVER_h
#define _LED_COUNTER_STRIP_DRIVER_h

#include <IntegerRayInertia.h>

static constexpr uint16_t LedCount = 150;
static constexpr uint8_t LedPin = 3;

using HardwareDriverType = Inertia::Drivers::Light::LedStrip::Ws2812b::Avr::BitBangDriver<LedPin, LedCount>;
using DriverType = IntegerRay::Adapters::Inertia::StripDriver<HardwareDriverType,
	IntegerRay::Adapters::Inertia::IntegerRayFormat::Rgb,
	IntegerRay::Adapters::Inertia::OutputFormat::Rgb,
	LedCount>;

#endif
