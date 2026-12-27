# Smart Trunk

*[Português](README.pt-BR.md)*

A GTA VI mod that tidies the loot bags in your car's trunk. Stand behind the car, press one button, and the loot is packed into as few bags as possible.

![Four bags become three](docs/demo.gif)

[Watch the video](https://youtu.be/czDaM5QHbqg)

- No extra capacity and no free items: it only tidies what you already have.
- Works on the current car of both characters, with the trunk open or closed.
- **Tidy bags** lights up when a bag can be freed. Otherwise the prompt is dark, says **Nothing to tidy**, and nothing is moved.
- Money, narcotics and jewelry stay apart, unless mixing them frees a bag.
- Never moves loot between cars and never touches the bags you carry.
- English, or Portuguese if the game is in Portuguese.

## Requirements

- GTA VI **1.0.2.1**
- [VISE](https://github.com/letilav0/VISE) (tested with 1.0.0)

## Installation

Download `smart_trunk-1.0.1.zip` from [VISE Mods](https://vise.website/mod/smart-trunk) or the [releases page](https://github.com/jnsdias/smart-trunk/releases/latest).

**By hand:** extract the zip into the folder that holds VISE's `scripts` folder, so that you get `scripts/smart_trunk.luau`. In LarpMoreBetter that is the `bin` folder.

**With VISE Manager:** install it from [VISE Mods](https://vise.website/mod/smart-trunk) to be told about new versions, or drag the zip into the **Mods** page.

To uninstall, delete `scripts/smart_trunk.luau`.

## Controls

| Action | Xbox | PlayStation | Keyboard |
|---|---|---|---|
| Tidy the trunk you stand behind | **A** | **Cross** | **Shift** |
| Automatic mode on or off | Hold **RB**, tap **D-pad down** twice | Hold **R1**, tap **D-pad down** twice | In the VISE menu |

## Options

In the VISE menu, under **Extensions > Smart Trunk**:

| Option | Default | |
|---|---|---|
| Tidy trunk automatically | Off | Tidies whenever you put a bag into a trunk that already holds one, and all trunks when you turn it on |
| Show "Nothing to tidy" | On | Off: the prompt only appears when there is something to tidy |
| Mix kinds of loot to free a bag | On | Off: different kinds are never put together |
| Movement | On | Your character goes through the bags if the trunk is open |
| Controller shortcut | On | The shortcut for the automatic mode |

## Good to know

- Save your game before using it for the first time.
- On other versions of the game the mod may not know your current cars. You then have to get into a car once, and put in or take out a bag once, before the prompt appears.
- Loot of a kind the mod does not know is left where it is.
- If something goes wrong, details are in `vise.log`.

## Development

`python build.py` joins `scripts` into `dist/smart_trunk.luau` and makes the zip. To run the tests, with [Luau](https://github.com/luau-lang/luau/releases) and the `menu_bridge.luau` that comes with VISE:

`python tests/run.py <luau.exe> <menu_bridge.luau>`

## Credits

- Idea and mod: Jonas
- Inventory code and loot sizes adapted from [Merge Da Bags](https://github.com/NaveeleaL/VItamins) 1.0.4 by NaveeleaL (MIT)
- Inventory layout: Stash Bag addon by Maxello1 and [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit (MIT)

[MIT license](LICENSE). Unofficial, not affiliated with Rockstar Games or Take-Two.
