![AutoLoot: hands-free looting and plant picking](images/autoloot-cover.jpg)

# AutoLoot

**A free mod for Red Dead Redemption 1 on PC that loots bodies and picks plants for you when you go near them, on foot or on horseback.**

> **Beta, version 0.10.1.** This mod was called HorseLoot before. **Do not use version 0.10.0, it crashes the game.** Earlier versions never looted anything. This one turns on the game's own automatic use for bodies and plants, but it has not been confirmed in the game yet. Back up your saves, and please report what you find.

**[Download the latest version](../../releases/latest)**

For single player, made for the Steam version of the game. Works in the normal game and in Undead Nightmare.

## What it does

Loots bodies and picks plants when you go near them, without pressing anything.

- **On foot:** walk up to a body or a plant and it is taken as soon as the button hint would appear.
- **On horseback:** ride past and the mod asks the game to take it. The game may not allow that from the saddle. Then stop next to it: your character hops off, uses the game's own looting, and gets back on.
- It does nothing during a fight. On horseback it also waits until your weapon is put away.
- The game itself hands out the loot, so you get what you would normally get.
- It works on people and the undead, not on animals.

*The picture on this page is an illustration, not a screenshot.*

## Install

**Back up your saved games first.**

1. **Install RedHook 0.8.** It is free and this mod needs it. Get it from [the RedHook page](https://rdr2mods.com/files/file/473-redhook-scripthook) and follow the instructions there.
2. **Open your game folder**, the one with `RDR.exe` in it. In Steam: right-click the game, then *Manage* > *Browse local files*.
3. **Copy `AutoLoot.red` and `AutoLoot.ini` into that folder**, next to `RDR.exe`.

**Coming from HorseLoot?** Delete every file in the game folder whose name starts with `HorseLoot`, otherwise both run at the same time.

Then start the game as usual.

## Controls

| What it does | Keyboard | Controller |
|---|---|---|
| Switch it on or off | F7 | Hold both sticks in for about a second |

## Settings

The settings are in `AutoLoot.ini`, next to `RDR.exe`. Close the game, open the file in Notepad, change what you want, save it, and start the game again.

| Setting | What it does |
|---|---|
| `Enabled` | 1 = on, 0 = off |
| `HopOffWhenStopped` | 1 = hop off when you stop next to something, 0 = only loot from the saddle |
| `OnFoot` | 1 = also loot and pick when you walk up to something, 0 = only on horseback |
| `ControllerToggle` | 1 = holding both sticks switches it on or off, 0 = it doesn't |
| `KeyToggle` | The key, as a Windows key code (118 = F7) |
| `RangeCentimetres` | How far away it looks (450 = 4.5 metres) |

## Uninstall

Close the game and delete every file in the game folder whose name starts with `AutoLoot`. Leave RedHook in place if other mods use it.

## Questions and known limits

**Nothing got looted.**
Check that AutoLoot is switched on (F7), wait until any fight is over and walk, not run, right up to the body or plant. If it still does nothing, please report it with the `AutoLoot.log` file: this is the part that needs testing most.

**A crash message appears when I close the game.**
That comes from RedHook 0.8 itself, which can fail in the game's launcher while everything is shutting down. It happens after the game has closed. This mod cannot fix it from the outside.

**I clicked the sticks and my character did something else too.**
Clicking the sticks may also trigger the game's normal stick actions. Use F7 on the keyboard if that bothers you.

**Can I still earn achievements?**
Unknown. This has not been tested.

**Does it work online or with other versions of the game?**
It is for single player only and was made for the Steam version. With other versions it does nothing, and says so in `AutoLoot.log`.

**Something is wrong. How do I report it?**
Open an issue on this page. Say what you were doing and attach `AutoLoot.log`, which is in the game folder. Have a look through the file before you post it.

## See also

[MapMarkers](https://github.com/DiogoAlmMarques/rdr1-mapmarkers): the other mod in this pair. They work well together, and each works alone.

## Build from source

Only needed if you want to change the mod yourself.

1. Install Visual Studio 2022 Build Tools with the *Desktop development with C++* workload.
2. Get the MIT-licensed [RedHook SDK](https://github.com/K3rhos/RedHookSDK) by K3rhos.
3. Run `powershell -ExecutionPolicy Bypass -File build.ps1 -Sdk path\to\RedHookSDK`. The finished mod is in the `out` folder.

## Credits

- **K3rhos** for RedHook and the RedHook SDK
- **Foxxyyy** for MagicRDR, used for script research
- Mod by **Diogo Marques**, with code and pictures made with the help of AI

## Licence

[MIT](LICENSE). RedHook is a separate download with its own terms.

This project is not affiliated with Rockstar Games or Take-Two. All trademarks belong to their owners. No game files are included.
