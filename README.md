# Hand Tools for Dirt Town

A shovel that digs the real ground, a wheelbarrow to move it in, and a chainsaw for trees, logs and brush. For the corners no machine
gets to, and for the last few centimeters. Other mods can bring hand tools of their own: see [the SDK](docs/sdk.md).

![Pushing a load](docs/wheelbarrow.jpg)

![Tipping it out](docs/tipping.jpg)

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Download `HandTools-0.2.1.zip` from [Releases](https://github.com/Phelms215/DirtTown-HandTools/releases). Put it in the game's `mods` folder as it is, or unpack it there. It needs no other mod.
3. Start the game. The shovel, the wheelbarrow and the chainsaw are at the station, on the **Attachments** page. They cost nothing.

**From 0.1.3 or older:** the mod's folder is `dirttown_hand_tools` now, as another mod uses `hand_tools`. Take the old zip or the folder `mods\hand_tools` out first.
What lies in your wheelbarrows stays. Keys you changed have to be set once more. Concrete & Asphalt 0.2.0 and Lines & Power 0.1.2 go with it; older ones do not find it.

If a mod manager puts links in the `mods` folder instead of real files, the loader refuses the tools. Put the zip there by hand then.

For single player: in multiplayer it does nothing.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`) and its staging5 version (`d92831bb5c11`). On another version Hand Tools stays off and says so in `mods/modloader.log`, until it is updated.

## Using it
Open the station, go to **Attachments**, pick the tool and press **Spawn**. Once it lies still, pick it up the way you pick up a rock. Tap the same key to drop it, or place it:

**Placing a tool:** hold `F` with the tool in your hands, and a blueprint shows where it goes: on the ground you look at, or on a truck bed, a bench or a load. Blue fits, red does not. `R` turns
it. Let go, and it is put down there. Let go while it is red, and the tool stays in your hands. If you would rather not hold the key, set `place by` to `double tap`: two quick taps bring the
blueprint, one more puts the tool down.

**Putting tools away on yourself:** off until you set `store tools` to `yes`. Then tap `` ` `` (left of the 1) with a tool in your hands and it is gone; with empty hands the same key opens the list.
Click a tool or press its number to get it back. Hold the key to see the list with something in your hands: what you hold is put away first. It works for the tools of other mods and for an
empty wheelbarrow, not for the end of a cable, a line or a hose that is out. What you put away is on you: it comes along to every map and save. It counts once the game has saved, so quit without saving and it is as it was at the last save.

**Hotbars:** the keys `1` to `8` are the game's own until you make a hotbar. Press `` Ctrl+` `` on foot, or the button **Hotbars** in the tool list, and then **New**:
1. Click one of the eight places, then what goes on it: any of the game's own things (also rock anchor and detonator, which share a key otherwise), nothing, or a hand tool you have on you. Hand tools need `store tools`; there is a button for it.
2. Give it a name. Make as many as you like.
3. `` Shift+` `` goes to the next hotbar while you walk, and after the last one to the game's own keys. The strip at the foot of the screen shows what is on them.

A hand tool on a hotbar stays on you until you press its number. The one in your hands is put away first. Press its number again and it is put away too. If it is pale, you have none on you: put one away again and it
comes back. What can't be put away, like a full wheelbarrow or the end of a line, stays in your hands and you are told. Hotbars are yours on every map and save.

The card at the bottom of the screen says what the keys do.

| | |
|---|---|
| **Shovel** | Look at the ground in front of you. `E` digs, `E` again throws it where you look: on the ground, or into a wheelbarrow in front of you |
| | With nothing on it, hold `R` to smooth the ground |
| **Wheelbarrow** | Stand behind it with empty hands. `E` takes the handles, and so does the key you pick things up with. Then walk. Hold `E` to tip it out. Put it down like anything else you carry |
| **Chainsaw** | `R` starts it, `R` again switches it off. Hold `E` to cut |

A shovel takes dirt, sand, gravel, clay, snow and ore. It does not get into rock or asphalt.

The wheelbarrow holds 0.12 cubic metres of one material at a time. It stops at loose rocks and pieces, at machines, and at a step in the ground too
high for its wheel, and slides along what it touches. Turn round and walk off, and you draw it out behind you until there is room to swing it to the
front again. If you walk on into what is in the way, the handles slip out of your hands and it stays standing there. Trees do not stop it: it goes
through them.

**Wet concrete** comes from other mods that pour it; the shovel does not pick it up. It can stay in the wheelbarrow for ten minutes. You are told when it gets stiff. Once it has set it does not pour any more: tip the
wheelbarrow up and hold it there, and the concrete comes out in lumps you can carry off. Fresh concrete tipped on bare ground comes out in lumps too.

**The chainsaw**, once it runs:
- **A standing tree:** walk up to it and hold `E`. It tips over away from you and leaves its stump in the ground. Nothing stops it on the first half of its way down, so look at what is behind it first.
- **A stump:** hold `E` on it until it is gone. Leave it, and it stays where it is. Dig the ground away under it and it comes loose.
- **Limbs and leaves:** walk the saw along the tree once it is down. They come off as you pass, until only the log is left.
- **A log:** hold `E` where you want it cut. The ring shows the place, the card says how long both pieces get.
- **Brush and small trees:** draw it through them.

A thick trunk takes longer than a thin one. Let go halfway, and you carry on where you were if you cut in the same place.

**Forks** on a loader, a telehandler or an excavator hold what you drive them under, so a pallet or a pack does not have to be balanced:
1. Point the forks at it, level and near its bottom, and drive on. It lets them in, and once they are far enough under it snaps on, straight and in the middle.
2. While it is on them it weighs nothing and bumps into nothing.
3. Lower it to within 1.5 m of the ground, a truck bed or another load and press `G` in the seat. It goes down by itself and stays put. Back the forks out, and it is solid again.

A card tells you what is wrong when it does not go: too high, too far to one side, something on top of it, a chain still on it. It takes things of up to 8 t that lie loose, not
machines. Forks are told by their shape, so those of other mods work too. Forks that hang on a crane do not.

## Settings
In `mod_configs\dirttown_hand_tools.ini` in the game's folder. The game picks up a change within a second.

| | | |
|---|---|---|
| `work` | `E` | dig, throw, take the handles, tip, cut |
| `smooth` | `R` | smooth the ground, start and stop the chainsaw |
| `place it` | `F` | hold it for the blueprint of the tool you carry. With another key than the one that drops things, a tap does nothing |
| `place by` | `hold` | or `double tap` |
| `store tools` | `no` | `yes`: put tools away on yourself |
| `tool list` | `` ` `` | puts the tool in your hands away, and opens the list |
| `hotbar menu` | `` Ctrl+` `` | choose what the keys 1 to 8 bring to hand, and save it under a name |
| `next hotbar` | `` Shift+` `` | the next of your hotbars, and after the last one the game's own keys |
| `minutes until concrete sets` | `10` | |
| `chainsaw volume` | `60` | 0 to 100, on top of the game's own volume |
| `chainsaw speed` | `100` | how fast it cuts, in percent |
| `set the load down` | `G` | in the seat, with a load on the forks |
| `forks hold their load` | `yes` | `no`: forks lift as the game has them do |

## Your files
What lies in each wheelbarrow, which stumps are left and which limbs are off are kept in the `hand_tools\loads` folder of your Dirt Town profile (`%APPDATA%\Dirt Town\<number>`), one file for each
save. The tools themselves are loose pieces in your save. Take the mod out and the save still loads, with a rock where each tool was. Tools you put away are not in the game's save but in `hand_tools\on_you.toml`, so take them out first. Your hotbars are in `hand_tools\hotbars.toml`. Stumps are loose pieces of wood then.

Go back to an older save and your loads are as they were then: what belongs to your last ten saves, and to one a day for a month, is in `hand_tools\kept`, 200 MB at most.

## For modders
One C header lets your mod add a hand tool, pour into a wheelbarrow, move its load, or stand in its way: [docs/sdk.md](docs/sdk.md).

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
test/screen/run.sh                           # the hotbar with a made-up game, and pictures of its menu
./build.sh                                   # build/dirttown_hand_tools is the mod
./build.sh zip                               # and the download
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`src/hand` knows nothing of the game and is what the tests try. `src/game` is the only part that does: all addresses are in `build.h`,
each with the bytes that must be there. If one does not match, Hand Tools stays off; if it is one of the strip of tools, only the hotbars do.

## Licence
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
