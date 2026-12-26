# IntegerRay

![IntegerRay banner](media/Banner.jpg)

C++11 Arduino-compatible software library for efficient RGB/RGBW LED strip animation, color grading, and integration with external addressable LED drivers, using a 15 bit-per-channel HDR internal color model.

## Driver adapters

The library does not include hardware transports. Its optional ready-to-use strip drivers wrap transports from these libraries:

- `IntegerRayInertia.h` provides IntegerRay drivers wrapping [Inertia](https://github.com/GitMoDu/Inertia) transports.
- `IntegerRayAdafruit.h` provides an IntegerRay driver wrapping [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel).
- `IntegerRayFastLED.h` provides an IntegerRay driver wrapping [FastLED](https://github.com/FastLED/FastLED) controllers.
- `IntegerRayNeoPixelBus.h` provides an IntegerRay driver wrapping [NeoPixelBus](https://github.com/Makuna/NeoPixelBus).

## Output conversion memory

`TemplateRayEngine` takes `IntegerRay::Engine::ConversionModeEnum` as a template argument:

- `SeparateOutputBuffer` converts the HDR draw frame into a distinct native output frame. The HDR frame remains intact during conversion. 
Adafruit NeoPixel and NeoPixelBus require this mode because they write into library-owned pixel buffers; Inertia and FastLED adapters can also use it.
- `ReuseDrawBuffer` converts in place, overwriting and reusing the draw-buffer memory for native output. 
This saves the separate native frame, but the HDR draw values are no longer preserved after conversion.
It requires a driver adapter that accepts an external output frame, such as Inertia or FastLED. It is not supported by the Adafruit NeoPixel or NeoPixelBus adapters.
Size compatibility is checked at compile time so the native frame fits in the draw-buffer storage.

The engine converts the completed HDR draw frame before waiting for the frame deadline and driver readiness. It pushes the converted frame after that wait. With `ReuseDrawBuffer`, the draw buffer contains native output after conversion and is cleared before the next draw frame.

For an external-buffer driver, `GetStoppedNativeBuffer()` borrows the engine's native output storage while the engine is stopped; it returns null while running. Fill all `Count * format_t::CHANNEL_COUNT` bytes in native channel order, then call `PushStoppedNativeBuffer()` and check its result. Both operations require exclusive access and no in-flight driver transfer. Use this only with a driver whose `Push()` completes consumption before returning. Do not retain or use the pointer after starting or destroying the engine. With `ReuseDrawBuffer`, borrowing overwrites the HDR drawing data; a subsequent engine start initializes the buffer normally. These concrete-engine methods do not change the driver or drawer interfaces.

`SetMicrosSource()` optionally installs a no-argument function returning wrapping `uint32_t` microseconds for engine deadlines and drawer timestamps. It returns false while the engine is running; configure it while stopped and keep the function and its dependencies valid for the engine lifetime. Passing `nullptr` restores Arduino `micros()`, the default. The source must be monotonic modulo 32 bits and must be sampled often enough for unsigned elapsed-time arithmetic. TaskScheduler's own clock and delays are unchanged.

## RGBW white extraction

`ColorModel::Output::TemplateRgbw` calculates its Planckian white point once and uses IntegerSignal's accelerated `QFormatUnsigned::Runtime::GetScalarU16` for per-pixel white ratios. Ratios saturate at one when the input reaches/exceeds the white-point component; a zero white-point component contributes a unit ratio. These guards satisfy the runtime routine's input requirements and preserve bounded white extraction. Output bytes follow the selected `ChannelOrder` using compile-time shifts, without static scratch storage. Defining `INTEGER_SIGNAL_DISABLE_ACCELERATION` selects IntegerSignal's division-based fallback.

## Features

- Cooperative scheduling engine based on [TaskScheduler](https://github.com/arkhipenko/TaskScheduler).
- HDR internal color model (15x15x15 bits color) for interpolation and effects from [IntegerSignal](https://github.com/GitMoDu/IntegerSignal).
- Compile-time choice of separate output storage or in-place draw-buffer reuse for HDR-to-native conversion.
- Adapters for external addressable LED drivers.


## Examples

See [`examples/SimpleLight/SimpleLight.ino`](examples/SimpleLight/SimpleLight.ino) for a basic animated LED-strip setup with Adafruit, Inertia, FastLED, or NeoPixelBus adapters and compile-time conversion-mode selection.

See [`examples/ColorModels`](examples/ColorModels/README.md) for a configurable 15-pixel RGB/RGBW showcase cycling through IntegerSignal HSV, Oklch, relative/pastel saturation, Evenlab, and Evenlch with optional Serial model labels.

