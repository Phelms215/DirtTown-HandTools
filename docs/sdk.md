# Working with Hand Tools

One C header, `sdk/hand_tools.h`, is all your mod needs. With it your mod can

* bring a hand tool of its own,
* pour something, and be asked when something is poured,
* see and change what lies in a wheelbarrow,
* say where a wheelbarrow cannot go.

The shovel comes in through the same `AddTool`. `sdk/example` is a small mod that does some of each.

## Start
```c
#include "hand_tools.h"

static const HandToolsApi* hands;

static void Tick(uintptr_t site) {
    static int joined = 0;
    if (!joined) { joined = 1; hands = HandToolsBind(); if (hands) hands->AddTool(&broom); }
    if (!hands) return;       // Hand Tools is not installed, or is off
}
```
Call `HandToolsBind()` from your first tick, not from `DllMain`: then it does not matter which mod loads first. If your mod cannot do without
Hand Tools, name it in the `requires` of your `mod.toml`: `requires = ["dirttown_hand_tools"]`.

Call everything from the game's main thread: your tick, or one of the callbacks. In multiplayer Hand Tools does nothing, and every call that takes
a `site` returns 0. If one of your callbacks crashes it is not called again until the game is started again, and the log says so.

Materials go by the game's own names. A wheelbarrow takes `dirt`, `sand`, `gravel`, `clay`, `snow`, `duff`, `topsoil`, `moraine`, `quartz_gravel`,
`rusty_ore`, `rusty_ore_2`, `blue_ore_2` and `asphalt` when the map has them, and `wet_concrete` on every map.

## A tool of your own
To the game a tool is a loose piece like a rock: one picks it up, puts it down, lays it on a truck, and it is saved with the map. Its **size** is
how it is told from everything else, also in an old save. So choose one no other tool has, at least 2 mm different, and do not change it later.

The game does not make a piece of just any size. Half sizes that worked: `.08 .07 .30`, `.06 .06 .50`, `.05 .05 .90`. Some that did not:
`.07 .07 .30`, `.15 .05 .30`, `.10 .10 .10`, `.04 .04 1.40`, `.03 .20 .50`. Try yours in the game with `TakeUp`; if nothing comes, change it by a
centimetre. The model can have any size.

| | |
|---|---|
| `held` | each tick while the player holds it. Look at `work_pressed`, `work_held` and `smooth_held`, so every tool works with the same keys. Change `grip` to move the tool: that is how the shovel digs |
| `let_go` | it was put down |
| `draw` | draw it yourself, with `Draw`. Leave it null and your model is drawn |
| `item` | the id of a game item, which the player finds at the station under Attachments. When one is delivered and lies still, the tool lies there in its place |

Such an item is an official mod of the game, in `official/<id>/` in a mod folder of its own: the loader does not start the `.dll` of a folder that has `official` in it. One zip can hold both folders. `mod/` here has none by hand: `tools/models.py` writes it.

The player can hold `F` to see a blueprint of a tool and place it, and can put tools away in a list when that is switched on. Both work with yours without any code. `held` is not called while the
blueprint is up, and `draw` is called once more for it, with `held` 0 and the place where it would lie. In the list your tool is called what its id says: `my_mod.wire_cutters` is "Wire cutters".
What a tool has in it should go by its id or be kept by your mod, as the piece itself is taken off the map and made again. End the id of something that hangs on a line, the end of a cable or a hose
that is out, in `_end` or `_out`: then it can only be dropped.

The player can also put your tool on one of the keys 1 to 8, on a hotbar of their own. That needs no code either. A hotbar keeps it by its id, so never change the id. A number at the end, as in `mymod.board.2`, only tells
pieces of one kind apart: they are one tool on a hotbar. The strip shows the last part of the id as its name, `mymod.pipe_wrench` is "Pipe wrench", and a drawing by the words in it: shovel, saw, hammer, drill, wrench, cutter, cone, sign, lamp,
reel, wire, hose, pipe, board, bag, paint and some more. Without one of these it shows two letters. When the number is pressed the tool comes as with `TakeUp`, and when it is put away you get `let_go`.

How it sits in the hands is up to two things the game does. It brings the middle between the two `hand` points to where the player's hands are, and
it keeps the whole of the tool's size clear of the chest. So for a long tool put the hands near its back end: further along it is pushed out ahead,
and the arms do not reach. `src/shovel.cpp` holds a shovel that way.

`Card` shows the card at the bottom. Call it each tick you want it.

## Pouring
`Spill(site, "wet_concrete", x, z, m3)` offers something to whatever is at that spot: first a wheelbarrow, then each mod that asked with `Takes`. It
returns how much was taken. The rest is still yours, and it is up to you to put it on the ground or stop pouring.

A mod with a form to fill asks to be asked:
```c
static double Take(uintptr_t site, const char* material, double x, double z, double m3) {
    if (strcmp(material, "wet_concrete") || !InMyForm(x, z)) return 0;
    return Fill(m3);          // how much went in
}
hands->Takes(Take);
```
What the player shovels or tips out goes the same way. Your own `Spill` asks you as well.

## Wheelbarrows
`Barrows` lists them, `Barrow` looks one up by its id. An id is good while the map is open. `SetLoad` puts something else in it, or nothing.

To take a loaded wheelbarrow to another map, keep its `HandLoad`, `RemoveBarrow` it here and `AddBarrow` it there. `age` and `set` go along, so concrete
goes on setting. `AddBarrow` returns 0 when the game has no room for it there: try again a little higher or to the side.

`RemoveBarrow` returns 0 while the player is pushing it.

## While you have a window open
The player types in your window, and E is a letter there. Call `Rest` each tick while your window has the keyboard, and no hand tool listens to its keys,
neither ours nor those of other mods. It is new in version 2, so look first: `if (hand->version >= 2) hand->Rest();`

## In its way
Loose pieces, machines and steps in the ground stop a wheelbarrow already. For what only your mod knows of, a wall or fresh concrete, use `Way`. You get
the rectangle it is about to stand on, many times a second, so answer quickly:

| | |
|---|---|
| `HAND_NO_SAY` | nothing of yours is there |
| `HAND_BLOCKED` | it cannot go there |
| `HAND_OPEN` | it can, even where a machine stands: under a chute, for instance |

It can always be pulled out of a place you call blocked, if it is there already.
