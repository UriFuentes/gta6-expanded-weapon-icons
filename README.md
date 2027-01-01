# GTA 6 Weapon Preview

The gun icon at the top right of the HUD shows the attachments you actually fitted: scopes,
suppressors, grips, stocks, barrels, magazines. Unique guns show their own paint. Everything is drawn
in the style of the game's own icons.

![Guns with their fitted parts](docs/preview.png)

*Drawn by the mod's own code, outside the game.*

## Before you start

- You need a runner that loads `.asi` mods. So far that is Darner. See [Does it work with my runner?](#does-it-work-with-my-runner)
- You need the Xbox Series X version of the game, build **1.0.2.1**.

On anything else the mod turns itself off and changes nothing.

## Which file?

| File | Unique guns |
| --- | --- |
| `WeaponPreview.zip` | Shown in their own paint or wrap |
| `WeaponPreview-normal-icons.zip` | Keep the normal gun icon |

Everything else is the same. Use one of them, not both.

## Install

1. **Close the game.**
2. Press **Windows + R**, paste `%LOCALAPPDATA%\darner\mods` and press Enter. If there is no `mods`
   folder yet, make one in `%LOCALAPPDATA%\darner`.
3. Drag `WeaponPreview.asi` into that folder. Do not put it in a subfolder.
4. Start the game and take out a gun with an attachment on it.

**To update,** close the game and replace the old `WeaponPreview.asi` with the new one.

**To remove it,** close the game and delete `WeaponPreview.asi`. You can also delete the
`WeaponPreview` folder next to it, which holds the log. Your saves are never touched.

## It doesn't show up

- A gun with only its standard parts keeps the game's own icon.
- Check that `WeaponPreview.asi` is directly in the `mods` folder and that you restarted the game.
- Open `WeaponPreview\WeaponPreview.log` in the `mods` folder. It says how far the mod got and why it
  stopped. If there is no log, the game did not load the mod.

## What it draws

- All 52 guns and 1,052 parts: 713 that go on top of the icon and 339 that take the place of
  something in it, such as another stock, handguard or barrel. Any mix of them works.
- All 118 unique guns in their own paint (main file only). A part you add to one is drawn on top, without
  paint. If you take off or swap a visible part it came with, or give it another wrap or frame colour,
  it shows as a normal gun with the parts that are on it. Unique knives and bats are not drawn.
- About 90 parts are not drawn, because you would hardly see them: triggers, inner parts, and parts
  that look the same from the side.
- Only the icon at the top right. The weapon wheel still shows the game's own icons.

There are no settings.

## Does it work with my runner?

| Runner | Status |
| --- | --- |
| Darner | Parts on top of the icon are tested in the game (0.2.0). Swapped parts (0.3.0) and unique guns (0.4.0) are not tested in the game yet. |
| Tequila | The same file loads and draws parts on top of the icon. The rest is not tested yet. |
| VODKA, Vodka Continued, Larp More Better | Not made for them yet. |
| PengVIn | No. It runs on Linux and this is a Windows mod. |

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

The mod ends up in `build\Release\WeaponPreview.asi`, and the one with normal icons in
`build\Release\normal-icons`. `tools\package.ps1` packs both into zips in `dist`,
and `tools\install-mod.ps1` copies it into Darner's `mods` folder (`-Probe` for the probe).

## Credits

This is an unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive.
