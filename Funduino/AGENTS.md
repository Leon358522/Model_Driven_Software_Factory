# Codex Project Instructions — Arduino Nano

## Purpose
Develop, build, deploy, and verify firmware for a **classic Arduino Nano (ATmega328P)** connected by USB to the local development computer. Use `arduino-cli` for repeatable command-line operations.

## Source of truth
- The Enterprise Architect SysML model under `specs/` is the authoritative source for system requirements, behavior, architecture, and interfaces.
- `PROJECT.md` and generated code are derived artifacts. Preserve traceability to EA element GUIDs where available.
- Do not invent missing system requirements. Report ambiguity and request a model update for system-level decisions.
- Never modify the EA project file during firmware development or deployment.
- Do not assume a direct database read has interpreted every SysML construct correctly; report unsupported constructs.

## Hardware assumptions and discovery
- Default target is **Arduino Nano, ATmega328P**, not Nano Every, Nano 33, ESP32-based Nano, or another variant.
- Never assume the exact board, processor variant, USB port, or host OS from the project name alone. Check the connected hardware and any project configuration.
- The classic Nano may use either the current or old bootloader. Do not guess the bootloader when a reliable project setting or board identification is available.
- The computer may run Linux, WSL, macOS, or Windows. In WSL, USB serial passthrough must already be configured; do not assume `/dev/ttyUSB0` exists.

## Toolchain
1. Check `arduino-cli version` and `arduino-cli core list`.
2. If the AVR platform is missing, request permission before installing it with `arduino-cli core install arduino:avr`.
3. Inspect ports with `arduino-cli board list` and, where useful, `arduino-cli board list --format json`.
4. Confirm a single intended target. If multiple boards or ambiguous ports are present, ask which port to use.
5. Use the project-specified FQBN if available. For a classic Nano, candidate FQBNs are:
   - `arduino:avr:nano:cpu=atmega328`
   - `arduino:avr:nano:cpu=atmega328old`
6. Store confirmed target settings in a project configuration or explicit build/deploy script, not in a guessed global default.

## Firmware workflow
1. Read `PROJECT.md`, applicable model-derived specifications, and existing source files before editing.
2. Implement only the requested behavior, keeping pin assignments, timing, serial baud rates, and external library requirements explicit.
3. Never change hardware pin assignments without checking the specification.
4. Run available static checks and tests before compiling.
5. Compile first, without uploading:
   `arduino-cli compile --fqbn <CONFIRMED_FQBN> <SKETCH_DIRECTORY>`
6. Resolve compiler errors and repeat compilation until successful.
7. Before deployment, recheck the port and board identity. Ensure no Serial Monitor or other process holds the port open.
8. Upload only after target confirmation and a successful build:
   `arduino-cli upload -p <CONFIRMED_PORT> --fqbn <CONFIRMED_FQBN> <SKETCH_DIRECTORY>`
9. If upload fails, inspect permissions, USB passthrough, port changes, cable, and bootloader variant. Never repeatedly flash different ports or processor settings without evidence.
10. Perform a post-upload verification appropriate to the project (for example, a documented serial startup message, a non-destructive functional test, or an expected status LED behavior). A successful upload command alone is not proof of correct functionality.

## Deployment permissions and safety
- Building and non-destructive device discovery may run automatically when the environment permits.
- **Ask for explicit user approval before the first firmware upload in a session**, unless the user has already clearly authorized unattended deployment for this exact target and workflow.
- Do not bypass host permissions, sandbox restrictions, or USB access controls.
- Do not erase EEPROM, change fuses, burn a bootloader, or perform destructive recovery without separate explicit authorization.
- Do not upload firmware to an unidentified board.
- Treat firmware as potentially capable of controlling physical outputs. If connected actuators, lasers, heaters, motors, or other hazardous devices are present, identify safe startup states and request confirmation before activating them.
- Never claim deployment succeeded without an actual successful upload result; distinguish compilation, upload, and functional verification.

## Deployment after model changes

- When the user says that the model has changed, reread the current EA model with the project skill `sysml-analyzer` and bring the firmware into sync with the modeled behavior. Compile and deploy even when the model change requires no firmware edits.
- The user authorizes these uploads across sessions for the confirmed classic Arduino Nano (ATmega328P), FQBN `arduino:avr:nano:cpu=atmega328`, on the FTDI USB serial adapter with VID/PID `0403:6001` and USB serial number `A5069RR4A`. Resolve its current COM or device port on each run. If the intended target cannot be confirmed, ask before uploading.
- Upload only after a successful build. Verify the written flash against the built firmware. Report flash verification and any functional hardware test separately.

## Example commands (replace placeholders with confirmed values)
```bash
arduino-cli board list
arduino-cli core list
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 ./firmware
arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:nano:cpu=atmega328 ./firmware
```
These examples do not authorize using `/dev/ttyUSB0` or the displayed FQBN without checking the actual device.

## Reporting
After each deployment attempt, report:
- source revision or commit (if available)
- selected board and FQBN
- selected USB port
- compilation result
- upload result
- verification performed and outcome
- unresolved problems or required user actions

## CI/CD boundary
A remote CI runner usually cannot access a Nano attached to the developer's computer. Use CI for compilation and tests. Deploy only from a deliberately configured local runner/agent with USB access and explicit authorization. Never assume a Git merge alone grants access to the local USB device.
