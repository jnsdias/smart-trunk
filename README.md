# Smart Trunk

*[Português](README.pt-BR.md)*

A GTA VI mod that tidies the loot bags in your car's trunk. Stand behind the car, press one button, and the loot is packed into as few bags as possible.

![Four bags become two, then loot is moved by hand](docs/demo.gif)

[Watch the video](https://youtu.be/UN6CYod2qcA)

- No extra capacity and no free items: it only tidies what you already have.
- Works on the current car of both characters, with the trunk open or closed.
- If no bag can be freed, the same loot is put together instead.
- **Tidy bags** lights up when there is something to do. Otherwise the prompt is dark and says **Nothing to tidy**.
- Money, narcotics and jewelry stay apart, unless mixing them frees a bag.
- Never moves loot between cars. Bags you carry are only touched if you store them yourself on the screen below.
- Optional: a screen to manage the bags by hand.
- English, or Portuguese if the game is in Portuguese.

## Three ways to use it

| | At the trunk | In the menu |
|---|---|---|
| One button (default) | Press **Tidy bags** | As installed |
| Automatic | Nothing to do, there is no prompt | Turn on **Tidy trunk automatically** |
| By hand | A screen with all bags | Turn on **Manage the bags**, with the automatic off |

The menu only shows the options that matter for the way you chose.

## Manage the bags by hand

Off by default. Turn on **Manage the bags** in the menu, open the trunk and press the button of the game's own list (**X**, **Square** or **Space**). A screen opens in its place:

- See what is in each bag, how full it is and what it is worth, with the game's own pictures of the bags, the loot and the animals.
- Move loot from one bag to another, as many pieces as you like.
- Take a whole bag or only some of its loot. It goes into a bag you carry, or into a new one. You still carry two bags at most.
- Stow the bags you carry, also in an empty trunk.
- Tidy everything with one button. If no bag can be freed, the same loot is put together.
- See the animals you hunted and take them out of the trunk. With an animal in your hands, the button stays the game's, so you can store it as usual. The same goes for an unconscious person: the button puts them in and takes them out, as without the mod.

There is no animation: the bag or the animal simply appears on your character.

With **VISE**, the world slows to 1% of normal speed while you browse. The previous speed returns while the game moves loot, takes or stows bags, and when you close the screen.

| Action | Xbox | PlayStation | Keyboard | Mouse |
|---|---|---|---|---|
| Choose | **D-pad** | **D-pad** | **Arrows** | Move |
| Open, confirm | **A** | **Cross** | **Enter** | Left click |
| Back, close | **B** | **Circle** | **Esc** | Right click |
| Take the bag | **X** | **Square** | **Space** | Click the hint |
| Tidy | **Y** | **Triangle** | **F** | Click the hint |
| Stow the bags you carry | **RB** | **R1** | **E** | Click the hint |
| Quantity: one, most | **LB**, **RB** | **L1**, **R1** | **Q**, **E** | Click the hint |

## When does it tidy?

A bag is freed when the loot fits into fewer bags than you have:

| Bags in the trunk | Result |
|---|---|
| 30% + 40% | 1 bag |
| 60% + 75% | Still 2 bags |
| 75% + 75% + 50% | 2 bags |
| 75% + 75% + 75% | Still 3 bags |
| 75% + 75% + 75% + 75% | 3 bags |

Items cannot be split, so a very tight fit may not work out. If the number of bags stays the same, loot that is spread over several bags is put together.

## Requirements

- GTA VI **1.0.2.1**
- One of these mod loaders:
  - [VISE](https://github.com/letilav0/VISE) (tested with 1.0.0 and 1.1.0)
  - [Kerosene](https://github.com/ACDevkit/Kerosene) 0.15.0 (tested on LarpMoreBetter only)

Both versions work with LarpMoreBetter 0.8 and 0.9. For 0.9, use Smart Trunk 1.1.1 or newer.

## Installation

Install only one of the two versions.

### VISE

Download `smart_trunk-1.3.0.zip` from [VISE Mods](https://vise.website/mod/smart-trunk) or the [releases page](https://github.com/jnsdias/smart-trunk/releases/latest).

**By hand:** extract the zip into the folder that holds VISE's `scripts` folder, so that you get `scripts/smart_trunk.luau`. In LarpMoreBetter 0.8 that is the `bin` folder. In 0.9 it can be the main folder, next to `larp.exe`.

**With VISE Manager:** install it from [VISE Mods](https://vise.website/mod/smart-trunk) to be told about new versions, or drag the zip into the **Mods** page.

To uninstall, delete `scripts/smart_trunk.luau`.

### Kerosene

Download `SmartTrunk-Kerosene-1.3.0.zip` from the [releases page](https://github.com/jnsdias/smart-trunk/releases/latest) and extract `SmartTrunk.asi` into your `mods` folder, next to `Kerosene.asi`.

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
| Manage the bags | Off | The screen described above. Only with the automatic off |
| Manage the bags with the trunk closed too | Off | Adds a prompt of its own when the trunk is closed. Only with the screen on |
| Show "Nothing to tidy" | On | Off: the prompt only appears when there is something to tidy. Not used by the automatic or the screen |
| Movement | On | Your character goes through the bags if the trunk is open. Not used by the automatic or the screen |
| Mix kinds of loot to free a bag | On | Off: different kinds are never put together |
| Controller shortcut | On | The shortcut for the automatic mode |

## Good to know

- Save your game before using it for the first time.
- On other versions of the game the mod may not know your current cars. You then have to get into a car once, and put in or take out a bag once, before the prompt appears.
- Loot of a kind the mod does not know is left where it is.
- A second bag is carried in the hand, as in the game, and can be dropped if you are attacked.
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
- Adding a bag after Real Garages VI by korpsicle (MIT), carrying it after ViceNET by trevaun23 (MIT)
- In the VISE version, the screen is drawn with the UI kit that comes with [VISE](https://github.com/letilav0/VISE)
- Which of the game's pictures belongs to which item: list by [afkarxyz](https://github.com/afkarxyz), from Kerosene (MIT). The pictures are loaded from your own game and are not part of the mod
- Inventory layout: Stash Bag addon by Maxello1 and [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit (MIT)

[MIT license](LICENSE). Unofficial, not affiliated with Rockstar Games or Take-Two.
