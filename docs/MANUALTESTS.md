# Manual tests for retroforge_runtime.exe
Checks that need a window. Automated tests are run separately with CTest.

## Display
- The window shows a 320 × 180 logical scene with layered coloured rectangles and
  a transparent test sprite.
- Resize the window to several sizes and aspect ratios. The scene stays in
  proportion, pixel edges stay sharp and unused space is black letterboxing.
- F11 enters fullscreen and F11 again leaves it. The scene stays in proportion in
  both, and movement still works.

## Sprites and animation
- Along the ground, from left to right: an arrow pointing right, an arrow pointing
  left, a sprite near the middle that alternates between an arrow and a flag, an
  upright red flag, the same flag upside down (hanging below the ground line) and
  a large flag.
- The panel behind the large checkered sprite shows through its transparent areas.

## Input and movement
- WASD and the arrow keys move the checkered sprite, including diagonally.
- It accelerates and stops smoothly. Diagonals are not faster.
- It stops at all four screen edges and at the grey block, and slides along them
  when moving diagonally.
- Hold a movement key, Alt+Tab away, release it and return. No movement remains.

## Gamepad
- With a controller plugged in before start, and again plugging it in while
  running, the console says it connected. The d-pad and left stick move the
  sprite; slight stick drift does not. The keyboard keeps working.
- Unplug while holding a direction. The sprite stops and the console says it
  disconnected. Plug it in again and it moves the sprite again.
- Hold a direction, Alt+Tab away, release it and return. No movement remains.
- With two controllers, both move the sprite.

## Menu
- M or the controller's Start button opens a "Demo menu" that fades in, with
  Resume highlighted and marked by ">", and a small flag beside the title. M or
  Start again closes it.
- While it is open the checkered sprite does not move.
- W/S, the up and down arrows, the d-pad and the left stick move the highlight,
  wrapping at both ends.
- Enter, Space or the controller's A (South) button presses a button. Items opens
  the inventory (see below).
- Escape or the controller's B (East) button returns to the previous screen, and
  from the menu closes it. The window stays open.
- "UI size" switches the menu between two sizes, both fully on screen, at several
  window sizes and in fullscreen. The inventory screens always use the small size.
- Holding a direction while the menu closes does not move the sprite until the
  direction is pressed again.

## Standard menus
Run these after restarting the runtime. The console prints "Sound: ..." names.

- Menu, Title: the title screen fills the window, its icon alternates, and
  Continue is dimmed and skipped. M, Start and Escape do not close it.
- Credits and Back return to the title. Load game, confirm a slot: "Empty slot."
- Settings: confirm cycles Difficulty (starts at Normal) and Hints. Back and
  reopen: the values are kept.
- New game closes the menu and the sprite moves. M or Start now opens "Paused".
  Escape or Resume closes it.
- Pause, Save game, confirm slot 1: it reads "1 Save 1". Back, Load game, confirm
  it: the menu closes. Load an empty slot: it is refused and stays open.
- Pause, Quit to title: Continue is now enabled and closes the menu.
- Pause, Game over: up and down stop at the ends, and M and Escape do nothing.
  Quit to title returns to the title. Quit there closes the window.
- Repeat a few of these with a controller.

## Inventory and equipment
Run these in order after starting the runtime.

- Menu, Items: "Inventory" shows Weight 30/40, Stacks 7/8, Units 9. The list
  scrolls past the sixth row. Quantity, weight and description follow the
  highlight.
- Confirm on Apple, then Use: "Used.", one apple fewer and weight 29.
- Back, confirm on Armor, then Equip: "A requirement is not met." and nothing
  changes. Old key, Drop one: "Quest items cannot be dropped."
- Sword, Equip: you return to the list with "Equipped." and weight 24. Equipment
  shows it in the hand slot with worn weight 5. Confirm on it: "Unequipped." and
  the slot is empty. The sword is back in the inventory.
- Storage lists Rock x2. Confirm: it is refused as too heavy and stays.
- Back, confirm on the carried Rock, then Drop one. In Storage, confirm again:
  "Taken." and the storage list is empty.
- Confirm on Rope, then Store: "Stored." and it is listed in Storage.
- Escape goes back one screen at a time.
- Get a refusal (Old key, Drop one), close with M, then open Items again: no old
  message is shown. Likewise load an empty slot, press Escape and reopen Load
  game.

## Audio test tone
- Press T: the console says the tone is on and a steady, quiet 440 Hz tone
  plays from both speakers, without crackles or gaps. T again stops it.
- With the tone on, move the sprite, open the menu, resize the window, drag it
  by its title bar and toggle F11. The tone does not stutter or change pitch.
- Close the window while the tone plays. The sound stops and the runtime exits
  without hanging or an error.
- With every playback device disabled in Windows, start the runtime. It must
  still run and close normally. If it printed an audio error at start, T reports
  that audio is not initialized; otherwise T only changes the console message.

## Audio mixer
- Press Y several times quickly: short fading beeps overlap, alternating
  between the left and right speaker (the first is on the left).
- Press U: a quiet, low hum loops without clicks or gaps. U again stops it.
- With the hum and the T tone on, press Y: all are heard together, and moving
  the sprite, resizing or opening the menu does not disturb them.
- Close the window while the hum plays. The runtime exits without an error.

## Synthesizer
- Press I five times, about a second apart: each half-second A4 note sounds
  different, and the console names it: square, triangle, sawtooth, sine with
  vibrato (wavering pitch, longer fade), noise. A sixth press is square again.
- Press O three times: jump (rising), laser (falling fast), explosion (noise
  getting lower).
- Press I or O quickly while moving and with the hum on: sounds overlap without
  dropouts.

## Music sequencer
- Press P: a bass line plays alone for two bars (4 seconds), then a melody joins
  it. Bass is more to the left, melody to the right.
- Let it run for 30 seconds: the four-bar section repeats with no gap, click-like
  stumble or drift, and the two-bar opening does not return.
- Press L: the song speeds up, then slows, then returns to the first speed, at
  the same pitch each time.
- Press P to pause, wait, and press P again: it goes silent and then continues
  from the same place. Press K: it stops; P starts again from the opening.
- While music plays, press Y, I and O and move the sprite: the music does not
  stutter. Close the window: the runtime exits without an error.

## Music transitions and effects
Start with K, then P. Each step applies while the music plays.
- Press N: at the next bar line the music crossfades over one second to a
  higher version, which starts from its opening. N again goes back.
- Press N, then B within the same bar: nothing switches.
- Press G repeatedly: low-pass (muffled), echo, reverb, distortion, retro crush
  (grainy), then off (clean again). Y beeps stay unprocessed. A click at a
  change is expected.
- Press V: faster and higher, then slower and lower, then normal.
- After the melody has joined, press C: one bar repeats. C again restores the
  four-bar loop.
- Press H: the music fades out over two seconds and stops. P restarts it.

## Gameplay audio (Phase 18.6)
The runtime does not run audio events yet, so there is nothing new to try. Repeat
the Music sequencer and Music transitions checks: N and P must behave as before.

## Closing
- These apply with the menu closed.
- The controller's Back (View) button closes the window.
- Escape closes the window.
- The window's close button closes it too.

## Save games
- Nothing to check yet: the runtime does not save or load (the Save and Load
  menus remain demo only). Saving is covered by CTest.

## Editor application (Phase 19.1)
Launch `build\\editors\\app\\Release\\retroforge_editor.exe`. First copy the `samples`
folder somewhere outside the repository and edit the copy.
- The window has a menu bar, toolbar and the Assets, Preview, Inspector, Log and
  Errors panels. Panels can be dragged to new docks, closed and reopened from
  View; Reset layout restores them.
- Open (Ctrl+O) shows a folder dialog. Choosing the copy lists its assets and
  Errors says there are no problems. Cancelling the dialog changes nothing.
- Filtering for `grass` leaves the Grass sprite and tile.
- Selecting the Grass sprite shows its ID, name, dependency and a rectangle
  preview that the zoom slider resizes.
- Change the name and press Tab: the list shows `*`. Ctrl+S removes it and the
  file holds the new name. Undo restores the old name, Redo the new one.
- Type a new name and, without leaving the field, click another asset: the edit
  stays on the first asset.
- Clear a name and press Tab: the old name returns and Log shows an error.
- With an unsaved change, closing the window asks Save all, Discard or Cancel.
- Restart: File > Open recent lists the folder; panel layout and UI scale remain.
- Open a folder without `retroforge.project.json`: Log shows an error and the
  current project stays open.
- The text stays sharp and readable at Windows display scaling above 100%.

Texture image files (Phase 20.1), in the copy:
- In `tiles\tileset.texture.json`, add `"texture": {"file": "tiles/tileset.png"}`
  after `dependencies` (with a comma) and reopen: Errors warns that the image is
  missing.
- Save any text file as `tiles\tileset.png` and reopen: Errors reports that it is
  not a PNG. Replace it with a real PNG and reopen: the finding is gone.

Image preview (Phase 20.1), in the copy, with `texture.file` set as above and a
real PNG of at least 32x32 pixels saved as `tiles\tileset.png`:
- Selecting Sample tileset shows the whole image, its size and a zoom slider.
- Selecting the Grass sprite shows the top left 16x16 pixels, sharp when zoomed.
- With the project open, overwrite the PNG with a different one: the preview
  changes without reopening.
- Replace it with a PNG smaller than 16x16: the Grass preview shows a rectangle
  and says the source rectangle does not fit.
- Remove the PNG: the preview says the image file is not found.

Import and remove (Phase 20.1), in the copy:
- File > Import PNG... opens a file dialog. Choosing a PNG asks for a path,
  starting at `textures/<name>.png`. Import adds and selects the texture, and
  its image is previewed. Cancel changes nothing.
- Importing to the same path again reports that a file already has it and keeps
  the dialog open.
- Remove asset... in the Inspector asks first. Delete removes the texture from
  the list and deletes its `.texture.json`; the PNG stays.
- Removing the Grass sprite is refused: Log names the asset that depends on it.
- With an unsaved change, Import PNG... and Remove asset... are disabled.

Kind filter and duplicates (Phase 20.1), in the copy. First copy
`tiles\\grass.sprite.json` to `tiles\\grass_copy.sprite.json`, change the ID in
the copy's `asset.id` to any unused UUID, and reopen:
- Kind lists All kinds and each kind in the project. Choosing `sprite` lists only
  sprites, and the text filter narrows that further.
- Duplicates only, with Kind `sprite` and filter `grass`, shows the two Grass
  sprites under both Same name and kind and Same content. Clicking either entry
  selects that file.
- Rename one of them and press Tab: the Same name and kind group goes, Same
  content stays. Undo brings the group back.
- A filter that matches nothing says no duplicates match.
- Open another project while a Kind is chosen that it lacks: Kind shows All kinds.

Dependents (Phase 20.1), in the copy:
- Selecting the Grass sprite shows Used by in the Inspector with `sprite: Grass`
  (the tile). Clicking it selects the tile.
- The tile's Used by lists the assets that depend on it, or says none does.

Shared widgets (Phase 19.7). Before opening the copy, also copy
`tests\data\terrain_blink.animation.json` into it.
- In the copy, change the dependency `asset_id` in `tiles\grass.tile.json` to the
  mud tile's ID (`00000000-0000-4000-9000-000000000021`) and reopen the project:
  Errors reports the wrong reference. Restore it before continuing.
- Selecting Terrain blink shows the preview switching between the grass and mud
  sprite layouts every half second. Restart returns to frame 1.
- Copy beside an asset's ID puts the ID on the clipboard.
- Clicking a dependency (for example on the Grass tile) selects that asset.
- With no project open, Open path is disabled for a folder without
  `retroforge.project.json` and enabled for the copy.
