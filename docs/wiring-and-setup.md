![ESP32 prototype with sound sensor and relay module](images/prototype-exterior.jpg)

![Inside the prototype enclosure showing ESP32 DevKit and relay module](images/prototype-internals.jpg)

[Open the illustrated working diagram](working-diagram.md) · [Open the wiring diagram](working-diagram.svg)

# Wiring and setup

This guide is based on the uploaded sketch and photos. The software actively configures two channels. The photos show a sound sensor, an ESP32 DevKit, and a relay board; they do not make every wire or terminal assignment legible. Confirm labels on your exact boards before connecting power.

## Parts

- ESP32 DevKit module (classic ESP32 target)
- Digital-output sound sensor module with microphone (the sketch reads a digital input)
- Two-channel relay operation (the photo appears to show a four-channel relay board)
- Two physical switch inputs
- Stable USB 5 V supply for the ESP32, and a relay supply matching the relay board specification
- Jumper wires and a suitable insulated enclosure

The project box in the photo is a prototype enclosure. Use a fire-resistant, electrically suitable enclosure for permanent installation.

## Low-voltage connections

| ESP32 pin | Connect to | Notes |
| --- | --- | --- |
| GPIO 25 | Relay channel 1 IN | Light 1; firmware assumes active-low relay inputs |
| GPIO 26 | Relay channel 2 IN | Light 2; firmware assumes active-low relay inputs |
| GPIO 27 | Sound sensor digital output (DO) | Double-clap toggle for Light 1 |
| GPIO 32 | Physical switch input 1 | Switch to GND; firmware uses `INPUT_PULLUP` |
| GPIO 33 | Physical switch input 2 | Switch to GND; firmware uses `INPUT_PULLUP` |
| 3V3 | Sound sensor VCC, if supported by its board | Check the sensor board voltage specification |
| GND | Sound sensor GND and ESP32 ground | Common low-voltage reference |

Relay module power is board-specific. Follow its printed VCC/JD-VCC/GND labels and ratings. Do not power a relay coil from an ESP32 GPIO. If the module requires a separate supply, connect grounds only as required by the module design and preserve any intended isolation.

### Code-specific caveats

- `TOTAL_RELAYS = 2`, so only relay pins 25/26 and switch pins 32/33 are initialized.
- The configured switch array also assigns GPIO 27 to a later, inactive switch entry. It currently does not conflict because that entry is not initialized with two active channels. Do not raise `TOTAL_RELAYS` without first fixing the GPIO map.
- `USE_LATCHED_SWITCH = true` means switch 1 and 2 are treated as maintained (latching) switches: press means ON and release means OFF. For momentary push buttons, set it to `false`; the code will toggle on release.
- `RELAY_ACTIVE_LOW = true` assumes an active-low input relay board. Verify the board logic with no mains load attached.
- EEPROM restoration retains the last saved state. On first use, erased EEPROM may not represent a valid saved state on every board/core version. Initialize or verify startup behavior before connecting loads.
- The sound sensor threshold is adjusted with its potentiometer; the current firmware uses its digital output and does not measure sound level.
- The sketch's POP is set to `CHANGE_THIS_POP`. Replace it with a unique value before flashing and keep it private. The provisioning service name and node name can also be changed.

## Firmware requirements

The sketch includes these Arduino libraries:

- ESP32 Arduino core packages providing `WiFi.h`, `WiFiProv.h`, and `EEPROM.h`
- ESP RainMaker libraries providing `RMaker.h`
- AceButton
- ESPAsyncWebServer
- AsyncTCP
- WebSerial (the sketch comments target v1.4.0 syntax)

Install compatible versions for your ESP32 Arduino core. Open `firmware/rain_maker_orginal_1a/rain_maker_orginal_1a.ino` in Arduino IDE, select your ESP32 DevKit, set the serial port, and upload. The sketch uses GPIO numbers for a classic ESP32 DevKit; verify pin availability if using another ESP32 variant.

WebSerial is started on port 8080. After provisioning, find the ESP32's local IP in Serial Monitor at 115200 baud and browse to `http://<device-ip>:8080` on the same network.

## ESP RainMaker phone app

1. Install the ESP RainMaker app and sign in/create an account.
2. Flash the firmware.
3. Start adding a device in the app and follow Bluetooth provisioning. The sketch advertises service `PROV_LivingRoom` and prints a BLE provisioning QR code to Serial Monitor.
4. Enter the POP configured in the sketch when prompted.
5. The node is named `Bed_Room_Node`; its two switches are `Light 1` and `Light 2`.
6. Test app commands and check that the relay state and app state agree.

The firmware calls RainMaker schedule and time-zone services. The available app features can depend on the RainMaker app/backend version.

## Google Home / Google Assistant

The firmware registers RainMaker switch devices. It does not implement Google Home locally; Google control is provided by RainMaker's cloud voice-assistant integration. With the classic ESP RainMaker setup, Espressif documents account linking in Google Home under **Add (+) → Set up device → Works with Google**, then search for **ESP RainMaker** and link the RainMaker account. The integration and device discovery must be available for the account/region and the devices must already be provisioned in RainMaker. If ESP RainMaker is not listed, check the current RainMaker voice-assistant guidance for your backend/deployment.

References: [ESP RainMaker voice assistant usage guide](https://docs.rainmaker.espressif.com/docs/dev/firmware/fw_usage_guides/voice-assistant-usage/) and [voice assistant integrations](https://rainmaker.espressif.com/docs/features/).

## Working sequence

1. Sound sensor DO changes on a clap; two falling-edge detections inside the 400 ms window toggle Light 1.
2. A physical switch or RainMaker app command changes the requested relay state.
3. The ESP32 drives the corresponding active-low relay input and saves the state to EEPROM.
4. Physical/app changes are reported back to RainMaker; Google Home control, when linked, reaches the same RainMaker switch.
5. The relay contacts switch the external light circuit. The external load circuit is not shown in the low-voltage diagram.

## Electrical safety

The relay board switches potentially lethal mains voltage. The photo shows exposed prototype wiring. Keep mains conductors physically separated from ESP32/sensor wiring, use a properly rated enclosure, strain relief, fusing, and relay contacts rated for the actual load. Have mains installation checked and completed by a qualified electrician. Test all firmware behavior first using a low-voltage load.
