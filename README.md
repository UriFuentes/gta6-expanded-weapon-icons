# GTA 6 Expanded Weapon Icons

The gun icon at the top right of the HUD and the guns on the weapon wheel show the attachments you
actually fitted: scopes, suppressors, grips, stocks, barrels, magazines. Unique guns show their own
paint. Everything is drawn in the style of the game's own icons.

![Expanded Weapon Icons: ten guns with their fitted parts and two unique guns in their own paint](docs/preview.png)

*Drawn by the mod's own code, outside the game.*

> **This mod is vibecoded.** The code and the drawings were made with AI (Claude). I test it in my own
> game, but not every gun, part and runner, so expect a bug here and there. Use it at your own risk, and
> please [open an issue](../../issues) if something looks wrong.

## Before you start

- You need a runner that loads `.asi` mods, such as Darner or Tequila. Native Linux launchers work too, but
  that is **experimental**. See [Does it work with my runner?](#does-it-work-with-my-runner)
- You need the Xbox Series X version of the game, build **1.0.2.1**.

On anything else the mod turns itself off and changes nothing.

## Which file?

| File | Unique guns |
| --- | --- |
| `ExpandedWeaponIcons.zip` | Shown in their own paint or wrap |
| `ExpandedWeaponIcons-normal-icons.zip` | Keep the normal gun icon |
| `ExpandedWeaponIcons-linux-experimental.zip` | Shown in their own paint or wrap. Only for the native Linux launchers PengVIn and nativ64, see [Linux](#linux-experimental) |

Everything else is the same. Use one of them, not more. Get them from the [latest release](../../releases/latest).

## Install

1. **Close the game.**
2. Download one of the first two zips from the [latest release](../../releases/latest) and open it. You need
   the file **`ExpandedWeaponIcons.asi`**.
3. Open your runner's `mods` folder:

   | Runner | How to open it |
   | --- | --- |
   | Darner | Press **Windows + R**, paste `%LOCALAPPDATA%\darner\mods` and press Enter |
   | Tequila | Open the `mods` folder next to `tequila-launcher.exe` |
   | Vodka Continued | In the launcher: **Mods > Folders > Open folder** |
   | Larp More Better | Open the `mods` folder next to `larp-launcher.exe` |

   If there is no `mods` folder yet, make one in that place.
4. Drag `ExpandedWeaponIcons.asi` into that folder. Do not put it in a subfolder.
5. Start the game and take out a gun with an attachment on it.

**To update,** close the game and replace the old `ExpandedWeaponIcons.asi` with the new one.

**To remove it,** close the game and delete `ExpandedWeaponIcons.asi`. You can also delete the
`ExpandedWeaponIcons` folder next to it, which holds the log. Your saves are never touched.

## Linux (experimental)

Linux support is new in 0.6.0 and **experimental**. An earlier build was seen in the game on PengVIn. The
released one has only been tested outside the game, so please [open an issue](../../issues) and say how it goes. The native version needs glibc 2.38 or newer, as in
Ubuntu 24.04.

| Launcher | What to do |
| --- | --- |
| PengVIn | Unpack `ExpandedWeaponIcons-linux-experimental.zip`, drag the folder `expanded-weapon-icons` into `~/.local/share/PengVIn/mods/` and switch the mod on under **Mods** |
| nativ64 | On the **Mods** page set Mods to **On**, click **Add mod...** and pick `ExpandedWeaponIcons-linux-experimental.zip` without unpacking it |
| Vodka, Vodka Continued, Larp More Better through Proton | Use the normal `ExpandedWeaponIcons.zip`, as in [Install](#install). Not tested in the game on Linux |

`INSTALL.txt` in the Linux zip also says where each launcher keeps the log. To build it yourself, see
[native/BUILD.md](native/BUILD.md).

## It doesn't show up

- A gun with only its standard parts keeps the game's own icon.
- Check that `ExpandedWeaponIcons.asi` is directly in the `mods` folder and that you restarted the game.
- Open `ExpandedWeaponIcons\ExpandedWeaponIcons.log` in the `mods` folder. It says how far the mod got and why it
  stopped. If there is no log, the game did not load the mod.

Still stuck? [Open an issue](../../issues) and attach the log.

## What it draws

- All 52 guns and 1,224 parts: 826 that go on top of the icon and 398 that take the place of
  something in it, such as another stock, handguard or barrel. Any mix of them works.
- All 118 unique guns in their own paint, with the parts they come with (main file only). Unique knives
  and bats are not drawn.
- About 60 parts are not drawn, nearly all because you would not see them: triggers, inner parts, and
  parts that look the same from the side.
- The icon at the top right, and from 0.5.0 the guns on the weapon wheel. Shops and menus still show the
  game's own icons.

There are no settings.

## Does it work with my runner?

| Runner | Status |
| --- | --- |
| Tequila 1.1.0 | Works. Tested in the game in Native mode: parts on top of the icon, swapped parts and unique guns, on the HUD and on the weapon wheel. |
| Darner | Works. Parts on top of the icon are tested in the game with 0.2.0. Swapped parts and unique guns use the same file as on Tequila, but have not been seen in the game on Darner yet. |
| Vodka Continued 1.1.5 | Made to work from 0.5.0, both Native and Legacy. Checked against its source code, not tested in the game yet. |
| Larp More Better 0.9.1 | Made to work from 0.5.0. Checked against its source code, not tested in the game yet. The mod may turn itself off if you switch on `LARP_RECOMP`, which is off normally. |
| VODKA (the original) | Should work from 0.5.0, the same way as Vodka Continued's Legacy mode. Not tested in the game yet. |
| PengVIn, nativ64 (native Linux) | **Experimental**, from 0.6.0, with [the Linux zip](#linux-experimental). An earlier build was seen in the game on PengVIn; this one is tested outside the game only, for both. |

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

On the weapon wheel it does the same for every gun that is up, mirrored, because the wheel shows the
guns from the other side. Guns that are not in your hand only exist in the inventory, so there the mod
goes by the parts marked as fitted. A unique gun has only one: the number of the set it came as, which
the art file turns into its parts. Three variants from the shops (Duval Signature ES9, Eris Fresh DSG,
Caminos Signature K17) are not in that file and stay plain on the wheel until you open it with one of
them in your hand, which is where the mod learns their parts. This has to happen again each time you
start the game, and has not been seen in the game yet.

The mod checks the marks against the gun in hand. If they do not agree, it goes by what it saw on that
gun in your hand; the other guns keep their icons. If it is not clear which of two guns of a kind is on the wheel, it leaves that icon
alone.

It hooks no function. It replaces three entries in the game's class tables: the per-frame updates of
the minimap and of the wheel, and the one for pictures being redrawn. Through that one it finds the
wheel, and draws the game's own picture transparent where the whole gun takes its place.
It refuses to start if any function it uses does not hold the expected code. It writes no save data and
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
| `missing_parts.py`, `merge_missing.py` | Find the model of each part the lists leave out, and add the new drawings to the rest |
| `skin.py`, `small.py`, `flat.py` | Cut the unique guns out of pictures of them and turn them into flat shapes |
| `zone_maps.py`, `paintable.py` | Find where each paint of the game goes and split the pieces there |
| `wraps.py`, `wrapped.py` | Turn the patterns of the wraps into flat shapes, and find where a wrap goes on each piece |
| `pack.py` | Writes `gun_art.bin`, and `gun_art_plain.bin` without the unique guns |
| `check.py`, `whole.py`, `truth.py` | Compare the result with the approved art and with real loadouts in 3D |
| `wheel.py` | Draws every gun as on the weapon wheel, beside the game's own pictures |

The mod ends up in `build\Release\ExpandedWeaponIcons.asi`, and the one with normal icons in
`build\Release\normal-icons`. `tools\package.ps1` packs both into zips in `dist`,
and `tools\install-mod.ps1` copies it into Darner's `mods` folder (`-Probe` for the probe).

## Credits

The Linux version and the wheel fixes of 0.6.0 are by **[mono-xanthum](https://github.com/mono-xanthum)**. Thank you!

**[LeonidaPedia](https://leonidapedia.wiki)** was the reference for the attachments and the unique guns.
Its [downloads](https://leonidapedia.wiki/downloads/) have the weapon and attachment models, the game's
icons, and the lists of which parts fit which gun, and its weapon pictures show the paint of every unique
gun. Thank you!

This is an unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive.
