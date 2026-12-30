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
  a list: move past the fifth row and it scrolls; confirm on a row prints its
  number in the console; move below the last row to reach Back.
- Escape or the controller's B (East) button returns to the previous screen, and
  from the menu closes it. The window stays open.
- "UI size" switches the menu between two sizes, both fully on screen, at several
  window sizes and in fullscreen.
- Holding a direction while the menu closes does not move the sprite until the
  direction is pressed again.

## Closing
- These apply with the menu closed.
- The controller's Back (View) button closes the window.
- Escape closes the window.
- The window's close button closes it too.
