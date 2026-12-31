# Hand Tools for Dirt Town

A shovel that digs the real ground, a wheelbarrow to move it in, and a chainsaw for trees, logs and brush. For the corners no machine
gets to, and for the last few centimeters. Other mods can bring hand tools of their own: see [the SDK](docs/sdk.md).

![Pushing a load](docs/wheelbarrow.jpg)

![Tipping it out](docs/tipping.jpg)

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Download `HandTools-0.2.0.zip` from [Releases](https://github.com/Phelms215/DirtTown-HandTools/releases). Put it in the game's `mods` folder as it is, or unpack it there. It needs no other mod.
3. Start the game. The shovel, the wheelbarrow and the chainsaw are at the station, on the **Attachments** page. They cost nothing.

**From 0.1.3 or older:** the mod's folder is `dirttown_hand_tools` now, as another mod uses `hand_tools`. Take the old zip or the folder `mods\hand_tools` out first.
What lies in your wheelbarrows stays. Keys you changed have to be set once more. Concrete & Asphalt 0.2.0 and Lines & Power 0.1.2 go with it; older ones do not find it.

If a mod manager puts links in the `mods` folder instead of real files, the loader refuses the tools. Put the zip there by hand then.

For single player: in multiplayer it does nothing.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`). On another version Hand Tools stays off and says so in `mods/modloader.log`, until it is updated.

## Using it
Open the station, go to **Attachments**, pick the tool and press **Spawn**. Once it lies still, pick it up the way you pick up a rock, and put it down the same way. The card at
the bottom of the screen says what the keys do.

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

## Settings
In `mod_configs\dirttown_hand_tools.ini` in the game's folder. The game picks up a change within a second.

| | | |
|---|---|---|
| `work` | `E` | dig, throw, take the handles, tip, cut |
| `smooth` | `R` | smooth the ground, start and stop the chainsaw |
| `minutes until concrete sets` | `10` | |
| `chainsaw volume` | `60` | 0 to 100, on top of the game's own volume |
| `chainsaw speed` | `100` | how fast it cuts, in percent |

## Your files
What lies in each wheelbarrow, which stumps are left and which limbs are off are kept in the `hand_tools\loads` folder of your Dirt Town profile (`%APPDATA%\Dirt Town\<number>`), one file for each
save. The tools themselves are loose pieces in your save. Take the mod out and the save still loads, with a rock where each tool was. Stumps are loose pieces of wood then.

## For modders
One C header lets your mod add a hand tool, pour into a wheelbarrow, move its load, or stand in its way: [docs/sdk.md](docs/sdk.md).

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
./build.sh                                   # build/dirttown_hand_tools is the mod
./build.sh zip                               # and the download
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`src/hand` knows nothing of the game and is what the tests try. `src/game` is the only part that does: all addresses are in `build.h`,
each with the bytes that must be there. If one does not match, Hand Tools stays off.

## Licence
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
