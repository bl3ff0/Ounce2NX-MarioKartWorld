<p align="center">
  <img src="docs/images/mario-kart-world/banner.svg" alt="Ounce2NX: Mario Kart World on a Switch 1" width="100%">
</p>

<p align="center">
  <a href="https://github.com/bl3ff0/Ounce2NX-MarioKartWorld/releases"><img src="https://img.shields.io/github/v/release/bl3ff0/Ounce2NX-MarioKartWorld?include_prereleases&label=pre-release&color=e8242c" alt="Latest pre-release"></a>
  <a href="https://github.com/bl3ff0/Ounce2NX-MarioKartWorld/releases"><img src="https://img.shields.io/github/downloads/bl3ff0/Ounce2NX-MarioKartWorld/total?color=e8242c" alt="Downloads"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-e8242c" alt="MIT license"></a>
  <a href="https://github.com/traumzip/Ounce2NX"><img src="https://img.shields.io/badge/based%20on-traumzip%2FOunce2NX-444" alt="Based on traumzip/Ounce2NX"></a>
</p>

<p align="center">
  <b><a href="https://github.com/bl3ff0/Ounce2NX-MarioKartWorld/releases">Pre-release</a></b> ·
  <a href="docs/mario-kart-world.md">How it runs</a> ·
  <a href="docs/mario-kart-world-hardware.md">Hardware and overclock</a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#credits">Credits</a>
</p>

Ounce2NX runs Switch 2 games natively on a Switch 1, from your own game
dumps. Each game gets its own installable NSP. The game's code runs directly on
the Switch 1; Ounce2NX fills in what the Switch 1 is missing and converts the
game's shaders for its GPU.

> [!NOTE]
> **This is an unofficial version** of
> [traumzip/Ounce2NX](https://github.com/traumzip/Ounce2NX), for **Mario Kart
> World** 1.0.0. It is not finished. Report problems with Mario Kart World
> [here](https://github.com/bl3ff0/Ounce2NX-MarioKartWorld/issues), not there. For Splatoon Raiders see
> [Ounce2NX-Splatoon-Raiders](https://github.com/bl3ff0/Ounce2NX-Splatoon-Raiders);
> for the other games, use the original project.

## Mario Kart World

| | |
|:---:|:---:|
| ![A race with 24 karts](docs/images/mario-kart-world/race.jpg) | ![The city before a race](docs/images/mario-kart-world/city.jpg) |
| A race with 24 karts | The city, in the animation before a race |
| ![Open sea in free roam](docs/images/mario-kart-world/sea.jpg) | ![Lava in free roam](docs/images/mario-kart-world/volcano.jpg) |
| Free roam: the sea | Free roam: the volcano |
| ![The desert in free roam](docs/images/mario-kart-world/desert.jpg) | ![The results after a race](docs/images/mario-kart-world/results.jpg) |
| Free roam: the desert | The results after a race |

*Taken on the console. The number in the corner is the frame rate.*

| | |
|---|---|
| **Frame rate** | overclocked, about 30 in races with 24 karts (29.4 on average over a whole Grand Prix), 27 to 31 in the city by day and 17 to 28 in the city at night with 150cc; about 27 at the console's own clocks |
| **Long sessions** | **20 to 28 and a visibly worse picture** in the first pre-release. Since then 32 minutes in one go: 29.4 on average, no crash |
| **Picture** | 1280x720 output, the scene 832x464 to 1280x720 as the GPU has time. The first pre-release stayed at the smallest size |
| **Game version** | 1.0.0, from your own dump |
| **Tested on** | one Switch OLED with 4 GB of RAM, [overclocked](docs/mario-kart-world-hardware.md) |
| **Not tested** | stock clocks, the first Switch (Erista), a docked console, the Lightning Cup, the last races of the Banana and Leaf Cups, update 1.8.0 on this console |

> [!NOTE]
> The figures above are for the code of the pre-release 0.1.8-mkw.2, measured on
> builds of it between 29 December 2026 and 1 January 2027. The first pre-release
> (0.1.7-mkw.1) has none of the faster shaders, sharper textures and larger scene.

> [!IMPORTANT]
> These results need overclocking. Recommended now: CPU 1963 MHz, GPU 1152 MHz,
> RAM 2133 MHz; CPU 1785 / GPU 921 / RAM 2133 is nearly as smooth and less sharp.
> The older figures were measured at 2295 / 1267 / 2133.
> The settings and the risks are in
> [Hardware and overclock](docs/mario-kart-world-hardware.md). What does not
> work yet: [known problems](docs/mario-kart-world.md#known-problems).

## What is next

1. Find what else fills the memory in long sessions
2. Bring back what the game draws with mesh shaders: rain on the ground, the full grass
3. Check that every track and the city hold 30 frames per second
4. Get there with less overclocking

## Games (work in progress)

- Pokopia
- Mario Tennis Fever
- Fast Fusion
- Donkey Kong Bananza (experimental)
- Mewgenics
- **Mario Kart World** (needs overclocking; the subject of this repository)
- Splatoon Raiders (needs overclocking)

To hide experimental games in the desktop app, turn off **Settings** >
**Show experimental games**.

## What you need

- A Switch 1 on firmware 23.5.0 or newer, with Atmosphère and signature
  patches
- Your own dump of the game: its `exefs` and `romfs` folders, or a `.nup`
  file
- Optional: your own dumps of the game's DLC
- Your console's keys (`prod.keys`)
- A PC with Linux or Windows 10/11, or a Mac with Apple silicon
- An FTP app on the Switch or a card reader, to copy the Ounce2NX app to the
  console the first time
- Optional: a USB cable, for installs and copies
- Optional: `Lossless.dll` from your own copy of Lossless Scaling 3.2.2 or
  3.3, for frame generation in Donkey Kong Bananza and Pokopia

## Getting started

The [pre-release](../../releases) holds the title of the runtime only and its
`game.ini`. **It does not start the game alone**: the game's files and the
shader pack come from your own dump, and there are no desktop programs in it.

1. Build the tools from this repository: [docs/building.md](docs/building.md).
2. Copy `games/local.ini.template` to `games/mario-kart-world/local.ini` and set
   where your dump is.
3. Make the shader pack and copy the game to the SD card:
   [docs/usage.md](docs/usage.md).
4. Install the title, from the pre-release or your own build. Put `game.ini` into
   `/switch/ounce2nx/games/mario-kart-world/` on the SD card.
5. Start the game from the home screen. Press + or − on its start screen to
   change the settings.

## Building from source

With devkitPro installed:

```bash
./scripts/bootstrap.sh
source scripts/env.sh
make shader-tools
make gui
```

Details in [docs/building.md](docs/building.md). The command line tools are
in [docs/usage.md](docs/usage.md).

## Documentation

- [docs/gui.md](docs/gui.md): the desktop app
- [docs/usage.md](docs/usage.md): the command line tools
- [docs/building.md](docs/building.md): building from source
- [docs/profile.md](docs/profile.md): game profiles
- [docs/patches.md](docs/patches.md): your own patches, for example a cheat overlay's
- [docs/faq.md](docs/faq.md): questions and answers
- [docs/mario-kart-world.md](docs/mario-kart-world.md): Mario Kart World
- [docs/mario-kart-world-hardware.md](docs/mario-kart-world-hardware.md): test
  hardware and overclock
- [docs/splatoon-raiders.md](docs/splatoon-raiders.md): Splatoon Raiders
- [docs/licences.md](docs/licences.md): third-party licences

## Legal

Only use dumps of games you own, on a console you own.

Ounce2NX contains no game files, keys or Nintendo code. Your keys are only used
to pack and update your titles. They stay on your PC, unless you copy them to
your console to update titles there. What you build from your dump
(titles, shader packs, movie packs) contains game data, so don't share it.
The same goes for the frame generation file made from your `Lossless.dll`:
Ounce2NX contains nothing from Lossless Scaling.

Questions about getting games, keys or dumps will be closed.

Ounce2NX is not affiliated with Nintendo or Lossless Scaling. Nintendo
Switch is a trademark of Nintendo. Game names belong to their owners.

## Credits

### Mario Kart World

This profile stands on what others found and shared:

- [**kbdfh98uv**](https://github.com/kbdfh98uv/Ounce2NX-MKW): the research and
  patches for Mario Kart World, among them sparse textures, the offline camera,
  the worker budget and the module IDs of 1.8.0
- **RalphElMurr**: the notes and patches for 1.0.0, from about 120 runs on a
  console (pull request 1 of kbdfh98uv's repository)
- [**RalphElMurr**](https://github.com/RalphElMurr/Ounce2NX-Boost) also for
  Ounce2NX-Boost: the speed-ups merged here from 0.1.7.1.2, and the faster shader
  compiler
- [**arthur-moebios**](https://github.com/arthur-moebios/Ounce2NX): the 1.0.0
  profile this one began with, the six cores told to the game and the limit on
  the game's memory
- [**ad3333m**](https://github.com/ad3333m/Ounce2NX): the `mkw-v017` branch this
  work began from, with sparse textures and tiled terrain on 0.1.7
- the mkw-recomp project: the graphics device information of update 1.8.0

### Ounce2NX

- [**traumzip**](https://github.com/traumzip/Ounce2NX): the author of Ounce2NX.
  The runtime, the apps, the tools and the other games' profiles are theirs
- [P4rfa1t](https://github.com/P4rfa1t/Ounce2NX), Arthur Freitas and dzkkt:
  contributions to Ounce2NX that this version carries too

### This repository

- [bl3ff0](https://github.com/bl3ff0): the repository, the console, the tests and
  the gameplay
- Claude (Anthropic): the later changes to the profile and the runtime, the
  measurements and these pages, together with bl3ff0

### Used for the tests

- [Horizon OC](https://github.com/Horizon-OC/Horizon-OC) by Souldbminer,
  Lightos_ and its contributors: the overclock
- [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere) and
  [hekate](https://github.com/CTCaer/hekate) by CTCaer: what the console runs on
- [Ultrahand Overlay](https://github.com/ppkantorski/Ultrahand-Overlay) by
  ppkantorski,
  [Status Monitor](https://github.com/masagrator/Status-Monitor-Overlay) and
  [SaltyNX](https://github.com/masagrator/SaltyNX) by masagrator: overlays and
  the frame rate on screen
- [SysDVR](https://github.com/exelix11/SysDVR) by exelix11 and
  [sys-autopilot](https://github.com/TooTallNate/sys-autopilot) by TooTallNate:
  screen, remote control and logs during the tests
- [DBI](https://github.com/rashevskyv/dbi): installing titles

### What Ounce2NX is built with

- limitlessNX contributors: the frame generation library
- [devkitPro](https://devkitpro.org/), [libnx](https://github.com/switchbrew/libnx),
  deko3d and uam: toolchain, system library and graphics
- [nxnative](https://github.com/seedds/nxnative): the video decoder
  protocol, the Switch 2 shader decoder, the shader extractor's design and
  the CRA archive reader
- Ryujinx's shader library: shader translation
- [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere): kernel
  reference
- [nx-hbloader](https://github.com/switchbrew/nx-hbloader): how game code is
  loaded
- [libvpx](https://chromium.googlesource.com/webm/libvpx): movie decoding
- [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR):
  upscaling
- [Mesa](https://gitlab.freedesktop.org/mesa/mesa)'s NAK compiler,
  Ryujinx's decoder tables and yuzu's instruction list: the encoding of
  Maxwell's image atomics
- Timothy Lottes' FXAA 3.11: the anti-aliasing algorithm
- [borealis](https://github.com/xfangfang/borealis): the settings app and
  desktop app UI
- [hacBrewPack](https://github.com/gayhearts/hacBrewPack) and
  [Mbed TLS](https://github.com/Mbed-TLS/mbedtls): NSP packing
- [FFmpeg](https://ffmpeg.org) and
  [astc-encoder](https://github.com/ARM-software/astc-encoder): movie and
  picture conversion
- [libusb](https://libusb.info) and
  [mimalloc](https://github.com/microsoft/mimalloc): USB installs and faster
  shader builds
- [IBM Plex](https://github.com/IBM/plex), [stb](https://github.com/nothings/stb),
  [SDL2](https://libsdl.org),
  [python-build-standalone](https://github.com/astral-sh/python-build-standalone),
  the [AppImage runtime](https://github.com/AppImage/type2-runtime) and the
  .NET runtime

Licence texts: [docs/licences.md](docs/licences.md).

## License

MIT, see [LICENSE](LICENSE).
