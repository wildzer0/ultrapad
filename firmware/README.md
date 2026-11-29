# Firmware del Macropad

C++17 su Pico SDK 2.x (RP2040), TinyUSB, LVGL 9 e littlefs. Nessuna dipendenza da Arduino.

```bash
export PICO_SDK_PATH=~/pico-sdk
git submodule update --init
cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j     # build/macropad.uf2
cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test
```

La guida completa (architettura, "dove tocco per…", test) è in [`docs/firmware.md`](../docs/firmware.md). Le prove da fare con la scheda sono in [`docs/test-hardware.md`](../docs/test-hardware.md).
