# Funduino firmware specification

Derived from the saved Enterprise Architect SysML model in [Funduino.qea](specs/model/Funduino.qea). The model governs the requirements, behavior, and interfaces.

## LED chase

The Developer starts and stops the chase with successive presses of X on the presentation remote. Its modeled raw IR value is `0xBF40FF00` (remote `{2319DB7C-A786-489a-9F6E-E0A1B3F5CB43}`). The LED Blinker use case `{0BE347B8-8476-48f6-B7DC-8F315C306C77}` and activity `{B3D99CB3-0EED-4070-87D3-7B8AC54BB495}` realize LED Lauflicht `{D68793F7-4603-464d-8747-AC73BAEF25D2}`. The chase lights one LED at a time for 1 s `{175DFE6A-3DAC-49bb-9B32-D899220C8522}`, then leaves all LEDs off for 0.5 s `{691C0A29-2193-4279-B423-F4E5F45EC2A1}`. Alternating colors trace to `{B5437490-AA0E-49ae-BCB1-4077A0EDE57F}`.

The activity is allocated to LED Lauflicht Komponente `{37F33EDD-6C98-4c1a-ABF2-1099A43DEE81}`. Its input is allocated to the IR receiver on D2 `{B5D8D36D-4B43-4e60-B64F-02B2F13235F0}`. The firmware cycles red, yellow, green, starts at red, and switches the active LED off when stopped. The firmware uses active-high outputs. LED polarity and start color are implementation assumptions because the model does not specify either.

| Output | Nano pin | Logical allocation | Physical connector |
| --- | --- | --- | --- |
| Red | D12 | `{256B3830-0D50-4849-827C-DC47D154471F}` | `{C24D00A1-ABBA-4461-9006-E68686842CA0}` |
| Yellow | D11 | `{C9EEDB73-1D99-4281-A8C7-6D86B6651180}` | `{AB886E7C-74BC-4a42-AD7A-763A26505AD0}` |
| Green | D10 | `{DDAD8E84-498E-4ce9-A5EE-7DD746C77C03}` | `{F193DD40-2F7E-4ceb-8250-37EAF0FF87A4}` |

## Sensor interaction

The Developer use cases Sensorwerte anzeigen `{4554C280-75F8-4993-9662-8146D8359223}` and Werte von außen verändern und Veränderung beobachten `{554B6272-F05D-4379-B6BE-6AECC3CCCA08}` trace to requirements for measuring, displaying, organizing readings, and handling user input `{9B722FED-E246-4f3b-AEF5-3A61CF4182D9}`, `{71603DB8-B01A-43e9-8CF9-B459E7A14EC0}`, `{C5DE90DD-C1CB-4544-AD2F-FB52C035BC0F}`, `{2E52558D-A1D0-4bd4-BCEE-C631B32B41E5}`, and `{7A70C6BE-664D-443c-91D8-94C139596673}`.

Interagieren `{B6EA93CC-C7AB-44f7-A2CB-0B9CA74CA46F}` is allocated to Sensor Werte lesen und darstellen `{3E9A9D66-B099-4ae4-9F8F-BE0EAE521DDE}`. The activity starts reading, scaling, and displaying sensor values immediately when invoked from the menu. A press of D9 ends the sensor activity. Readings are labeled. The monochrome display shows arrows for unchanged, rising, and falling scaled values, and hexadecimal values for discrete inputs `{9593559A-2494-43e4-A464-B291AAD3AEFF}`. The firmware uses separate update intervals for the continuous sensors and logs changes for discrete inputs.

| Interface | Nano pin or address | Model trace |
| --- | --- | --- |
| Active-high D9 stop button with external pull-down | D9 | `{FB06EB89-7AE8-43a4-928D-C3CD80F6B925}` |
| IR receiver | D2 | `{D3AE155B-0F3D-4a49-9FA5-29DEDE9EC622}` |
| SR602 PIR | D8 | `{BD065C3D-88FF-4fdc-BAF7-5B68E75235AD}` |
| HC-SR04 | D6 trigger, D5 echo | `{A26714EC-AADA-4c42-80DA-9E2D01CD7478}`, `{E0D1FF71-1CEC-49d7-83A9-5F87DEAD1280}` |
| DHT11 humidity | A3 | `{5E605AFC-4AF3-441b-AC5D-60CE2F2ECC52}` |
| Potentiometer | A6 | `{5B9FC425-C5F9-4dfb-95CD-3AA99036E5F4}` |
| LDR | A7 | `{19B90E7D-374B-47ff-BE54-5E0B182138D0}` |
| SSD1306 OLED, 128 × 64 | A4 SDA, A5 SCL, 0x3C | `{C3E757C5-DCD8-4260-B0C8-889261523346}` |
| MPU6050 | A4 SDA, A5 SCL, 0x68 | `{B1FE8180-2ABB-4807-9684-FCB9D41D06F4}` |

## FunduinoAI display menu

The menu requirement `{D018B3D8-34E5-47fd-8F8C-2D587AB72854}` is allocated to Das Menu bedienen `{FB7D9A2D-DEDE-441c-A45F-F705188D138F}`. The Menusteuerung activity `{6B4E2C1B-72D2-4db9-9B17-3E401BB8EC3F}` is allocated to Das Menu Steuern `{9BEFD1E7-75D3-4ebc-B81F-A8D36F22A0E3}`. The menu requirement contains Messen und anzeigen and LED Lauflicht through nesting connectors `{96320989-D45E-419d-91E3-5A864D523A41}` and `{F9663781-A5CA-4d3e-A21A-3354BD0DC69C}`.

At startup the menu plays a welcome melody `{F1BEE574-09F7-45d3-94AA-CF4F544B2463}` on the D7 piezo speaker `{E2C16B2A-FD85-429a-B0B9-A776F5674F92}`, then shows **FunduinoAI** `{CA7458F1-DD77-495e-8C12-68D336D47AA2}`. Right `{4F419CF3-DC9A-4557-8F4E-12FE7B16F6F4}` opens and advances through the sensor pages and Left `{924C3ACD-5B3A-4cc6-8C4A-A2002A588D94}` steps back toward the home page. The menu repeats this loop continuously. The remote `{2319DB7C-A786-489a-9F6E-E0A1B3F5CB43}` defines Left as `0xBB44FF00` and Right as `0xBC43FF00`. Tasten_in `{AEACBF57-83E0-4d0b-8E1F-52A9AF531536}` is allocated to IR_value on D2 via `{06F144D3-04EF-40e9-93E9-589BBE631C96}`. Display_out `{1196EDA3-4115-440c-A6A3-ACE94A8795EA}` is allocated to the OLED clock on A5 and data on A4 via `{B36C9561-E183-4320-95FA-076C18725B1C}` and `{6994CCE9-0BF9-4f26-BCEF-49D4A7EC2982}`.

The menu click note `{B253982D-F55E-444c-AA05-2BD82FA3FDCF}` calls for audible feedback. The firmware plays a 40 ms, 1 kHz beep on each accepted Left or Right page change. The Piepser port `{D3D7A5BB-32FA-4905-B064-81FE232B0A94}` is allocated to the D7 piezo via `{6FDC0679-BBF0-4730-B1C2-7F23758E8729}`. On the Nano, IR reception uses Timer1 and the piezo uses Timer2.

The sensor-page action `{B2CC07A0-2785-47ed-9AD2-FC9805EF4FCF}` uses Sensorwerte anzeigen through `{99FAF744-030B-47d6-8BDA-EA0A424E63B9}`. The firmware presents one value per page in the existing display order of IR, humidity, light, potentiometer, PIR, distance, and MPU6050 X, Y, and Z acceleration. Each page shows a heading, the current value with its unit or hexadecimal code, and either a history chart or an event list. Right advances one page and Left moves back one page. The home page and the last sensor page are the ends of the sequence.

Entering the first sensor page starts Interagieren immediately. Light, potentiometer and MPU6050 readings update every 50 ms. The HC-SR04 is triggered every 100 ms and the DHT11 is read every 2.1 s. Each continuous chart shows up to eight samples in chronological order using its sensor's range. The IR page lists the last four decoded key presses, excluding repeat frames. The PIR page lists up to four states, starting with the initial state and adding a row on each detected change. Both event lists show hexadecimal values in chronological order. D9 freezes the readings, charts and event lists across all pages. Returning home and opening the sensor pages again starts a new session.

## Model interpretation

- The Interagieren stop event note says “der Knopf ist ein x”. The explicit sensor input allocation leads to the wired D9 button and the chase input allocation leads to the IR receiver. Clarify the event notes in EA if they are intended to denote the remote X button.
- The Interagieren activity shows a repeat path and a press-to-stop path without explicit guards or interrupt regions. Firmware accepts D9 while readings are active. The Interagieren Pause action `{FA3BEBC6-7C75-4d1f-AD05-47D211291D87}` is unconnected.
- The WS2812B ring on D4 and servo on D3 have wiring connectors and no behavior allocation in the current model. The welcome melody uses three ascending notes. The model specifies the melody action and leaves the notes and timing to the implementation.
- Traceability is based on saved EA elements, connectors, and diagram membership. The activity diagrams were interpreted from their stored flows without EA simulation or validation.

## Build target

Classic Arduino Nano (ATmega328P), FQBN `arduino:avr:nano:cpu=atmega328`. The sketch is in `src/`. It uses Arduino AVR Wire, Adafruit SSD1306 with Adafruit GFX, and IRremote 4.x.
