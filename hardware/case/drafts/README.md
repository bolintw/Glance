# Case drafts

Every case tried for the V3.1 board, in OpenSCAD. The ones in use are
[full_closed](../full_closed/), on the back of the frame, and
[frame_13x18](../frame_13x18/), inside it; these are the steps on the way
there, kept for reference.

| File | Case | Status |
|---|---|---|
| `glance_v31.scad` | The board's outline and parts, shared by every case | |
| `case_in_frame.scad` | A: an open tray for the board, inside the photo frame | Board only |
| `case_back_mount.scad` | B: a closed box for the board, on the back of the frame | Printed and fitted (2026-11-10); F grew out of it |
| `battery_drawer.scad` | D: a battery drawer under B | Replaced by E |
| `button_box.scad` | D: the LED button in a box of its own | Replaced by E |
| `case_one.scad` | E: two floors, the board over the battery | Dropped: the battery lifts the board past the FPC's reach |
| `case_flat.scad` | F: board, battery and button side by side | Printed as [full_closed](../full_closed/); this copy has changes not yet printed (open floor under the button, more lid posts over the battery, a finger hole in the lid) |
| `case_in_frame_battery.scad` | H: case A's open tray with a battery bay beside it, for inside the frame; a frame over the bay holds the pouch, the button plugs into EXT from outside | First print (2026-11-22) had two loose straps that slid off sideways, and a 1000 mAh bay 3 mm short; the second fitted the frame (2026-11-23), but its board arms, by the battery, were awkward to reach, so they moved to the FPC side, which fitted (2026-11-23); the frame over the bay was then raised 0.2 off the pouch, where it only went in by bending (not printed yet). Copied to [frame_13x18](../frame_13x18/) |
| `frame_13x18.scad` | The insert for a 13 × 18 cm box frame (IKEA RÖDALM): a printed mat with a pocket for the panel, and a back plate with the spacer printed on; case H sits in a window in the plate, or is printed as part of it; the LED button clamps into a 20 mm hole in the frame's back, with a jig to mark it | Mat, plate and H printed and fitted (2026-11-23), but with the frame leaning back the plate drifted off the mat and the panel dropped out of its pocket; four printed snap pins at the corners lock mat, panel and plate together. With the pins (2026-11-23) the panel stayed put and the stack goes together outside the frame, but the pocket was too tight for the panel to seat, so not every pin snapped, and the bridged recess for the pin heads sagged; now the pocket has 0.4 round the panel and 0.25 over it, the head recess is a 45-degree taper, the pins reach 0.25 past the block, and H sits 3.5 nearer the panel's FPC, which all fitted (2026-11-23). Copied, with an assembly guide, to [frame_13x18](../frame_13x18/); the button mount isn't printed yet |

Each file's header says how it goes together and how to export its STLs.
