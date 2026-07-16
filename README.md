 ESP-Controller

Multi-system environmental controller framework for ESP32.

## Build Targets

- **Greenhouse**: `-DSYSTEM_GREENHOUSE` (irrigation, misting, climate)
- **Aquarium**: `-DSYSTEM_AQUARIUM` (water quality, dosing, circulation)

## Project Structure

- `lib/CoreFramework/` — reusable across all systems
- `lib/GreenhouseModule/` — greenhouse-specific sensors, health, output
- `lib/AquariumModule/` — aquarium-specific sensors, health, output
- `src/main.cpp` — system-agnostic entry point

## Building

```bash
pio run -e greenhouse
pio run -e aquarium
```