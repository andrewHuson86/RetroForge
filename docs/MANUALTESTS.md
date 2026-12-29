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

## Closing
- The controller's Back (View) button closes the window.
- Escape closes the window.
- The window's close button closes it too.
