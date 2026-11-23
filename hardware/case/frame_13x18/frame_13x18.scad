// The insert for a 13 x 18 cm box frame (IKEA RÖDALM), in place of the
// hand-cut cards: the panel sits in a pocket on the back of a printed mat,
// and a printed back plate covers it, with the frame's spacer printed on as
// a wall round its edge. Case H holds the board and the battery behind the
// plate, its floor straight against the panel's back.
//
// From the front, in the frame (in mm):
//   celluloid 0.65 | mat 1.0 | panel 1.35 (+0.15) | plate 1.2 + case H 10.35 | back 2.35
// The frame holds 16.2 between its front lip and the back's clips, so the
// insert has 13.2 and case H's sockets stop 0.35 short of the back.
//
// Coordinates: as seen from the back, X along the frame's width, Y up, Z
// from the celluloid's back face toward the frame's back. The frame hangs
// landscape, the panel's FPC at the bottom.
//
// Two plates:
//   plate_window  a window where case H goes, so H prints on its own and
//                 drops in (and moves to another frame's plate)
//   plate_with_h  case H's base printed as part of the plate
//
// The FPC leaves the panel's bottom edge, folds straight back through a
// slot in the plate and runs up to the board's connector.
//
// Four printed pins lock the mat, the panel and the plate into one piece
// before it goes in the frame, so the panel can't slip out of its pocket
// when the frame leans back. Each goes in from the mat's front at a corner
// (its head in a 45-degree recess, hidden behind the frame's lip), through a block in the
// plate's corner, and its split end snaps open behind the block. To take
// one out, pinch its two legs from behind and push it forward. Pins wear;
// print spares.
//
// The LED button (Omten TSD1265) goes in the frame's back, in the top-right
// corner seen from behind: a cup inside the back holds it, and its threaded
// tube comes out through a 20 mm hole, where a ring screws on from outside
// and clamps the back between them. Only the white square and the cap show
// through the ring. A jig hooked over the back's corner marks the hole's
// centre. Solder the wires on first; they lie in a slot down the cup's side.
//
// Print the mat face down (the face you see on the bed; a textured plate
// looks like card), the plates floor down, the cup floor down, the ring and
// the jig face down, the pins lying flat (so their legs bend along the
// layers). No supports.
//
//   openscad -o mat.stl          -D 'part="mat"'          frame_13x18.scad
//   openscad -o plate_window.stl -D 'part="plate_window"' frame_13x18.scad
//   openscad -o plate_with_h.stl -D 'part="plate_with_h"' frame_13x18.scad
//   openscad -o button_cup.stl   -D 'part="button_cup"'   frame_13x18.scad
//   openscad -o button_ring.stl  -D 'part="button_ring"'  frame_13x18.scad
//   openscad -o button_jig.stl   -D 'part="button_jig"'   frame_13x18.scad
//   openscad -o pins.stl         -D 'part="pins"'         frame_13x18.scad

use <case_in_frame_battery.scad>
include <glance_v31.scad>

// --- The frame (measured 2026-11-23) ---

rabbet = [182, 132];      // the inside of the frame, where the card goes
window = [167.5, 118];    // the front opening, assumed centred
depth = 16.2;             // front lip to the back's clips
celluloid_t = 0.65;
back_t = 2.35;
room = depth - celluloid_t - back_t;   // 13.2 for the insert

// --- The panel (measured) ---

panel = [170, 111];
panel_t = 1.35;
// Active area from the panel's edges, seen from the front.
act_side = 3.5;   // left, right, top
act_bottom = 10;
fpc_from_left = 76.5;   // seen from the front
fpc_w = 15;
fpc_len = 29;           // past the panel's edge

// --- The insert ---

edge = 0.3;          // short of the frame's inside on each side
mat_t = 1.0;
mat_inset = 0.5;     // the mat covers this much of the active area, so its edge never shows, even with the panel to one side of its pocket
mat_bevel = true;    // a 45-degree cut round the opening, like a card mat's
pocket_gap = 0.4;    // round the panel (0.2 was too tight in the first print, 2026-11-23)
pocket_t = panel_t + 0.25;
plate_t = 1.2;       // case H's floor is as thick, and lies in the plate's plane
wall_w = 3.0;        // the printed spacer
z_plate = mat_t + pocket_t;
z_top = room;        // the wall's top meets the frame's back

// The active area centred in the frame's window; the panel sits round it.
act = [panel[0] - 2 * act_side, panel[1] - act_side - act_bottom];
act0 = (rabbet - act) / 2;                       // its corner, as seen from the back (Y up)
panel0 = [act0[0] - act_side, act0[1] - act_bottom];   // the FPC edge is at the bottom
// Seen from the back the FPC is fpc_from_left from the panel's right edge.
fpc_x = panel0[0] + panel[0] - fpc_from_left - fpc_w;

// Case H on the plate: its board's FPC connector straight above the FPC.
h_x = fpc_x + fpc_w / 2 - (fpc_span[0] + fpc_span[1]) / 2;
h_y = panel0[1] + 10;     // the board's FPC edge above the panel's (13.5 left the FPC just long enough)
h_gap = 0.3;              // round case H in the plate's window

// The FPC's slot in the plate: from the wall to past the panel's edge.
fpc_slot = [[fpc_x - 1, wall_w + edge], [fpc_x + fpc_w + 1, panel0[1] + 2.5]];

// FPC used: out of the panel's edge, folded back up to the board's top, then
// along to the connector's latch (about 4 into the board).
board_top_z = z_plate + 1.2 + 2.5 + pcb_t;
fpc_used = 1.5 + (board_top_z + 0.3 - (mat_t + panel_t)) + (h_y + 4 - (panel0[1] - 1.5));

// --- The pins at the corners ---

pin_from_edge = 4;       // each pin's centre from both edges; its head stays inside the frame's lip
pin_w = 3.0;             // square shank
pin_head = 5.5;          // across the legs at its face; its sides taper at 45 degrees to the shank,
                         // and so does its recess in the mat, which then prints without a bridge
pin_head_d = (pin_head - pin_w) / 2;
recess_clr = 0.15;       // across, each side: the head sits this much below the mat's face
pin_slot = [1.0, 1.5];   // the gap between the legs, and where it starts from the head's face
pin_barb = 0.45;         // each leg's catch
pin_hole = pin_w + 0.25; // square, through the mat and the block
block = 7.5;             // the plate's corner block, from the frame's edge
block_top = 8.0;         // the catch face, from the mat's front
pin_seat = recess_clr;   // the head's face below the mat's
// The barbs' catch face along the pin: 0.25 past the block, so they snap
// over even if the panel holds the mat off the plate a little. The pins only
// keep the two from parting; the pocket (1.6 deep) keeps the panel in.
pin_catch = block_top - pin_seat + 0.25;
pin_len = pin_catch + 1.3;
pin_c = [for (x = [pin_from_edge, rabbet[0] - pin_from_edge], y = [pin_from_edge, rabbet[1] - pin_from_edge]) [x, y]];
// Each leg bends by pin_barb over the slot's length: strain about 1.5 t d / L^2.
pin_strain = 1.5 * ((pin_w - pin_slot[0]) / 2) * pin_barb / pow(pin_catch - pin_slot[1], 2);

// --- The button, in the frame's back ---

btn_from_edge = 18;      // the hole's centre from the back's right and top edges, seen from behind
btn_c = [rabbet[0] - btn_from_edge, rabbet[1] - btn_from_edge];
hole_d = 20;
// TSD1265, from its drawing (as in button_box.scad).
b_w = 12;  b_base_h = 3.8;  b_white_w = 7.9;  b_white_h = 6.5;  b_h = 10.05;  b_cap_d = 8.3;
b_tabs = 15.1;           // the LED tabs' span along Y, on top of the black base
z_in = room;             // the back's inside face
z_out = room + back_t;
z_b = z_in - b_base_h;   // the body's bottom: the black base's top against the back
fit = 0.15;
cup_r = 10.4;            // the cup's outside
cup_wall = 1.8;
flange = [13, 1.2];      // radius, thickness: against the back's inside
floor_z = z_plate + plate_t + 0.3;
floor_t = 1.2;
tube_r = [8.0, 9.0];     // inside, outside (the thread's root)
thread = [0.7, 1.2];     // depth, pitch
ring = [13, 2.6, 0.6];   // radius, thickness, lip over the tube
ring_hole = 9.5;         // the lip's opening, round the cap
thread_clr = 0.3;
tube_top = z_out + ring[1] - ring[2] - 0.1;
wire_slot = 3.4;         // down the cup's -X side (toward the board), open at the top

// --- Helpers ---

module rr(a, b, r) { translate(a) offset(r = r) offset(delta = -r) square(b - a); }
module outline() { rr([edge, edge], rabbet - [edge, edge], 0.8); }
module h_outline(grow) { translate([h_x, h_y]) offset(delta = grow) h_outline2d(); }

// --- Parts ---

module mat() {
    color("#f3eee4") difference() {
        union() {
            linear_extrude(mat_t) outline();
            // The pocket's rim, round the panel.
            translate([0, 0, mat_t - 0.01]) linear_extrude(pocket_t + 0.01) difference() {
                outline();
                translate(panel0 - [pocket_gap, pocket_gap]) square(panel + 2 * [pocket_gap, pocket_gap]);
            }
        }
        // The opening, cut at 45 degrees from the front when mat_bevel.
        o0 = act0 + [mat_inset, mat_inset];
        o1 = act0 + act - [mat_inset, mat_inset];
        b = mat_bevel ? mat_t : 0;
        hull() {
            translate([o0[0] - b, o0[1] - b, -1]) cube([o1[0] - o0[0] + 2 * b, o1[1] - o0[1] + 2 * b, 1.01]);
            translate([o0[0], o0[1], mat_t]) cube([o1[0] - o0[0], o1[1] - o0[1], 0.01]);
        }
        // The FPC's way out through the rim.
        translate([fpc_x - 1, -1, mat_t]) cube([fpc_w + 2, panel0[1] + 1.5, 10]);
        // The pins: a square hole each, and a recess for the head in the front,
        // its sides at 45 degrees (no bridge over it).
        for (c = pin_c) translate([c[0], c[1], 0]) {
            translate([-pin_hole / 2, -pin_hole / 2, -1]) cube([pin_hole, pin_hole, 10]);
            rw = pin_head / 2 + recess_clr;
            hull() {
                translate([-rw - 1, -pin_hole / 2, -1]) cube([2 * rw + 2, pin_hole, 1]);
                translate([-pin_hole / 2, -pin_hole / 2, rw - pin_hole / 2 - 0.01]) cube([pin_hole, pin_hole, 0.01]);
            }
        }
    }
}

module plate(with_h) {
    color("#9575cd") difference() {
        union() {
            translate([0, 0, z_plate]) linear_extrude(plate_t) outline();
            translate([0, 0, z_plate]) linear_extrude(z_top - z_plate) difference() {
                outline();
                offset(delta = -wall_w) outline();
            }
            // A solid block in each corner for a pin.
            translate([0, 0, z_plate]) linear_extrude(block_top - z_plate) intersection() {
                outline();
                for (c = pin_c) translate([c[0] < rabbet[0] / 2 ? 0 : rabbet[0] - block, c[1] < rabbet[1] / 2 ? 0 : rabbet[1] - block]) square(block);
            }
        }
        translate([fpc_slot[0][0], fpc_slot[0][1], -1]) cube([fpc_slot[1][0] - fpc_slot[0][0], fpc_slot[1][1] - fpc_slot[0][1], 30]);
        for (c = pin_c) {
            translate([c[0] - pin_hole / 2, c[1] - pin_hole / 2, -1]) cube([pin_hole, pin_hole, 30]);
            // Room behind the block for the legs to spread and for fingers to pinch them.
            translate([c[0] < rabbet[0] / 2 ? -1 : rabbet[0] - block, c[1] < rabbet[1] / 2 ? -1 : rabbet[1] - block, block_top])
                cube([block + 1, block + 1, 30]);
        }
        translate([0, 0, -1]) linear_extrude(30) h_outline(with_h ? -0.01 : h_gap);
        // Room for case H's FPC-side arms to swing out.
        translate([h_x, h_y, -1]) linear_extrude(30) h_arm_room2d();
    }
    if (with_h) translate([h_x, h_y, z_plate]) h_base();
}

// The pin's outline, lying flat: X along the pin from the head's face, Y
// across the legs. Extruded pin_w thick.
module pin_2d() {
    w = pin_w / 2;  g = pin_slot[0] / 2;  b = w + pin_barb;  t = pin_len;  h = pin_head / 2;
    difference() {
        polygon([[0, -h], [pin_head_d, -w],
                 [pin_catch, -w], [pin_catch + 0.05, -b], [pin_catch + 0.35, -b], [t, -(g + 0.35)],
                 [t, g + 0.35], [pin_catch + 0.35, b], [pin_catch + 0.05, b], [pin_catch, w],
                 [pin_head_d, w], [0, h]]);
        translate([pin_slot[1], -g]) square([t, 2 * g]);
    }
}
module pin_print() { color("#e65100") linear_extrude(pin_w) pin_2d(); }
// In place: head seated in its recess, legs across X.
module pin_in_place(c) {
    color("#e65100") translate([c[0], c[1], pin_seat]) rotate([0, -90, 0]) rotate([90, 0, 0])
        translate([0, 0, -pin_w / 2]) linear_extrude(pin_w) pin_2d();
}

// A wobble thread: a circle off-centre by half the depth, twisted once per pitch.
module thread_solid(r_major, h, grow = 0) {
    e = thread[0] / 2;
    linear_extrude(h, twist = -360 * h / thread[1], slices = ceil(h / thread[1] * 24), convexity = 4)
        translate([e, 0]) circle(r = r_major - e + grow, $fn = 64);
}

// In place: the black base's top against the back's inside face.
module button_cup() {
    color("#6a8caf") translate([btn_c[0], btn_c[1], 0]) difference() {
        union() {
            translate([0, 0, floor_z]) cylinder(r = cup_r, h = z_in - floor_z, $fn = 72);
            translate([0, 0, z_in - flange[1]]) cylinder(r = flange[0], h = flange[1], $fn = 72);
            translate([0, 0, z_in - 0.01]) {
                cylinder(r = tube_r[1], h = tube_top - z_in + 0.01, $fn = 72);
                thread_solid(tube_r[1] + thread[0], tube_top - z_in + 0.01);
            }
        }
        // Under the body: legs, solder, wires.
        translate([0, 0, floor_z + floor_t]) cylinder(r = cup_r - cup_wall, h = z_b - floor_z - floor_t + 0.01, $fn = 72);
        // The black base, and the LED legs down its Y sides.
        translate([-(b_w / 2 + fit), -(b_w / 2 + fit), z_b]) cube([b_w + 2 * fit, b_w + 2 * fit, 20]);
        translate([-1.3, -(b_tabs / 2 + 0.4), floor_z + floor_t]) cube([2.6, b_tabs + 0.8, 20]);
        // Inside the tube: the tabs and the white square.
        translate([0, 0, z_in - 0.5]) cylinder(r = tube_r[0], h = 20, $fn = 72);
        // The wires' way out, toward the board.
        translate([-cup_r - flange[0], -wire_slot / 2, floor_z + floor_t]) cube([flange[0] + cup_r, wire_slot, 20]);
    }
    // Posts under the body's corners, clear of the legs.
    color("#6a8caf") for (sx = [-1, 1], sy = [-1, 1])
        translate([btn_c[0] + sx * 5.25 - 0.75, btn_c[1] + sy * 5.25 - 0.75, floor_z + floor_t - 0.01]) cube([1.5, 1.5, z_b - floor_z - floor_t + 0.01]);
}

// In place on the back's outside face.
module button_ring() {
    color("#5c6bc0") translate([btn_c[0], btn_c[1], z_out]) difference() {
        cylinder(r = ring[0], h = ring[1], $fn = 96);
        translate([0, 0, -0.01]) thread_solid(tube_r[1] + thread[0], ring[1] - ring[2] + 0.01, thread_clr);
        translate([0, 0, -0.01]) cylinder(r = tube_r[1] + thread_clr, h = ring[1] - ring[2] + 0.01, $fn = 72);
        cylinder(d = ring_hole, h = 10, center = true, $fn = 64);
        // A grip round the edge.
        for (a = [0 : 15 : 359]) rotate(a) translate([ring[0], 0, -1]) cylinder(r = 0.6, h = ring[1] + 2, $fn = 12);
    }
}

// Hooked over the back's top-right corner, seen from behind: a 1.6 plate
// with a lip down each edge, and a 2.5 hole at the centre for a pilot drill.
module button_jig() {
    s = 40;
    color("#ef6c00") translate([0, 0, z_out]) difference() {
        union() {
            translate([rabbet[0] - s, rabbet[1] - s, 0]) cube([s, s, 1.6]);
            translate([rabbet[0], rabbet[1] - s, -back_t]) cube([1.6, s, back_t + 1.6]);
            translate([rabbet[0] - s, rabbet[1], -back_t]) cube([s + 1.6, 1.6, back_t + 1.6]);
        }
        translate([btn_c[0], btn_c[1], -5]) cylinder(d = 2.5, h = 10, $fn = 24);
        // The hole's outline, scored on top.
        translate([btn_c[0], btn_c[1], 1.2]) difference() { cylinder(d = hole_d + 0.6, h = 1, $fn = 96); translate([0, 0, -1]) cylinder(d = hole_d, h = 3, $fn = 96); }
    }
}

module button_model() {
    translate([btn_c[0], btn_c[1], z_b]) {
        color("#333") translate([-b_w / 2, -b_w / 2, 0]) cube([b_w, b_w, b_base_h]);
        color("#bdbdbd") translate([-0.9, -b_tabs / 2, b_base_h]) cube([1.8, b_tabs, 0.5]);
        color("#eee") translate([-b_white_w / 2, -b_white_w / 2, 0]) cube([b_white_w, b_white_w, b_white_h]);
        color("#fafafa") cylinder(d = b_cap_d, h = b_h, $fn = 48);
    }
}

module back_model() {
    color("#a1887f", 0.5) translate([0, 0, z_in]) difference() {
        linear_extrude(back_t) outline();
        translate([btn_c[0], btn_c[1], -1]) cylinder(d = hole_d, h = back_t + 2, $fn = 72);
    }
}

module panel_model() {
    color("#90a4ae") translate([panel0[0], panel0[1], mat_t]) cube([panel[0], panel[1], panel_t]);
    color("#37474f") translate([act0[0], act0[1], mat_t - 0.02]) cube([act[0], act[1], 0.05]);
    color("#ffa726") translate([fpc_x, panel0[1] - 1.5, mat_t]) cube([fpc_w, 1.5, 0.2]);
}

echo(str("frame insert: ", room, " deep; mat + pocket ", z_plate, ", H's sockets at ", z_plate + 10.35,
         " (", room - z_plate - 10.35, " to the back); H at [", h_x, ", ", h_y, "]; FPC uses about ",
         fpc_used, " of ", fpc_len, "; button cap ", z_b + b_h - (z_out + ring[1]), " proud of the ring, cup floor ",
         floor_z - (z_plate + plate_t), " off the plate, thread engaged ", tube_top - z_out,
         "; pins ", pin_len, " long (catch ", pin_seat + pin_catch - block_top, " past the block), legs bend ", pin_barb, " (strain ", pin_strain * 100, "%), catch ", pin_barb - (pin_hole - pin_w) / 2, " a side"));

part = "assembly";   // "mat", "plate_window", "plate_with_h", "button_cup", "button_ring", "button_jig", "pins", "assembly", "exploded", "button", "none"
if (part == "mat") mat();
else if (part == "pins") for (i = [0 : 5]) translate([0, i * (pin_head + 3), 0]) pin_print();   // four and two spares
else if (part == "button_cup") translate([-btn_c[0], -btn_c[1], -floor_z]) button_cup();
else if (part == "button_ring") translate([-btn_c[0], -btn_c[1], z_out + ring[1]]) mirror([0, 0, 1]) button_ring();
else if (part == "button_jig") translate([0, 0, z_out + 1.6]) mirror([0, 0, 1]) button_jig();
else if (part == "button") { button_cup(); button_model(); back_model(); button_ring(); }
else if (part == "plate_window") translate([0, 0, -z_plate]) plate(false);
else if (part == "plate_with_h") translate([0, 0, -z_plate]) plate(true);
else if (part == "assembly" || part == "exploded") {
    e = part == "exploded" ? 1 : 0;
    mat();
    translate([0, 0, e * 6]) panel_model();
    for (c = pin_c) translate([0, 0, -e * 12]) pin_in_place(c);
    translate([0, 0, e * 14]) plate(false);
    translate([h_x, h_y, z_plate + e * 26]) {
        h_base();
        translate([0, 0, h_z_top()]) board_model();
    }
    translate([0, 0, e * 34]) { button_cup(); button_model(); }
    translate([0, 0, e * 44]) back_model();
    translate([0, 0, e * 52]) button_ring();
}
