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

The first pre-release (0.1.7-mkw.1) itself was driven in free roam for about 40 seconds, at
30 fps; the rest was measured on an earlier build of the same runtime.

### After the first pre-release, from 29 December 2026 (0.1.8-mkw.2)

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
| Race with 24 karts, Desert Hills (Flower Cup), 50cc, nearly to the end | 30.0 fps on average, 29.4 at least | the same with Ounce2NX 0.1.8 merged (two laps played) |
| Star Cup, all four races and the award scene, 50cc, 32 minutes in one go | frame rates fell to 20 to 25 in long sessions | 29.4 fps on average, no crash, free memory steady |
| Races that drive into a new area | the picture stood still for 1.8 s, 5 times in those 32 minutes | none in a session of 55 minutes (11 avoided); 24 to 30 fps while the area loads |
| Crown City (Mushroom Cup) | about 25 fps | 27 to 31 fps |
| Mushroom Cup, all four races and the award scene, 50cc | not tried | about 30 fps on the tracks, 23 to 28 for moments between them, no crash |
| Shell Cup, first two races, 150cc | not tried | 30 fps on the beach, 27 to 30 in the savanna |
| Shell Cup, third race: Crown City at night, 150cc | not tried | **17 to 28 fps**: all four cores are full (38 to 42 ms a frame where 30 fps leaves 33) |
| DK Pass at CPU 1785, GPU 921, RAM 1600 MHz (no overclock) | not measured | 27 fps on average: the CPU is full |
| Mushroom Cup, first three races to the finish and the results, and part of the fourth, 50cc, twice, 1 January 2027, clocks changed on the way | see above | 30 fps in the first race at every clock tried; then 27.5 to 30 at CPU 1785 to 1963 with RAM 2133, 24 to 29 with RAM 1600 ([table](mario-kart-world-hardware.md#recommended-clocks-and-the-lowest-that-hold-up)). One of 78 pictures taken on the way was black behind the race display, in a spot where a fall is likely; not seen again there in the second drive |
| Banana Cup at 100cc and Leaf Cup at 150cc, 1 January 2027, CPU 1963, GPU 1152, RAM 2133 MHz, on battery | not tried | 29.8 and 29.5 fps, the lowest 12 seconds 26.8 and 25.4; no errors that were not known, the picture complete in all 62 photos taken on the way |
| Standing still in free roam at CPU 1020, GPU 768, RAM 1600 MHz, the same scene in turns | 18.2 fps | 22.5 fps (`fast_cores`) |
| Standing still in free roam at CPU 1785, GPU 921, RAM 1600 MHz | 27.3 fps | 29.7 fps (another place, and before the larger scene) |

`fast_cores` shares the work between the cores. The game's main thread waited 7 to
15 ms a frame for its core, held by one of its workers and by Ounce2NX's graphics
thread, while two other cores had nothing to do. Now it waits less than 1 ms. The
part for the game's threads is RalphElMurr's (in `fast_ahead` for Donkey Kong
Bananza); the graphics thread on any free core is new here (`service_core = 4`).

The CPU still sets the limit at the console's normal clocks. Frame rates in this
table without clocks were measured overclocked (CPU 2295, GPU 1267, RAM 2133 MHz).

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

## The movies

The introduction of a Grand Prix is a VP9 movie of 2560x1440 at 60 pictures a
second, and its music waits for the pictures. Two things held it back:

- Decoding took 47 ms a picture where 16.7 are allowed.
- The game's movie player moves on by a sixtieth of a second a frame and by one
  picture at most, so at 30 frames a second the movie ran at half speed.
  `versions/0/patches/50-movie-step.ini` makes it two.

The first one needs a pack made on your computer from your own dump:

```bash
python3 -I tools/host/o2n_movies.py --fps 30 --repeat --crf 20 --max-rate 8 \
    <dump>/romfs <work dir>
```

Copy `<work dir>/movies.pack` to `/switch/ounce2nx/games/mario-kart-world/`. The
movies are 1280x720 then, with 30 different pictures a second, as many as the
game shows here. It works with the RomFS served as one image too.

Measured in the Mushroom Cup introduction: 12.5 ms a picture, the movie at its
real speed, and the music played for 11 seconds with one gap of 17 ms; before,
it stopped for about 1.1 seconds out of every 1.7. The other cups' movies are
made the same way but were not watched.

## Known problems

- **Long sessions slow down.** The memory the game maps itself is now limited:
  it grew from 0.3 to 2 GB before, and stays near 0.9 GB. Something else still
  grows, and it has not been found yet.
- **Without a movie pack the Grand Prix introduction is slow and its music
  stutters.** See [The movies](#the-movies).
- **The grass near the camera is a stand-in.** The game draws it with mesh
  shaders, which the Switch 1 does not have; before, only its pink flowers were
  left, on bare ground. Now the simpler tufts the game uses further away start at
  the camera (`custom_shaders/6d15c0de5ba13a04.glsl`). Rain drops hitting the
  ground come from a mesh shader too and are still missing.
- Not tested: the Lightning Cup, the last races of the Shell, Banana and Leaf
  Cups, update 1.8.0 on this console.

The runtime here still holds diagnostics that a finished version will not have.

Overclocking is at your own risk.

## Credits

kbdfh98uv, RalphElMurr, arthur-moebios, ad3333m, traumzip and many others: the
full list, with what each one did, is in the [README](../README.md#credits).
