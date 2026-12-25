// The D13-621GH's socket, 3D printed: a solid block round 11 separate 1 mm spring contacts.
//   openscad -D 'PART="gauge"' -o gauge.stl socket.scad     print this first: does it slide onto the pins?
//   openscad -D 'PART="test"' -o test.stl socket.scad       one contact's place, to try the contact in
//   openscad -D 'PART="socket"' -o socket.stl socket.scad
// Both print as they stand, the tube's side on the bed. mm. Seen from above = from the wire side.
PART = "socket";       // "socket", "gauge" or "test"

PIN_CIRCLE = 25;       // ASSUMED (14-25 DIN 44438), the same as in tools/disc.py
PITCH = 24;            // 15 places, none between 14 and 1
PIN1 = 84;
// The contact, from its seller's drawing: sprung barrel 1.5-1.55 x 5 mm, collar 1.9 x 1.8, body 1.5 x 3.5, solder tail 0.6 x 4.7
PIN_D = 1.4;           // hole for the tube's 1 mm pin, in front of the contact; the same as the gauge's
RECESS = 3;            // the contact's tip lies this far behind the face: at least the pin's length less the contact's hollow depth
CONTACT_D = 1.7;       // for the sprung barrel. The 1.9 mm collar stops at its end
BARREL = 5;
BORE_D = 3.5;          // behind it: collar, body, the solder joint in its heat-shrink and the wire's silicone (3 mm)
H = 20;                // tail cut to 3 mm: the wire's insulation starts 3.5 mm inside
D = 45;
TIP_D = 12;            // the glass tip is at most 10.1 mm
FREE = [9, 12, 14];    // pins without a contact: blind holes, the pins are at most 9 mm long
GROOVE = [1.2, 6];     // pins 5-6, in the face at the tube: wide, deep
WALL = [1.2, 5];       // pins 5-6, on the wire side: thick, high
TIE_R = 19; TIE_D = 3; TIES = [48, -96];

$fn = 64;
function ang(p) = PIN1 - PITCH * (p - 1);
module at_pin(p, r = PIN_CIRCLE / 2) rotate(ang(p)) translate([r, 0, 0]) children();

// one pin's hole, cut out of the block
module place(blind = false) {
    step = RECESS + BARREL;
    translate([0, 0, -1]) cylinder(d = PIN_D, h = (blind ? 10.5 : RECESS + 0.01) + 1);
    translate([0, 0, -0.01]) cylinder(d1 = PIN_D + 0.8, d2 = PIN_D, h = 0.6);
    if (!blind) {
        translate([0, 0, RECESS]) cylinder(d = CONTACT_D, h = BARREL + 0.01);
        translate([0, 0, step]) cylinder(d = BORE_D, h = H);
    }
}

module socket() {
    difference() {
        cylinder(d = D, h = H, $fn = 128);
        translate([0, 0, -1]) cylinder(d = TIP_D, h = H + 2);
        for (p = [1:14]) at_pin(p) {
            place(len(search(p, FREE)) > 0);
        }
        rotate(ang(5.5)) translate([7.5, -GROOVE[0] / 2, -1]) cube([D, GROOVE[0], GROOVE[1] + 1]);
        for (t = TIES) {
            for (s = [-9, 9]) rotate(t + s) translate([TIE_R, 0, -1]) cylinder(d = TIE_D, h = H + 2);
            rotate(t) translate([TIE_R * cos(9) - TIE_D / 2, -TIE_R * sin(9), -1]) cube([TIE_D, 2 * TIE_R * sin(9), 3]);
        }
        for (p = [1:14]) at_pin(p, 8.4) rotate(-ang(p)) translate([0, 0, H - 0.6])
            linear_extrude(1) text(str(p), size = 2.4, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
    }
    rotate(ang(5.5)) translate([10.6, -WALL[0] / 2, H - 0.01]) cube([D / 2 - 11, WALL[0], WALL[1]]);
}

// 2 mm thin, holes only 1.4 mm: goes on easily only if the pin circle and the pitch are right
module gauge() difference() {
    cylinder(d = 33, h = 2);
    translate([0, 0, -1]) cylinder(d = TIP_D, h = 4);
    for (p = [1:14]) at_pin(p) translate([0, 0, -1]) cylinder(d = PIN_D, h = 4);
    at_pin(1, 16.5) translate([0, 0, -1]) cylinder(d = 2.5, h = 4);     // a nick beside pin 1
}

module test() difference() {
    cylinder(d = 9, h = H);
    place();
}

if (PART == "gauge") gauge(); else if (PART == "test") test(); else socket();
