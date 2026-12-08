# Helwan Prism 🐧✨

A laser and light puzzle game made for Helwan Linux. Bend the light and light every target.

## 🎮 How to Play

| Action | Control |
|---|---|
| Move a piece | Left drag |
| Rotate (7.5° steps) | Mouse wheel or right drag |
| Restart / Undo / Hint | R / Z / H |
| Level menu | Esc |
| Next level | Space |

A gold dot means the piece is bolted down. Stars: finish, stay within the move limit, and finish in half the time without a hint.

## 🚀 100 levels, 10 worlds

First Light, Twins, Spectrum, Stained Glass, Clockwork, Minefield, Wormholes, Vaults, Alloys, The Summit.

Levels 1-10 are hand made. Levels 11-100 are built by `tools/generate.py` and verified by `tools/check`.
Left / Right arrows switch worlds. To open every level for testing: `HELPRISM_UNLOCK=1 helwan-prism`

## 🛠 Build

```bash
cd helwan-prism
make          # needs gtk3
make check    # verifies every level is solvable
./helwan-prism
```

Or install with `makepkg -si`.

## 🧩 Making levels

Each level is a text file in `helwan-prism/levels/` (`001.lvl`, `002.lvl`, ...). The board is 1000x700 and angles are in degrees.

```
name First Light
tip  Shown under the level name
time 90                  # seconds
charge 0.5               # how long the targets must stay lit
source X Y ANGLE
piece mirror|split|prism M|R|F X Y ANGLE [SOLUTION_X SOLUTION_Y SOLUTION_ANGLE]
wall X1 Y1 X2 Y2
filter X1 Y1 X2 Y2 R|G|B|Y
shutter X1 Y1 X2 Y2 DX DY PERIOD PHASE
gate X1 Y1 X2 Y2 ID
switch X Y ID
target X Y W|R|G|B|Y
bomb X Y
portal IN_X IN_Y OUT_X OUT_Y
```

`M` = movable and rotatable, `R` = rotate only, `F` = fixed.
