# ColorModels

An IntegerSignal color-model showcase using the same 15-pixel RGB/RGBW strip size as SimpleLight. Install IntegerRay, a current IntegerSignal with Evenlab support, TaskScheduler, and Adafruit NeoPixel, then open `ColorModels.ino` in Arduino IDE.

## Configuration

- Set `LedCount` and `LedPin` in the sketch (defaults: 15 pixels, data pin 2).
- Set `COLORMODELS_RGBW` to `0` for WS2812B GRB or `1` for SK6812 GRBW (default). Adjust the driver channel order and NeoPixel format together for other strip layouts.
- For RGBW, set `StripWhiteKelvin` to the white LED's approximate color temperature; the default is 4500 K. `TemplateRgbw` uses it to distribute color between RGB and white.
- Set `CycleDurationMicros` in `ColorModelAnimator.h` to control both the hue rotation and model duration. Each model gets one full rotation; the default is 2 seconds.
- `Chroma` sets OKLCH's absolute chroma; `EvenChroma` independently sets Evenlab and Evenlch chroma (default 0.2).
- Open Serial at 115200 baud to see the active model. Serial is optional; the strip runs without a connected host.

Use an appropriate external strip supply, shared ground, recommended resistor/capacitor, and a logic-level shifter when needed. Start with the conservative defaults before increasing brightness.

## What to observe

The whole strip displays an evenly spaced, rotating hue wheel, cycling through:

1. **HSV**: `ColorHsv`, with constant saturation/value. Fast and familiar, but equal value does not mean equal perceived lightness.
2. **Oklch**: `ColorOklch`, with constant lightness and absolute chroma.
3. **Oklch relative saturation**: `ColorOklchRelative`, approaching the RGB gamut boundary independently for each hue. Equal saturation does not mean equal chroma.
4. **Oklch pastel saturation**: `ColorOklchPastel`, using a conservative hue-independent chroma bound for softer colors. These two saturation variants are not HSLuv/HPLuv.
5. **Evenlab**: `ColorEvenlab`, tracing a circle directly in signed Cartesian a/b coordinates at constant lightness. The raw circle angle is not corrected Evenlch hue.
6. **Evenlch**: `ColorEvenlch`, with constant lightness/chroma and corrected perceptual hue.

Unsigned fractional components use UQ0.15 (one = 32768); Evenlab a/b use signed Q0.14 (one = 16384). Hue is a modular 16-bit turn: 0 through 65535, wrapping at 65536. The spatial wheel uses that full turn without duplicating its endpoint.

HSV value and perceptual lightness are different quantities. The HSV value is reduced separately; this is a visual model demonstration, not a photometrically matched comparison. The same numeric hue or chroma is not necessarily the same color across models. Perceptual conversions produce linear-light RGB and clamp out-of-gamut channels; LED spectra and calibration affect the observed result. RGBW uses temperature-aware white distribution, not a separate white-channel animation.

Perceptual conversions, especially relative saturation and Evenlch, can be slow on small AVR boards. The 100 Hz update period is a target, not a guarantee. A faster board is recommended for smooth comparison.
