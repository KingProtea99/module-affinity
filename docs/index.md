# Character Bonds

Affinity with anime-style characters: talk once a day, bring gifts they like, and reach new ranks. You write the characters as text; the module keeps the points, and tells your game when a rank is reached.

- Version 0.1.0, engine 0.9.74 or later, requires the `sim` engine module
- State: `affinity::Bonds`, one per player (or one in the world, if the team shares it)
- Code: `sim/Affinity.h` (rules and saving), `sim/AffinitySystem.cpp` (registered system), `view/AffinityView.h` (screen), `editor/Demo.cpp` (demo in the editor)

## Adding

```
tools\module.ps1 add -Project <your project> affinity
```

Copy `modules/affinity/docs/examples/club.bond` to your project's `assets/bond/` and edit it.

## Writing characters

```
@format bond 1

bond mira
  title Mira
  ranks 20 60 120 200
  likes cake, plush
  dislikes coffee
```

| Line | Meaning |
|---|---|
| `ranks` | Needed. The points each rank starts at, up to 8 rising numbers. Points stop at the last |
| `title` | What the screen shows: a strings key or the text (default: the name) |
| `likes`, `dislikes` | Gift names. Up to 32 different gifts in all files together |

At most 16 characters. A mistake is reported with its file and line, and there are then no characters at all.

## Designer surface

```
kind Pawn
  use affinity
    talksPerDay 1
order
  affinity
```

| | Names |
|---|---|
| Events | `talked`, `given`, `liked`, `disliked`, `rankup`, `refused` (`from` picks a character). A row's amount is multiplied by the rank reached for `rankup`, by 1 for the others |
| Actions | `talk` (with a character), `give` (with `mira.cake`, or `mira.gift` for a present nobody has feelings about), `add` (with a character, amount, may be negative), `newDay` |
| Settings | `talkPoints`, `giftPoints`, `likedPoints`, `dislikedPoints`, `talksPerDay`, `giftsPerDay` |

## From code

```cpp
#include "affinity/sim/AffinitySystem.h"
// in your PlayerSlot
MEALKIT_FIELD(affinity::Bonds, bonds, {}, "Bonds");

affinity::talk(slot.bonds, files.book, tuning.affinity, command.character);
affinity::give(slot.bonds, files.book, tuning.affinity, command.character, command.gift);
```

Between matches, keep `affinity::save(...)` in your save file and bring it back with `affinity::load`.

## The screen

`assets/ui/bond_list.ui` lists the characters with their rank. Fill it with `affinity::fill(vm, bonds, files, tuning, ctx.strings)`. The `affinity.talk` action's list index is the character.

## Version history

- 0.1.0: first version
