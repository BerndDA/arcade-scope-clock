// The D13-621GH's socket, 3D printed: a solid block round 11 separate 1 mm spring contacts.
//   openscad -D 'PART="gauge"' -o gauge.stl socket.scad     print this first: does it slide onto the pins?
//   openscad -D 'PART="socket"' -o socket.stl socket.scad
// Both print as they stand, the tube's side on the bed. mm. Seen from above = from the wire side.
PART = "socket";       // "socket" or "gauge"

PIN_CIRCLE = 25;       // ASSUMED (14-25 DIN 44438), the same as in tools/disc.py
PITCH = 24;            // 15 places, none between 14 and 1
PIN1 = 84;
CONTACT_D = 1.9;       // hole for a contact about 1.5 mm across: loose, so it finds its pin
BORE_D = 3.5;          // for the solder joint in its heat-shrink and the wire's silicone (3 mm)
BORE_Z = 11;           // the bore starts here; its step stops the joint from sliding forward
H = 18;                // contact 15 mm, joint inside
D = 45;
TIP_D = 12;            // the glass tip is at most 10.1 mm
FREE = [9, 12, 14];    // pins without a contact: blind holes, the pins are at most 9 mm long
GROOVE = [1.2, 4];     // pins 5-6, in the face at the tube: wide, deep
WALL = [1.2, 5];       // pins 5-6, on the wire side: thick, high
TIE_R = 19; TIE_D = 3; TIES = [48, -96];

$fn = 64;
function ang(p) = PIN1 - PITCH * (p - 1);
module at_pin(p, r = PIN_CIRCLE / 2) rotate(ang(p)) translate([r, 0, 0]) children();

module socket() {
    difference() {
        cylinder(d = D, h = H, $fn = 128);
        translate([0, 0, -1]) cylinder(d = TIP_D, h = H + 2);
        for (p = [1:14]) at_pin(p) {
            blind = len(search(p, FREE)) > 0;
            translate([0, 0, -1]) cylinder(d = CONTACT_D, h = (blind ? 10.5 : H) + 1);
            translate([0, 0, -0.01]) cylinder(d1 = CONTACT_D + 0.8, d2 = CONTACT_D, h = 0.6);
            if (!blind) translate([0, 0, BORE_Z]) cylinder(d = BORE_D, h = H);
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
    for (p = [1:14]) at_pin(p) translate([0, 0, -1]) cylinder(d = 1.4, h = 4);
    at_pin(1, 16.5) translate([0, 0, -1]) cylinder(d = 2.5, h = 4);     // a nick beside pin 1
}

if (PART == "gauge") gauge(); else socket();
