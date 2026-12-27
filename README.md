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

## When does it tidy?

Only when the loot fits into fewer bags than you have:

| Bags in the trunk | Result |
|---|---|
| 30% + 40% | 1 bag |
| 60% + 75% | Nothing to tidy |
| 75% + 75% + 50% | 2 bags |
| 75% + 75% + 75% | Nothing to tidy |
| 75% + 75% + 75% + 75% | 3 bags |

Items cannot be split, so a very tight fit may not work out.

## Requirements

- GTA VI **1.0.2.1**
- One of these mod loaders:
  - [VISE](https://github.com/letilav0/VISE) (tested with 1.0.0 and 1.1.0)
  - [Kerosene](https://github.com/ACDevkit/Kerosene) 0.15.0 (tested on LarpMoreBetter only)

Both versions work with LarpMoreBetter 0.8 and 0.9. For 0.9, use Smart Trunk 1.1.1 or newer.

## Installation

Install only one of the two versions.

### VISE

Download `smart_trunk-1.1.2.zip` from [VISE Mods](https://vise.website/mod/smart-trunk) or the [releases page](https://github.com/jnsdias/smart-trunk/releases/latest).

**By hand:** extract the zip into the folder that holds VISE's `scripts` folder, so that you get `scripts/smart_trunk.luau`. In LarpMoreBetter 0.8 that is the `bin` folder. In 0.9 it can be the main folder, next to `larp.exe`.

**With VISE Manager:** install it from [VISE Mods](https://vise.website/mod/smart-trunk) to be told about new versions, or drag the zip into the **Mods** page.

To uninstall, delete `scripts/smart_trunk.luau`.

### Kerosene

Download `SmartTrunk-Kerosene-1.1.2.zip` from the [releases page](https://github.com/jnsdias/smart-trunk/releases/latest) and extract `SmartTrunk.asi` into your `mods` folder, next to `Kerosene.asi`.

**In the game:** install it from the [Kerosene Workshop](https://kerosene.gg/workshop/addons/smart-trunk/) (**Main Menu > Workshop**), which also keeps it up to date.

To uninstall, delete `SmartTrunk.asi`.

## Controls

| Action | Xbox | PlayStation | Keyboard |
|---|---|---|---|
| Tidy the trunk you stand behind | **A** | **Cross** | **Shift** |
| Automatic mode on or off | Hold **RB**, tap **D-pad down** twice | Hold **R1**, tap **D-pad down** twice | In the menu |

## Options

In the VISE menu under **Extensions > Smart Trunk**, or in the Kerosene menu under **Addons > Smart Trunk**:

| Option | Default | |
|---|---|---|
| Tidy trunk automatically | Off | Tidies all trunks when you turn it on and when the game starts, and a trunk whenever you put a bag into it |
| Show "Nothing to tidy" | On | Off: the prompt only appears when there is something to tidy |
| Mix kinds of loot to free a bag | On | Off: different kinds are never put together |
| Movement | On | Your character goes through the bags if the trunk is open |
| Controller shortcut | On | The shortcut for the automatic mode |

## Good to know

- Save your game before using it for the first time.
- On other versions of the game the mod may not know your current cars. You then have to get into a car once, and put in or take out a bag once, before the prompt appears.
- Loot of a kind the mod does not know is left where it is.
- If the prompt does not appear behind your car after reloading Kerosene's addons, load your save again.
- If something goes wrong, details are in `vise.log` (VISE) or `ViceHook.log` (Kerosene).

## Development

`python build.py` joins `scripts` into `dist/smart_trunk.luau` and makes the zip. To run the tests, with [Luau](https://github.com/luau-lang/luau/releases) and the `menu_bridge.luau` that comes with VISE:

`python tests/run.py <luau.exe> <menu_bridge.luau>`

The Kerosene version is in `kerosene` and needs [Zig](https://ziglang.org/download/) 0.17:

`python kerosene/build.py <zig>`, `python kerosene/pack.py <version>` and `python kerosene/tests/run.py <zig> <luau.exe>`

## Credits

- Idea and mod: Jonas
- Inventory code and loot sizes adapted from [Merge Da Bags](https://github.com/NaveeleaL/VItamins) 1.0.4 by NaveeleaL (MIT)
- Inventory layout: Stash Bag addon by Maxello1 and [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit (MIT)

[MIT license](LICENSE). Unofficial, not affiliated with Rockstar Games or Take-Two.
