# ESP32 Light Automation

Two-channel light control using an ESP32 DevKit, ESP RainMaker, a digital sound sensor, physical switches, and a relay module.

## Features

- Control two relays from the ESP RainMaker phone app.
- Toggle Light 1 with a double clap detected by the sound sensor.
- Control lights using two physical inputs.
- Store relay states in EEPROM.
- Provision Wi-Fi over Bluetooth Low Energy and reconnect after Wi-Fi loss.
- Optional Google Home / Google Assistant account linking through the ESP RainMaker integration, where available for your RainMaker account and region.

## Repository contents

- [Firmware](firmware/rain_maker_orginal_1a/rain_maker_orginal_1a.ino)
- [Wiring and operation guide](docs/wiring-and-setup.md)
- [Working diagram and prototype photos](docs/working-diagram.md)

## Quick start

1. Open the firmware sketch in Arduino IDE and select your ESP32 DevKit board.
2. Install the Arduino libraries listed in the [setup guide](docs/wiring-and-setup.md).
3. Set a unique BLE provisioning proof of possession (POP) in the sketch before flashing. Do not reuse the example value.
4. Connect only the low-voltage circuit first and verify each relay channel without a mains load.
5. Provision with the ESP RainMaker phone app, then test app, switch, and double-clap control.

> The sketch contains mains relay outputs. The diagram documents the control side; mains wiring must be enclosed, fused, and installed by a qualified person. Never handle exposed mains wiring while powered.

## Notes

The uploaded sketch enables **two** relay channels (`TOTAL_RELAYS = 2`) although it has arrays defined for up to eight. Relay GPIOs in use are GPIO 25 and 26. The sound input is GPIO 27. The photo appears to show a four-channel relay board, but the sketch only operates its first two channels.
