# GTA 6 Expanded Weapon Icons

The gun icon at the top right of the HUD shows the attachments you actually fitted: scopes,
suppressors, grips, stocks, barrels, magazines. Unique guns show their own paint. Everything is drawn
in the style of the game's own icons.

![Guns with their fitted parts](docs/preview.png)

*Drawn by the mod's own code, outside the game.*

## Before you start

- You need a runner that loads `.asi` mods: Darner or Tequila. See [Does it work with my runner?](#does-it-work-with-my-runner)
- You need the Xbox Series X version of the game, build **1.0.2.1**.

On anything else the mod turns itself off and changes nothing.

## Which file?

| File | Unique guns |
| --- | --- |
| `ExpandedWeaponIcons.zip` | Shown in their own paint or wrap |
| `ExpandedWeaponIcons-normal-icons.zip` | Keep the normal gun icon |

Everything else is the same. Use one of them, not both. Get them from the [latest release](../../releases/latest).

## Install

1. **Close the game.**
2. Download one of the two zips from the [latest release](../../releases/latest) and open it. You need
   the file **`ExpandedWeaponIcons.asi`**.
3. Open your runner's `mods` folder:

   | Runner | How to open it |
   | --- | --- |
   | Darner | Press **Windows + R**, paste `%LOCALAPPDATA%\darner\mods` and press Enter |
   | Tequila | Open the `mods` folder next to `tequila-launcher.exe` |

   If there is no `mods` folder yet, make one in that place.
4. Drag `ExpandedWeaponIcons.asi` into that folder. Do not put it in a subfolder.
5. Start the game and take out a gun with an attachment on it.

**To update,** close the game and replace the old `ExpandedWeaponIcons.asi` with the new one.

**To remove it,** close the game and delete `ExpandedWeaponIcons.asi`. You can also delete the
`ExpandedWeaponIcons` folder next to it, which holds the log. Your saves are never touched.

## It doesn't show up

- A gun with only its standard parts keeps the game's own icon.
- Check that `ExpandedWeaponIcons.asi` is directly in the `mods` folder and that you restarted the game.
- Open `ExpandedWeaponIcons\ExpandedWeaponIcons.log` in the `mods` folder. It says how far the mod got and why it
  stopped. If there is no log, the game did not load the mod.

Still stuck? [Open an issue](../../issues) and attach the log.

## What it draws

- All 52 guns and 1,052 parts: 713 that go on top of the icon and 339 that take the place of
  something in it, such as another stock, handguard or barrel. Any mix of them works.
- All 118 unique guns in their own paint, with the parts they come with (main file only). Unique knives
  and bats are not drawn.
- About 90 parts are not drawn, because you would hardly see them: triggers, inner parts, and parts
  that look the same from the side.
- Only the icon at the top right. The weapon wheel still shows the game's own icons.

There are no settings.

## Does it work with my runner?

| Runner | Status |
| --- | --- |
| Tequila 1.1.0 | Works. 0.4.0 is tested in the game in Native mode: parts on top of the icon, swapped parts and unique guns. |
| Darner | Works. Parts on top of the icon are tested in the game with 0.2.0. Swapped parts and unique guns use the same file as on Tequila, but have not been seen in the game on Darner yet. |
| VODKA, Vodka Continued, Larp More Better | Not made for them yet. |
| PengVIn | No. It runs on Linux and this is a Windows mod. |

Only some of the 52 guns and 118 unique guns have been seen in the game. The file with normal icons is
built from the same code but has not been run in the game itself.

## How it works

Ten times a second the mod reads which parts are on the gun in hand. It adds one shape of its own to
the HUD panel that holds the gun icon, and draws the fitted parts there.

If only parts are fitted that go on top, the game's icon stays and the parts are drawn over it. If a
part takes the place of something in the icon, the mod draws the whole gun from separate pieces and
makes the game's icon transparent while that shows. It does so only once its own drawing has been
painted, and gives the icon back as soon as the drawing goes away.

A unique gun is known by the number of its paint, which is in the same list of parts. Its drawing takes
the place of the game's icon in the same way.

It hooks no function. It replaces one entry in the minimap's class table for its per-frame update, and
refuses to start if any function it uses does not hold the expected code. It writes no save data and
never changes your inventory.

`tools\build.ps1` also makes **WeaponProbe**, the log-only mod that found out what this needs. It draws nothing.

## Build it yourself

You need Visual Studio 2022 Build Tools with C++, and CMake 3.28 or newer. This also runs the tests:

    powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Config Release

The drawings, `gun_art.bin` and `gun_art_plain.bin` in `src\preview`, are **not in this repository**,
because they are made from the game's models and icons. The build needs both files. The scripts that make it are in `tools\art\pack`:

| Script | What it does |
| --- | --- |
| `sprite.py` | Cuts every gun into whole pieces, from the models and the game's icon |
| `pieces.py` | Turns the pieces into flat shapes |
| `skin.py`, `small.py`, `flat.py` | Cut the unique guns out of pictures of them and turn them into flat shapes |
| `pack.py` | Writes `gun_art.bin`, and `gun_art_plain.bin` without the unique guns |
| `check.py`, `whole.py`, `truth.py` | Compare the result with the approved art and with real loadouts in 3D |

The mod ends up in `build\Release\ExpandedWeaponIcons.asi`, and the one with normal icons in
`build\Release\normal-icons`. `tools\package.ps1` packs both into zips in `dist`,
and `tools\install-mod.ps1` copies it into Darner's `mods` folder (`-Probe` for the probe).

## Credits

This is an unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive.
