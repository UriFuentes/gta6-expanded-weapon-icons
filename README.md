# Weapon preview

Weapon icons that show the attachments you fitted, in the weapon wheel and at the top right of the
HUD, in the game's own icon style.

**WeaponPreview 0.2.0** draws the parts fitted to the gun in hand onto its picture in the HUD: 713
drawings for 50 of the 52 guns (the two grenade launchers have no add-on parts), several at once. Not
drawn yet: parts that take the place of something in the picture (339 drawings: most stocks and
handguards, some barrels), and anything in the weapon wheel. It only adds a drawing to the HUD; the inventory
and the save are not touched. Log: `%LOCALAPPDATA%\darner\mods\WeaponPreview\WeaponPreview.log`.

`src\preview\gun_art.bin` holds the drawings and becomes part of the .asi. It is made from the game's
models and pictures: neither is to be published. To make it again, in `tools\art\pack` with
`python -I`: `pack.py OUT TEX` (OUT gets gun_art.bin, TEX holds the game's icons), then `check.py OUT TEX`
(each part against the approved picture) and `combos.py OUT TEX build\Release\wp_tests.exe` (several
parts at once, drawn by the mod's own code; the last ones are `tools\art\combos0-2.png`).

# The probe

**WeaponProbe** is the log-only mod that found out what this needs. It draws nothing.

For the Darner runner and game build 1.0.2.1. On anything else it stays idle.

It writes to `%LOCALAPPDATA%\darner\mods\WeaponProbe\`:

- `WeaponProbe.log`: every gun with what is inside it, the parts on the gun in hand, and each place on
  screen where the name of a gun or part turns up ("picture?")
- `snapshot-NN.txt`: everything visible at that moment, with its raw data. Saved when much of the
  screen is new, shortly after the gun in hand changes, and when **F9** is pressed

## Test run

1. Start the game and load a save with at least one modified gun. Wait half a minute.
2. Take the modified gun in hand. Wait two seconds.
3. Switch to a gun without attachments. Wait two seconds, then switch back.
4. Open the weapon wheel and hold it for about three seconds with the modified gun highlighted. Press
   **F9** while it is open.
5. If a gun shop is near, add or remove one attachment.
6. Close the game.

Build and test: `powershell -File tools\build.ps1 -Config Release`. Install: `tools\install-mod.ps1`
(`-Probe` for the probe), remove: `tools\uninstall-mod.ps1`, both with the game closed.
