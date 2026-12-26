# Optical engine transmission tests

Compile and upload `OpticalEngineTests.ino` to an Arduino Mega, then open Serial Monitor at 115200 baud. `PASS` means the checks completed. No strip is required.

The fake engine records native frames while the sender is compared cell by cell with the existing drawer for all supported lane counts, including timestamp wrap, handover, payload and final black. The tests cover RGB and RGBW layouts, gaps, no redundant push on unchanged frames, cancellation, invalid levels, timing overrun, unavailable engine and failed transport. These deterministic checks do not validate physical strip timings or a phone camera.
