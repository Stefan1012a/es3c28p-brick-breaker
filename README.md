# ES3C28P Brick Breaker

A portrait touchscreen brick-breaker for the LCDWiki/DIYMORE **ES3C28P**. The on-device title is **Neon Breaker**.

![Three lives and a wall of coloured bricks on the ES3C28P game screen](docs/images/breaker-hardware-baseline.png)

## Play

Tap **LET'S PLAY**, then tap the playfield to serve the ball. Drag below the score bar to move the paddle and clear successive waves. Use the top-right button to pause or press **BOOT** to return to the title screen. The board saves your best score in internal flash.

The title screen also has a **SCREEN + TOUCH TEST** with RGB colour bars, live touch coordinates, four touch targets, and frame rate. The game runs offline and uses no SD card.

## Supported hardware

Use the **ES3C28P capacitive-touch** variant with the 2.8-inch 240 × 320 ILI9341V display, FT6336G touch controller, and ESP32-S3 N16R8. Look for **ES3C28P** when identifying the board. The ES3N28P lacks touch and other 2.8-inch ESP32-S3 boards can use different controllers or pin assignments. [LCDWiki board documentation](https://www.lcdwiki.com/2.8inch_ESP32-S3_Display)

| Function | Board connection |
| --- | --- |
| Display SPI | SCK GPIO12, MOSI GPIO11, MISO GPIO13, CS GPIO10, DC GPIO46 |
| Backlight | GPIO45, active high |
| Display reset | Shared with ESP32 EN. The sketch sends a software reset. |
| Touch | SDA GPIO16, SCL GPIO15, reset GPIO18, interrupt GPIO17, I²C address `0x38` |
| BOOT button | GPIO0 |

The display initialization uses the register settings documented in LCDWiki's `ILI9341V_Init.txt`.

## Build and upload

Install Arduino CLI and the ESP32 board core used for this build. The sketch uses the core's SPI, Wire, and Preferences libraries.

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.12 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc" firmware/esp32-neon-breaker
```

Connect the board over USB and run `arduino-cli board list` to find the port. Uploading replaces the application currently installed on the board. Keep a tested recovery image if you plan to restore the factory application. This source tree contains no factory image.

```sh
arduino-cli upload --port YOUR_PORT --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc" firmware/esp32-neon-breaker
```

For Arduino IDE, open `firmware/esp32-neon-breaker/esp32-neon-breaker.ino` and select **ESP32S3 Dev Module**, **16MB Flash**, **OPI PSRAM**, **Hardware CDC and JTAG**, and **USB CDC On Boot: Enabled** under **Tools**.

## Device verification

The original sketch passed all six game-rule checks and ran successfully on the ES3C28P. The display and touch worked on the physical board. The on-board demo averaged **22.1 FPS** over 15 seconds with the serial monitor closed, with no frames over 100 ms. [Recorded device results](docs/hardware-verification.json) · [Title screen capture](docs/images/title-hardware-baseline.png)

## License

The original game code is licensed under [GNU GPL version 3 only](LICENSE). Copyright © 2026 Neon Breaker contributors.

The build uses [Arduino-ESP32 3.3.12](https://github.com/espressif/arduino-esp32/tree/3.3.12). Install the platform separately using the commands above. The platform and its dependencies have their own license terms.
