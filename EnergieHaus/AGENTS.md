# Repository Guidelines

## Source of truth

The saved Enterprise Architect SysML model at `specs/model/EnergieHaus.qea` governs EnergieHaus requirements, behavior, and wiring. `PROJECT.md` describes the derived specification, and `src/src.ino` is the Arduino sketch. Preserve EA element GUIDs in implementation comments and documentation. Read the saved model without changing it. Use `ea-model-to-software` and its activity review to trace changes. Ask about material model conflicts while continuing independent work.

## Build and verification

Build for the Keyestudio ESP32 PLUS Development Board (KS5016), ESP32-WROOM-32, with FQBN `esp32:esp32:esp32:PartitionScheme=min_spiffs,UploadSpeed=115200`. Use Arduino CLI with the Espressif ESP32 core and the libraries listed in `PROJECT.md`.

```sh
arduino-cli version
arduino-cli core list
python3 tools/build.py --build-path /tmp/EnergieHaus-build
arduino-cli board list
```

Use the Windows Arduino CLI and a Windows-side build directory when working from WSL with a Windows COM port. Use consistent two-space indentation and keep hardware pins, addresses, timings, and units explicit.

## Model updates and deployment

When the user says to update the model or that the model has changed, read the current saved EA model, implement its changes in firmware, and compile and deploy to the confirmed EnergieHaus ESP32. The user authorizes these deployments across sessions without a firmware backup or a separate upload confirmation. This authorization applies to the EnergieHaus board whose ESP32 MAC was verified as `F0:08:D1:5D:2E:B0` through its CH340 USB adapter (`1A86:7523`, Windows device instance `USB\VID_1A86&PID_7523\5&2216E152&0&6`). Resolve its current port each time. Confirm the target before uploading and ask if its identity remains ambiguous.

Upload the successful build with Arduino CLI and verify written flash. Exercise the available hardware checks and report the target, port, build, upload, and functional verification separately. Apply any modeled deployment procedure when present. Keep actuators with unspecified behavior inactive and obtain separate authorization for destructive recovery or activation of hazardous equipment. CI can compile the sketch. USB deployment runs from the local host.
