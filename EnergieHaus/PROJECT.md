# EnergieHaus firmware specification

Derived from the saved Enterprise Architect SysML model in [EnergieHaus.qea](specs/model/EnergieHaus.qea). The model defines the requirements, behavior, and hardware interfaces.

## Build target

The Physical Architecture specifies the **Keyestudio ESP32 PLUS Development Board (KS5016)** with an **Espressif ESP32-WROOM-32** module `{7AC97554-E374-426a-A144-7C3078CAFF86}`. The ESP32 sketch is in `src/`. Use Arduino CLI with the Espressif ESP32 core and FQBN `esp32:esp32:esp32:PartitionScheme=min_spiffs,UploadSpeed=115200`. The sketch uses Wire, Adafruit NeoPixel, the Adafruit DHT sensor library, hd44780, RFID_MFRC522v2, ESPAsyncWebServer, Async TCP from ESP32Async, and Sqlite3Esp32.

## Physical interfaces

| Module | Modeled ESP32 connection | Model connector |
| --- | --- | --- |
| RGB_SK6812_X4, four individually addressable RGB LEDs, GRB at 800 kHz | GPIO26 | `{3932F9B2-1C77-4c04-B108-E1F8E00CFBA2}` |
| Left and right buttons | Left GPIO16, right GPIO27 | `{3AD9E902-C774-421c-8971-AC92FDADAE67}` |
| Passive buzzer | GPIO25 | `{ABD4EE25-1CE3-43d6-8A6B-0BADD85D6256}` |
| I2C1602 LCD | SDA GPIO21, SCL GPIO22, 0x27 | `{DF649D28-FEAC-44a8-BE4F-53DF20867067}` |
| RFID module (MFRC522) | SDA GPIO21, SCL GPIO22, 0x28 | `{195F5082-FBE3-44b6-9C5A-98C43766A934}` |
| MQ2 gas sensor, digital output | GPIO23 | `{FB47D203-D565-4cc9-A5C8-6D61F4C4D6B4}` |
| Steam sensor, analog water and rain detection | GPIO34 | `{8E1E2718-DC85-4435-825B-5D224A7F1B25}` |
| XHT11 temperature and humidity sensor | GPIO17 | `{7C4B27C2-468F-4b3d-9147-83F0296A8BF3}` |
| PIR motion sensor | GPIO14 | `{22FBD138-3660-43d2-8360-867D78AD71E8}` |
| Yellow LED module | GPIO12 | `{42DE0AD2-57AE-466c-83D4-8485179E8586}` |
| Fan 130 Motor | IN+ GPIO19, IN− GPIO18 | `{34B7F345-EC7E-4c9c-8422-AE018C3F7827}` |
| Window servo | GPIO5 | `{72966322-3954-4ddf-BB71-A4092A66588A}` |
| Door servo | GPIO13 | `{F6EC04A4-45B0-417e-A703-E9BFA11DA4E3}` |

## LED chase

The LED Blinker use case `{0BE347B8-8476-48f6-B7DC-8F315C306C77}` and activity `{B3D99CB3-0EED-4070-87D3-7B8AC54BB495}` trace to the LED Lauflicht requirement `{D68793F7-4603-464d-8747-AC73BAEF25D2}`. The activity starts automatically at power-on `{6C7DE876-FD58-43a2-8DA8-E2132F0A63F3}`, lights one LED at a time for 1 s `{175DFE6A-3DAC-49bb-9B32-D899220C8522}`, and leaves all LEDs off for 0.5 s between LEDs `{691C0A29-2193-4279-B423-F4E5F45EC2A1}`. It repeats across four SK6812 LEDs `{BEEF154A-EC95-4ab6-AD55-12F18E08C266}` with alternating colors `{B5437490-AA0E-49ae-BCB1-4077A0EDE57F}`.

## Sensor interaction

The Sensorwerte anzeigen use case `{4554C280-75F8-4993-9662-8146D8359223}` and the Interagieren activity `{B6EA93CC-C7AB-44f7-A2CB-0B9CA74CA46F}` describe a loop that reads, scales, and displays sensor values. The Sensorwerte port `{FDC98123-7D7E-4fbc-A8B6-9AF48DB8F53B}` is allocated to the MQ2, RFID, steam, XHT11, and PIR modules. The display port is allocated to the I2C1602 LCD `{26D1B990-EDE6-41be-81D1-E43DD898F7A0}`.

The display action `{9593559A-2494-43e4-A464-B291AAD3AEFF}` calls for one screen per value with a heading, current reading, and history. For monochrome displays it specifies trend arrows for continuous readings and chronological hexadecimal lists for discrete values. Continuous values update at the sensor's rate. The firmware displays MQ2, steam, temperature, humidity, PIR, and RFID in that order. The LCD uses its first row for the title and trend arrow, and its second row for a value with a history chart or a scrolling hexadecimal event history. The saved activity repeats while the sensor menu is open.

## Display menu

Menusteuerung `{6B4E2C1B-72D2-4db9-9B17-3E401BB8EC3F}` starts directly on the **EnergieHaus** screen `{710CBA9C-3125-444c-AE88-42F4A190B8DF}` `{CA7458F1-DD77-495e-8C12-68D336D47AA2}` and navigates the sensor screens in both directions. Right advances one page and wraps from the IP address page to the start screen `{4C095905-094B-4729-B046-B917ADE49D4F}`. Left moves back one page and wraps from the start screen to the IP address page `{7922C4FD-FF8B-4e72-BD46-3C0FCEA85CC3}`. The Menuinhalte activity `{D4445C5C-713A-4447-969F-EF7659F9CA07}` defines separate menu items for the sensor values. The menu input is allocated to the two-button module `{F8837599-CF85-4b2a-924D-412E145C9BE9}`, the display output to the LCD `{B78148B3-F773-43ba-B0E4-F72C16A1F6FD}`, and the Piepser port to the passive buzzer `{F1EE5060-A220-4acb-8E64-B38720DFAE00}`. The menu starts and navigates silently.

## Window control

Use case Fenster öffnen `{ECE02E05-BA23-4a88-9C5A-0B5E772881CD}` owns the activity Öffne Fenster `{611EF588-3259-4ba9-AA74-A083E1A6971E}`. The activity reads the specified RFID UID `{B1D45D3B-1AA4-40c2-8C68-5E96F195D44D}`, opens the window `{E1A8709E-4C0C-44b5-8D06-AABABCF33B0A}`, waits 3 s `{43E0374E-1273-43e8-AF8E-31F7AFF22D7A}`, and closes it `{DB3B0BC6-4F52-40e0-B6E4-545605EB9835}`. The activity is allocated to the window-control part {D1E9160E-80E3-452d-AA93-D50061CD2E09} via {EF44B6FA-4AF4-4f09-9A14-6301025F7115}. Its ID Lesen port is allocated to the RFID module {5345B668-2727-4feb-B6C9-68771B468597}. Its Fensteraktor port is allocated to the window servo {C6CA1CD1-56F8-4edf-ADB2-FEF33438E32F} on GPIO5. The reader polls on every menu page, including the start screen. Only the exact modeled UID starts a cycle. The controller leaves the servo idle at startup and ignores new triggers while a cycle is in progress. For the first test it uses 1000 µs as closed and 1083 µs as open (approximately 15° of travel) at 50 Hz, based on the [KS5009 window example](https://docs.keyestudio.com/projects/KS5009/en/latest/docs/Arduino/arduino.html). After issuing the close command it releases the servo after 500 ms.

## Web dashboard

The Webseite activity `{74086C6B-0DDD-4627-9475-8B8750F230F3}` runs on the ESP32. ESPAsyncWebServer serves the dashboard at `/` and a paginated SQLite history at `/api/history`. The ESP32 records 4 samples/s `{39BF196D-58D9-4fb0-A9C8-75D603F35C26}`. Each row stores a timestamp in milliseconds since boot, digital MQ2 and PIR values, rain level, the latest available XHT11 temperature and humidity, and the last RFID UID. The XHT11 cache updates at its own sampling interval.

SQLite retains the most recent ten minutes (up to 2,400 records) in RAM. The database starts empty after restart. The IP address page follows the RFID page and shows the IPv4 address assigned by WLAN or the disconnected state `{56038032-1725-46aa-B341-AA09B3EE58E8}`. E-mail delivery is deferred per the user's decision.

Build with `python3 tools/build.py --build-path /tmp/EnergieHaus-build`. Install the Arduino libraries listed above first (registry names `ESP Async WebServer`, `Async TCP` and `Sqlite3Esp32`). The script reads the saved model's WLAN settings into a temporary private include directory and adds the compatibility header needed by Sqlite3Esp32 with the ESP32 core. For the Windows CLI from WSL, pass its path with `--arduino-cli` and choose a build directory on the Windows filesystem. Use `--async-tcp` to select the ESP32Async library explicitly if another copy is installed.

## Model interpretation

- GPIO23 reads the digital MQ2 output. The analog output is unconnected in the physical architecture.
- The LCD and RFID addresses agree with the I²C scan and the Keyestudio KS5009 examples.
- The updated LED activity links its initial node directly to the first LED action. The saved repository still contains connectors to the earlier button events, which are outside the updated diagram placements.
- The yellow LED, fan, and door servo have physical wiring connections. The model leaves their behavior unspecified.
