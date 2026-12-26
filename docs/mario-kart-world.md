# Mario Kart World 1.0.0 on a Switch 1

**Work in progress. It runs, but long sessions still slow down.** No game
files are in this repository: you need your own dump.

## Tested so far

On a Switch OLED (4 GB), overclocked: CPU 2295 MHz, GPU 1267 MHz, RAM
2133 MHz. Settings: 1280x720 output, 30 fps limit, texture size 128.
26 December 2026.

| What | Result |
|---|---|
| Free roam, first minutes | 28 to 30 fps; short drops to 22-27 when a new area loads |
| Grand Prix, 24 karts, Mario Bros. Circuit, 50cc | 28.5 to 29.8 fps with `memory_game_budget_mib = 1024` (race not finished with this value) |
| Animations before and after a race | complete, no missing scenery (one track, with a limit of 1280) |
| Long session (about 47,000 frames) | **23 to 28 fps and a visibly worse picture; 30-70 MiB of memory free** |

![The animation before a race](images/mkw-race-intro.jpg)

![Free roam](images/mkw-free-roam.jpg)

## Known problems

- **Long sessions slow down.** The memory the game maps itself is now limited:
  it grew from 0.3 to 2 GB before, and stays near 0.9 GB. Something else still
  grows, and it has not been found yet.
- **Music stutters from the loading screen to the start of a race.** The game
  decodes too little audio in that time. The cause is not known yet.
- Flat pink dots on grass.
- Not tested: other tracks, 100cc and 150cc, a whole cup, update 1.8.0 on
  this console.

The runtime here still holds diagnostics that a finished version will not have.

Overclocking is at your own risk.

## Credits

[traumzip/Ounce2NX](https://github.com/traumzip/Ounce2NX) and its
contributors, [kbdfh98uv/Ounce2NX-MKW](https://github.com/kbdfh98uv/Ounce2NX-MKW),
[arthur-moebios/Ounce2NX](https://github.com/arthur-moebios/Ounce2NX) (the
memory limit) and [ad3333m/Ounce2NX](https://github.com/ad3333m/Ounce2NX)
(the Mario Kart World branch this started from). The full list for the
game's profile is in
[its README](../games/mario-kart-world/README.md).
