# Mario Kart World: test hardware and overclock

Everything in [mario-kart-world.md](mario-kart-world.md) was measured on one
console with these settings. The clocks and the settings of the
game were read from the console on 26 December 2026.

> [!WARNING]
> These clocks are past the console's own limits and some voltages are changed.
> You use them at your own risk. RAM that is not stable can corrupt the SD card
> and the emuMMC: make a backup first. **Do not copy the voltages blindly**: no
> two chips are the same. Go up in steps and test each one.

## Console

| | |
|---|---|
| Model | Switch OLED, SoC Tegra X1+ (Mariko), 4 GB of RAM |
| Screen | handheld, 1280x720; the console was not tried in its dock |
| Firmware | 23.0.1, on an emuMMC |
| Custom firmware | Atmosphere 1.12.2, started from hekate |
| Overclock tool | [Horizon OC](https://github.com/Horizon-OC/Horizon-OC) 2.6.1 |
| Game | Mario Kart World 1.0.0, title of the runtime only, files on the SD card |
| Power while measuring | plugged in |

The model of the SD card, the maker of the RAM chips and the quality of the SoC
(speedo) were not noted. All three can change what your console manages.

## Clocks used for the game

| | CPU | GPU | RAM |
|---|---|---|---|
| Charging (measured) | 2295 MHz | 1267 MHz | 2133 MHz |
| On battery (set, not measured on its own) | 1963 MHz | 1267 MHz | 2133 MHz |

The logs of the long session show 2295 / 1267 / 2133 to the end.

### The game's profile in Horizon OC

Section of `/config/horizon-oc/config.ini`. In the menu the GPU step is called
1268. Governor `257` means off for both CPU and GPU, so the clocks do not go down
between frames.

```ini
[title ID of Mario Kart World: title_id in games/mario-kart-world/profile.ini, without 0x]
handheld_cpu=1963
handheld_gpu=1268
handheld_mem=2133
handheld_governor=257
handheld_charging_usb_cpu=2295
handheld_charging_usb_gpu=1268
handheld_charging_usb_mem=2133
handheld_charging_usb_governor=257
handheld_charging_official_cpu=2295
handheld_charging_official_gpu=1268
handheld_charging_official_mem=2133
handheld_charging_official_governor=257
```

`uncapped_clocks=1` is on as well. It switches off Horizon OC's own safety caps
for the GPU, on battery too, where this draws more from the battery than those
caps allow. If you play on battery, think about leaving it off and accept a
lower resolution.

## Settings of the overclock itself

What Horizon OC writes into its KIP. They count from the next boot. These are the
ones noted the same day on this console for
[Splatoon Raiders](https://github.com/bl3ff0/Ounce2NX-Splatoon-Raiders); they are
shared by all games.

| Setting | Value |
|---|---|
| RAM max clock | 2133 MHz |
| RAM voltage (VDD2 / VDDQ) | 1175 mV / 600 mV |
| RAM timings | all at their default (0) |
| Step mode | 2 |
| CPU max clock | 2397 MHz (the game uses 2295) |
| CPU boost clock | 1963 MHz |
| CPU max voltage | 1120 mV |
| CPU undervolt, high clocks | 1 |
| CPU undervolt, low clocks | 0 |
| CPU undervolt table | 1683 MHz Tbreak |
| CPU lowest voltage, low / high clocks | 620 mV / 750 mV |
| GPU undervolt table | HiOPT - 15 mV |
| GPU lowest / highest voltage | 610 mV / 850 mV |

Without the CPU undervolt for high clocks set to 1 or more, the CPU stayed at
1963 MHz whatever the profile asked for.

## Settings of the game

In the Ounce2NX app, or `settings.ini` in the game's folder:

```ini
render = 1280x720
dynamic = off
dynamic_floor = 640x360
console_mode = docked
texture_size = 128
ram_compression = on
fourth_core = on
fps_limit = 30
video_capture = on
```

`console_mode = docked` tells the game that the console is docked; it was played
in handheld all the same. `video_capture = on` is needed for the console's own
recordings and takes memory away from the game: `off` was not measured here.

## Recommended clocks, and the lowest that hold up

Measured on 1 January 2027 with the code of this branch, Horizon OC with governor
`257`, plugged in. The Mushroom Cup at 50cc with 24 karts was driven twice up to
its last race, and the clocks changed every 50 seconds or so, so each row saw other
parts of the tracks. Windows of 300 frames, the first race left out:

| CPU / GPU / RAM (MHz) | Frames per second, median | Lowest window | Largest scene, lines (median) |
|---|---|---|---|
| **1963 / 1152 / 2133, recommended** | 29.9 | 28.0 | 620 |
| 1963 / 921 / 2133 | 29.9 | 27.2 | 560 |
| 1785 / 1152 / 2133 | 29.5 | 27.5 | 608 |
| **1785 / 921 / 2133, the lowest that still makes sense** | 29.1 | 26.3 | 562 |
| 1785 / 921 / 1600 | 28.0 | 24.3 | 512 |
| 1581 / 1152 / 2133 | 27.7 | 25.4 | 570 |
| 1963 / 921 / 1600 | 26.9 | 25.5 | 506 |

- **Mario Bros. Circuit, the first race, runs at 30 with every row above.**
- The long roads between the tracks and the city want fast RAM first, then the CPU. No row held
  30 there without a drop.
- A faster GPU buys a sharper picture, not more frames.
- The profile asks for 1268 MHz of GPU; with Horizon OC's newer version the console
  stayed at 1152. Why was not looked into.
- On battery Horizon OC holds the GPU at 768 MHz unless `uncapped_clocks=1` is set.
- Newer versions of Horizon OC keep a game's profile in
  `/config/horizon-oc/profiles/<title ID>.ini`, section `[values]`, with the same
  keys as above.
- At the recommended clocks, **on battery**, 24 karts, 1 January 2027, one window every
  12 seconds: Banana Cup at 100cc (two races and part of the third, 15 minutes) 29.8
  median, 26.8 lowest; Leaf Cup at 150cc (three races and the start of the fourth, 17
  minutes) 29.5 median, 25.4 lowest. The drops are mostly on the long roads between
  two tracks. At most 46 C; 86 to 74% of the battery in the second one.
- Not tried at these clocks: the Flower, Star, Shell and Lightning Cups, sessions
  longer than about 20 minutes. The city at night with 150cc ran at 17 to 28 even
  at 2295 / 1267 / 2133.

Reports from other consoles are welcome in the
[issues](https://github.com/bl3ff0/Ounce2NX-MarioKartWorld/issues): write the
model, the clocks, the track and the frame rate.
