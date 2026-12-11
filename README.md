# Skylight kid tasks

Small, cheap ESP32 touch screens that show one kid's Skylight chores for today and let them tap to check each one off. Built on Home Assistant and ESPHome, so there is no custom server to run.

```
Skylight cloud  <->  Home Assistant (Skylight integration)  <->  ESPHome display in a kid's room
```

- Home Assistant logs in to Skylight once, through the [Skylight integration](https://github.com/MegaTheLEGEND/skylight_calendar) (HACS, MIT). Your Skylight password never goes onto a display.
- A small template sensor per kid turns their chores into a compact feed.
- Each display is an ESPHome device. Home Assistant pushes changes to it, and a tap calls `todo.update_item` on that kid's chore list, which checks it off in Skylight.

## What it looks like

A Skylight-style chore column for one kid: their avatar with a done count and star total, the Morning / Afternoon / Evening / Chores circles (tap one to hide or show that section), serif section headings, and chore rows that fill with the kid's profile color when they're checked. The round screen shows one chore at a time. When every chore is done, a "Great job" screen shows for a few seconds.

Routines are sorted into Morning, Afternoon and Evening from the time Skylight stores on them. Everything else goes under Chores.

| 7" CrowPanel | Round 1.28" | All done |
|---|---|---|
| ![7 inch](docs/preview-7in.png) | ![round](docs/preview-round.png) | ![all done](docs/preview-7in-all-done.png) |

These images are rendered on a computer from the same screen code the boards run (see `tools/preview/`). Fonts are Nunito and Noto Emoji (both open source). The style is our own Skylight lookalike. No Skylight logos or artwork are used.

It's kept light for the ESP32-S3: flat shapes with no shadows, gradients or animations, and the screen is only rebuilt when the chore list changes.

## Supported boards

| Board | File | Notes |
|---|---|---|
| Elecrow CrowPanel Advance 7.0" (800x480) | `esphome/crowpanel-advance-7.yaml` | Uses ESPHome's built-in `CROWPANEL-ADVANCE-7` display model. Backlight commands are for hardware V1.3 to V1.5. |
| Waveshare ESP32-S3-Touch-LCD-1.28 (round 240x240) | `esphome/waveshare-touch-lcd-1-28.yaml` | Battery header, screen sleeps after 45 s, tap to wake. Buy the **Touch** model: the ESP32-S3-LCD-1.28-B has no touch screen. |

Both configs pass `esphome config` on ESPHome 2026.11.3. Neither has been flashed onto a real board yet.

## Setup

1. **Skylight in Home Assistant.** Install the Skylight integration from HACS and sign in. Each kid gets a `sensor.<frame>_<kid>_chores_today` sensor and a `todo.<frame>_<kid>_chores` list.
2. **Task feed.** Copy `home-assistant/skylight_kid_tasks.yaml` to `/config/packages/`. Make one block per kid, set the source sensor, and restart Home Assistant. Check that `sensor.<kid>_esp_tasks` has a `tasks` attribute starting with `T{"tasks":`.
3. **Display.** In `esphome/`, copy `secrets.example.yaml` to `secrets.yaml` and fill it in. Open the board file and set `kid_name`, `kid_color` (the kid's Skylight profile color), `tasks_sensor` and `todo_entity`. Then build and flash it over USB:
   ```
   pip install esphome
   esphome run esphome/crowpanel-advance-7.yaml
   ```
   Building on a PC or Mac is much faster than on a Raspberry Pi 4 with 2 GB. After the first flash, updates go over Wi-Fi.
4. **Allow actions.** In Home Assistant, go to Settings > Devices & services > ESPHome, open the new device's options, and turn on "Allow the device to perform Home Assistant actions". Without this, taps won't reach Skylight.

## How it works

- `esphome/common/kid-tasks.yaml`: Wi-Fi, the Home Assistant API, the task feed and the toggle action, shared by every board.
- `esphome/common/kid_tasks.h`: parses the feed and draws one big tappable row per task with LVGL. A tap updates the screen right away. Home Assistant then sends back the real state.
- `home-assistant/skylight_kid_tasks.yaml`: the per-kid template sensor.
- `tools/preview/preview.sh`: renders the screens to PNG files on your computer so you can change the design without a board.

Emoji: about 85 common chore emoji are built into the firmware (see the `emoji_font` glyph list in each board file). A chore whose emoji isn't in that list shows its first letter instead. Add more emoji to the list if you need them.

Skylight's API is unofficial and can change. When it does, the fix normally comes through an update to the Skylight integration, and the displays don't need to change.

## License

MIT
