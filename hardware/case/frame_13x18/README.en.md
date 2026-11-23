# Frame insert: IKEA RÖDALM 13 × 18

[繁體中文](README.md) | **English**

Glance's e-paper panel, board and battery in an IKEA RÖDALM 13 × 18 cm frame, hung landscape. Every part is 3D-printed, with no screws and no glue: four printed pins lock the mat, the panel and the back plate into one piece, and the board and the battery clip into case H on the back plate.

![Exploded view, from the bottom up: pins, mat, e-paper panel, back plate (with case H), filler, battery, board, battery cover](images/en/00.webp)

From the bottom up is the order they go together. The orange parts on case H are the two spring arms that hold the board.

## What you need

| Printed part | File |
|---|---|
| Mat | [`mat.stl`](mat.stl) |
| Pins (6 on the plate: 4 used, 2 spare) | [`pins.stl`](pins.stl) |
| Back plate, with case H | [`plate_with_h.stl`](plate_with_h.stl) |
| Or: back plate with a window, and case H on its own | [`plate_window.stl`](plate_window.stl) + [`h_base.stl`](h_base.stl) |
| Filler for a 1000 mAh battery | [`filler_1000.stl`](filler_1000.stl) |
| Battery cover | [`battery_cover.stl`](battery_cover.stl) |

And:

- An IKEA RÖDALM 13 × 18 frame (its celluloid sheet and back are used)
- A 7.5" e-paper panel (170 × 111 mm)
- A Glance board (V3.1)
- A 1000 mAh LiPo cell (55 × 34 × 6 mm, JST PH 2.0 plug)

### Printing

- The mat face down: the side on the bed is the side you see, and a textured plate makes it look like card.
- The back plate, case H and the filler floor down; the pins lying flat, so their legs bend along the layers and don't snap.
- No supports. PLA works for the pins; PETG lasts longer.

## Putting it together

The pictures show the parts lying on a table: the panel display face down, its FPC on the side nearest you. Orange arrows are what to do in each step. Everything goes together on the table first, and only then into the frame: pressed inside the frame, the panel has nothing under its middle and can dent.

### On the table, on a soft cloth

#### 1. Pins into the mat's corners

![The mat front up, a pin going into each corner](images/en/01.webp)

With the mat front up, push a pin into the square hole at each corner from the front. Its head drops into the tapered recess, flush with the front, its long side along the recess. The frame's lip hides the heads.

> **Do all of it on a flat table, on a clean soft cloth** (a lens cloth, say). Once the panel lies display face down in the next step, the cloth holds up its middle, so it doesn't dent when you press in the battery and the board later.

#### 2. Turn it over, panel in

![Turned over, the panel goes display face down into the pocket, its FPC at the bottom edge](images/en/02.webp)

Turn the mat over, pin legs up. Lay the panel display face down in the pocket in the middle, its FPC edge at the notch in the bottom edge. It should drop in flat all over; if it doesn't, stop and check the FPC is in the notch.

#### 3. FPC through the back plate, plate on and pressed home

![The FPC through the back plate's slot, the plate on, its corners pressed until the pins snap](images/en/03.webp)

Thread the FPC out through the slot at the back plate's bottom edge, then lay the plate on, the four pins in the square holes in its corners. Press it down one corner at a time until each pin's legs come through and spring open. Press the corners, not the middle: the panel is under it. The mat, the panel and the plate are now one piece and don't come apart when you pick them up.

#### 4. The 1000 mAh filler into the battery bay

![The 1000 mAh filler going into the battery bay](images/en/04.webp)

Put the filler in the bay at the top. It takes up the spare room, leaving the battery's place (at the far end, on the board's side) and a gap along the bottom edge for the lead to run to the USB end. With case H printed on its own, drop its base into the plate's window first.

#### 5. Battery in, lead tidied

![The battery in the bay, its lead end to the left](images/en/05.webp)

Put the battery in the place the filler leaves, lead end towards the USB end. Run the lead along the gap at the bottom edge to the USB end, out of the bay's bottom-left corner, to beside the BAT socket at the board's top left. Leave the plug out until the board is in.

#### 6. Battery cover on

![One end of the battery cover tilted under an eave, the other pressed down past the arms](images/en/06.webp)

Hold the cover at an angle, tuck its USB end under the eave on that wall, then press the other end down past the two spring arms. To take it out, push the two arms outwards and lift that end.

#### 7. Board in

![The board's antenna edge under the eaves first, the FPC-side arms spread to let it down](images/en/07.webp)

Hold the board at an angle and tuck its ESP32 module (antenna) edge under the two eaves on the battery side. Then spread the two spring arms on the FPC side outwards with your fingers, let the board down flat, and let go of the arms so they hook over its edge.

> **Don't press the board down hard**: the panel is right under the plate. Spread the arms instead.

#### 8. Panel FPC in

![The FPC going into the board's connector](images/en/08.webp)

Lift the latch on the board's FPC connector, push the FPC in flat all the way, and press the latch back down. The FPC has a little slack and bows up slightly; it needn't be straight.

#### 9. Battery plugged in

![The battery plug going into the BAT socket](images/en/09.webp)

Plug the battery into the BAT socket at the board's top left. Glance starts up and the screen refreshes once.

### Into the frame, last

#### 10. Frame face down, only the celluloid left in

![The frame face down, with only its celluloid sheet in it](images/en/10.webp)

Open the back and take out the card and the spacer that came with the frame, leaving only the celluloid sheet at the front.

#### 11. The whole stack in

![The stack going into the frame](images/en/11.webp)

Board up, lay the whole stack on the celluloid. Hold it by the back plate's outer wall, not by the board or the battery.

#### 12. Back on

![The IKEA back on, its tabs bent back down](images/en/12.webp)

Put IKEA's back on and press the tabs round its edges back down.

### External button

The button mount, in the back's top-right corner, is still being tried; this step comes once it's settled.

## Taking it apart

- **The board:** unplug the battery and the FPC, spread the two arms on the FPC side, lift that edge, and slide the board out from under the eaves.
- **The battery cover:** push the two arms outwards and lift that end.
- **The mat and the back plate:** take the stack out of the frame, pinch each pin's two legs from behind and push it out forwards. Pins loosen after being taken out many times; print a new one.

## Status

Printed and fitted in the frame (2026-11-23): the mat, the pins, the back plate with case H, and the filler. The battery cover here has its ribs 0.2 mm higher off the pouch than the one printed, which was tight enough that it only went in by bending; this one hasn't been printed yet. The button mount is still being tried, so its STLs aren't here yet.

## Sources

OpenSCAD sources: [`frame_13x18.scad`](frame_13x18.scad) (the mat, the back plate and the pins), which uses [`case_in_frame_battery.scad`](case_in_frame_battery.scad) (case H, the filler and the battery cover) and [`glance_v31.scad`](glance_v31.scad) (the board's outline). Each file's header gives the dimensions, how it goes together and how to export its STLs, for example:

```
openscad -o mat.stl -D 'part="mat"' frame_13x18.scad
openscad -o battery_cover.stl -D 'part="frame"' case_in_frame_battery.scad
```

This folder has the version in use (see Status for what has been printed); later changes go in [`../drafts/`](../drafts/).
