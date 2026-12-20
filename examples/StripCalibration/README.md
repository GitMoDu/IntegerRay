# StripCalibration

An Arduino Micro example for observing an LED strip with a YL-64 / TCS3200 color sensor. It can display white at a selected gain, report sensor channel measurements, and wait for a stable reading before mirroring the measured RGB ratio on the strip.

## Wiring

Default pin assignments in `StripCalibration.ino`:

| Signal | Arduino Micro pin |
| --- | ---: |
| Strip data | 9 |
| TCS3200 S0 | 2 |
| TCS3200 S1 | 3 |
| TCS3200 S2 | 4 |
| TCS3200 S3 | 5 |
| TCS3200 OUT | 6 |

Connect sensor ground and strip ground to the Arduino ground. Connect the module's OE input to ground to enable its output. The reader selects the TCS3200 2% output-frequency scale. Check the module's supply and output-voltage requirements before connecting it to the Micro; do not apply a 5 V signal to a non-5-V-tolerant board.

Use a separate, adequately rated supply for the strip. Keep the sensor at a fixed distance and angle, shield it from ambient light, and avoid staring directly at high-brightness LEDs. Adjust the pins and `LedCount` for the test setup.

## Adapter selection

`StripCalibration.ino` enables `STRIP_CALIBRATION_INERTIA_RGBW` by default. Comment that option and enable exactly one of:

- `STRIP_CALIBRATION_INERTIA_RGBW`
- `STRIP_CALIBRATION_INERTIA_RGB`
- `STRIP_CALIBRATION_ADAFRUIT_RGBW`
- `STRIP_CALIBRATION_ADAFRUIT_RGB`

The Adafruit choices require the Adafruit NeoPixel library. For RGBW modes, `StripWhiteKelvin` selects the converter's compile-time white point; it defaults to the named 4500 K neutral-white preset.

## Serial commands

Open Serial Monitor at 115200 baud and send one command per line:

- `white [gain]` or `w [gain]` — display white; gain is optional and ranges from 0–100% (default 100%). In RGBW mode, the test color matches `StripWhiteKelvin` so the converter drives the W channel.
- `sample` or `s` — print one sensor reading without changing the strip output.
- `auto [gain]` or `a [gain]` — display white at the optional gain, wait for five consecutive readings whose RGB ratios and clear-channel intensity are stable, print the reading, then mirror the normalized RGB ratio on the strip.
- `off` — stop automatic capture and turn the strip off.
- `?` — print command help.

The report includes average high-pulse width and derived frequency for red, green, blue, and clear filters, plus normalized RGB ratios in permille. The frequency calculation assumes the TCS3200's nominal 50% output duty cycle.

## Measurement limits

The TCS3200 is a filtered RGB light sensor, not a calibrated colorimeter. Its channel responses, module tolerances, optics, output scaling, and ambient light affect the reported ratios. The sketch intentionally does not convert those values into a Kelvin CCT claim. Use the readings to compare strips in a repeatable fixture; determining calibrated CCT requires a reference source and calibration for the particular sensor/module and optical setup.
