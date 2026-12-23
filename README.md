# ROT SQUAD

An original 2D top-down zombie survival shooter for the Nintendo DS, built with
[libnds](https://github.com/devkitPro/libnds) / devkitARM. Four survivors, three
AI teammates, endless zombie waves, three maps and five weapons. Last as long as
you can.

## Download

**[Download zombiesurvival.nds](https://github.com/Harrystud11/ds-zombie-survival/releases/latest/download/zombiesurvival.nds)**

The same file is attached to the [v1.0 release](https://github.com/Harrystud11/ds-zombie-survival/releases/tag/v1.0).

### Put it on your DS Lite (R4)

1. Download `zombiesurvival.nds`.
2. Copy it to the root of your R4 microSD card (or a folder like `/games/`).
3. Put the card in the R4, start the DS and press **A** on `zombiesurvival.nds` in
   the R4 menu.

Homebrew `.nds` files do not need a patch on an R4 (Wood/YS/Original kernel).
No DS BIOS files or extra files are needed.

## Controls

| Button | Action |
| --- | --- |
| D-pad | Move. You aim at the nearest zombie in front of you automatically |
| A (hold) | Shoot / swing the axe (auto-aims at the nearest zombie in range) |
| B | Pick up a weapon, ammo or med kit near you. **Hold B** next to a downed survivor to revive them |
| X | Switch weapon (pistol <-> second weapon) |
| Y | Use a med kit on yourself |
| START | Pause / resume |

The touch screen shows the full HUD (health of all four survivors, med kits,
weapon and ammo, timer, wave, kills, score) and has on-screen buttons that work
the same way: D-pad, **A**, **B**, **X**, **Y**. Tap the top bar of the touch
screen to pause. The game is fully playable with buttons alone.

## How it plays

- You and three AI teammates (the other three survivors) fight together. The AI
  moves, shoots zombies, picks its targets, and **rescues downed teammates**.
- When a survivor's health hits zero they go **DOWN**, not dead. A downed
  survivor has 35 seconds to be helped up. Anyone standing (you or an AI) can
  revive them: hold **B** next to them until the green bar fills. A revived
  survivor gets back up with 45 HP.
- The run ends when all four survivors are down at the same time. Then the
  results screen shows time survived, waves cleared, kills, score and a rank
  (S / A / B / C / D). From there: **A** retry the same map, **B** change map,
  **START** title.
- Waves are endless. Each wave has more zombies, more HP and more speed, and
  new enemy types join in: walkers from wave 1, fast runners from wave 2, and
  big **hulks** (240 HP) from wave 4. Wave 4 and later also trigger the horde
  music. There is a short break between waves; every cleared wave drops fresh
  supplies (ammo, med kits, sometimes a weapon).

### Survivors (character select)

| Survivor | Perk |
| --- | --- |
| **MARA** (medic) | Med kits heal 75 instead of 55 and she starts with 2 med kits |
| **DEX** (mechanic) | Faster fire rate and faster reload (+15%) |
| **IVY** (biker) | Moves 15% faster |
| **TATE** (ex-cop) | 125 max HP instead of 100 |

Whoever you pick, the other three are your AI teammates.

### Maps (map select)

| Map | Layout |
| --- | --- |
| **CROSSROADS** | Night street: cars, road barriers, wide open lanes |
| **HOLLOW FARM** | Barn, fences, hay bales, a pond trough and a narrow pen |
| **MERIDIAN MALL** | Fountain plaza, kiosks, planters and benches |

### Weapons

| Weapon | Ammo | Notes |
| --- | --- | --- |
| **Pistol** | 12 rounds, infinite reserve | Starting weapon, auto-reloads when empty |
| **Shotgun** | 6 shells | 6 pellets per shot, big damage up close, slow |
| **SMG** | 30 rounds | Fast fire, 30-round mags |
| **Rifle** | 24 rounds | Full-auto assault rifle: harder hits and longer range than the SMG, bigger mag than the shotgun, slower reload |
| **Axe** | melee | Swing hits every zombie in a ~65 degree arc in front of you (65 damage), no ammo |

Pickups: shotgun, SMG, rifle, axe, ammo and med kits. They appear during play and in supply drops. The rifle sits between the shotgun and the SMG: more damage per shot and more range than the SMG, a 24-round mag, full-auto fire and a slower reload.
Walk onto a pickup and press **B** (or the on-screen B button) to take it. When
you carry a second weapon, **X** swaps between the pistol and that weapon.

### Pickups and score

- Weapons, ammo boxes (shotgun +12, SMG +60, rifle +36) and med kits (max 3 carried).
- Heal with **Y**: med kits heal 55 HP (75 for Mara).
- Score: walker 100, runner 150, hulk 500, wave clear 250 x wave number,
  revive +100, pickup +25.
- Rank thresholds: S 30000, A 15000, B 6000, C 2000, else D.

## Build from source

Needs devkitPro with devkitARM and libnds (`/opt/devkitpro`), plus `python3` for
the sound/music generators. The ROM builds on Linux, macOS and in the
devkitPro Docker image.

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH
make          # builds zombiesurvival.nds
make clean
```

Sound effects (`tools/gen_sfx.py`) and the three music loops
(`tools/gen_music.py`) are generated into C arrays at build time. The pixel
font comes from `tools/gen_font.py`; all sprites and map tiles are drawn in code
at runtime (`source/render.c`, `source/screens.c`, `source/world.c`).

A GitHub Actions workflow (`.github/workflows/build.yml`) builds the ROM on each
push with the `devkitpro/devkitarm` container, uploads `zombiesurvival.nds` as
an artifact, and attaches it to the `v1.0` release.

## Source layout

| File | Contents |
| --- | --- |
| `source/main.c` | Input (buttons + touch), state machine, main loop |
| `source/ents.c` | Survivors, AI, zombies, bullets, pickups logic, revive, waves |
| `source/world.c` | Maps and obstacles, collision, steering helpers, fx, pickups, music/sfx helpers |
| `source/render.c` | Top-screen play view, sprites, bottom-screen HUD |
| `source/screens.c` | Title, character select, map select, results screens |
| `source/gfx.c`, `source/font.c` | Raw framebuffer drawing and pixel font |
| `source/game.h` | Shared types, constants and prototypes |
| `tools/` | Generators for font, sound effects and music |

## Notes

- Target: 60 fps, 256x192 top screen (game view) and 256x192 touch screen (HUD).
- Original setting, names and art. Not affiliated with or based on any existing
  game's characters, names or assets.
- Tested in melonDS. If something feels off on your R4 card, tell me your R4
  kernel version and what you saw.
