# Four-column editor display

The inherited full-height parameter renderer now draws four vertical columns at x=3,62,121,180 on the 240x240 LCD. Each has a horizontal value and unit, rotated counterclockwise parameter label (read bottom to top), vertical meter and horizontal K1..K4 footer. Use actual pixel face rotation, 2x if the name fits, 1x otherwise. Preserve header, footer, existing page navigation and per-column signature caching. A knob change need not redraw the other columns. No new framebuffer.

Unipolar: fill from bottom. Bipolar: fill from center, explicit zero marker. Enum: position marker when the inherited formatter identifies a named ratio. ON/OFF: two labeled segments. Text-only values: no misleading gauge. The portable grain model carries explicit bar types; the dedicated synthesis page binding and value formatting still need integration. The generic inherited parameter renderer is changed; mixer tables and dialogs are not. UI appearance is not yet checked on device or emulator.

Tests exercise geometry and bounds; compile-only FM1 build checks the actual renderer. This does not prove display readability or physical timing.
SYNTH accent: #FFD430 (RGB 255,212,48; RGB565 0xFEA6). Editable values, active columns, selection and cursor accent use this golden yellow. Neutral labels and backgrounds remain unchanged.
