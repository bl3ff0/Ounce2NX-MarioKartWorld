# Mario Kart World 1.0.0 on a Switch 1

**Work in progress. It runs, but long sessions still slow down.** No game
files are in this repository: you need your own dump.

## Tested so far

On a Switch OLED (4 GB), [overclocked](mario-kart-world-hardware.md): CPU
2295 MHz, GPU 1267 MHz, RAM 2133 MHz. 26 December 2026.

| What | Result |
|---|---|
| Free roam, first minutes | 28 to 30 fps; short drops to 22-27 when a new area loads |
| Grand Prix, 24 karts, Mario Bros. Circuit, 50cc | 28.5 to 29.8 fps with `memory_game_budget_mib = 1024` (race not finished with this value) |
| Animations before and after a race | complete, no missing scenery (one track, with a limit of 1280) |
| Long session (about 47,000 frames) | **23 to 28 fps and a visibly worse picture; 30-70 MiB of memory free** |

The pre-release title itself was driven in free roam for about 40 seconds, at
30 fps; the rest was measured on an earlier build of the same runtime.

### After the pre-release, 29 December 2026

The code in this repository, with the speed-ups of
[Ounce2NX-Boost](https://github.com/RalphElMurr/Ounce2NX-Boost) by RalphElMurr:

| What | Before | Now |
|---|---|---|
| GPU time of one scene, its shaders in a better order (`fast_code`) | 24.0 ms | 19.8 ms, the same picture |
| GPU waits a frame in one scene (`fast_lists`) | 83 | 17 |
| Size the 3D scene is drawn at in a race | 832x464 | 832x464 to 1280x720 (`gpu_time_seen_pct`) |
| Textures | at most 128 pixels, 256 with smaller levels | 256, read sharper |
| Race with 24 karts, Mario Bros. Circuit, 50cc, almost to the end | 25 to 30 fps | **29.8 to 30.1 fps** in every stretch of 300 frames (`fast_cores`) |
| The same race at CPU 1785, GPU 921, RAM 1600 MHz (no overclock) | not measured | 27.6 fps on average, 25.6 to 29.9 |
| Standing still in free roam at CPU 1020, GPU 768, RAM 1600 MHz, the same scene in turns | 18.2 fps | 22.5 fps (`fast_cores`) |
| Standing still in free roam at CPU 1785, GPU 921, RAM 1600 MHz | 27.3 fps | 29.7 fps (another place, and before the larger scene) |

`fast_cores` shares the work between the cores. The game's main thread waited 7 to
15 ms a frame for its core, held by one of its workers and by Ounce2NX's graphics
thread, while two other cores had nothing to do. Now it waits less than 1 ms. The
part for the game's threads is RalphElMurr's (in `fast_ahead` for Donkey Kong
Bananza); the graphics thread on any free core is new here (`service_core = 4`).

The CPU still sets the limit at the console's normal 1020 MHz. The city, which
stayed near 25 fps before, has not been measured again.

The faster shaders come from your own dump: the shader step also makes
`shaders.fast.pack`. `tools/shaders/fast/choose.py` makes the list it needs, for
any game.

| | |
|:---:|:---:|
| ![A race](images/mario-kart-world/race.jpg) | ![The desert](images/mario-kart-world/desert.jpg) |

**Scrambled textures, fixed.** Textures whose larger levels were left out kept the
block height of the size they had before, so many were read with their rows mixed
up: rocks and the map that colours the grass. They are read with the height
their own size asks for now (`nvn_tile_h` in `src/runtime/nvn.c`).

![The meadow of Moo Moo Meadows](images/mario-kart-world/meadow.jpg)

## Known problems

- **Long sessions slow down.** The memory the game maps itself is now limited:
  it grew from 0.3 to 2 GB before, and stays near 0.9 GB. Something else still
  grows, and it has not been found yet.
- **Music stutters from the loading screen to the start of a race.** The game
  decodes too little audio in that time. The cause is not known yet.
- **The grass near the camera is a stand-in.** The game draws it with mesh
  shaders, which the Switch 1 does not have; before, only its pink flowers were
  left, on bare ground. Now the simpler tufts the game uses further away start at
  the camera (`custom_shaders/6d15c0de5ba13a04.glsl`). Rain drops hitting the
  ground come from a mesh shader too and are still missing.
- Not tested: other tracks, 100cc and 150cc, a whole cup, update 1.8.0 on
  this console.

The runtime here still holds diagnostics that a finished version will not have.

Overclocking is at your own risk.

## Credits

kbdfh98uv, RalphElMurr, arthur-moebios, ad3333m, traumzip and many others: the
full list, with what each one did, is in the [README](../README.md#credits).
