#!/usr/bin/env python3
"""The printable checklists for the first tests, with the measuring points on the board's picture.

    $KPY hardware/tube-board-74a/tools/bringup.py

    tube-board-74a-bringup-1.pdf   as delivered, before the hand-fitted parts (no L1: no high voltage)
    tube-board-74a-bringup-2.pdf   all parts fitted, no tube: low voltage first, then L1 and the high voltage

The points sit on the pads of the board file; the picture of the bare board is rendered from a
copy of it without the hand-fitted parts. Needs kicad-cli, rsvg-convert and Google Chrome.
"""
import base64, os, subprocess, tempfile
import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "tube-board-74a"
PCB = os.path.join(HERE, "..", NAME + ".kicad_pcb")
OUT = os.path.abspath(os.path.join(HERE, "..", NAME + "-bringup-%d.pdf"))
CLI = os.environ.get("KICAD_CLI", "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli")
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
HAND = ["J2", "J3", "J4", "J5", "J6", "J7", "L1", "PS1", "RV1", "RV2"] + [f"C{i}" for i in range(10, 21)]

# label: (pad, net it must be on, badge offset in mm)
POINTS1 = {
    "G": ("TP5.1", "GND", (5, 0)),
    "1": ("J5.1", "/VPD", (-5, -1)), "2": ("J5.2", "/VIN15", (4.5, 2)),
    "3": ("C6.1", "+12V", (5, 0)), "4": ("TP2.1", "/HT", (0, -5)),
    "5": ("C72.1", "/VREF", (0, 4.6)), "6": ("R9.1", "/GATE", (-1, -5)),
    "7": ("R42.1", "/X_R", (-5, 0)), "8": ("R41.1", "/X_S", (-5, 0)),
    "9": ("R57.1", "/Y_R", (-5, 0)), "10": ("R56.1", "/Y_S", (-5, 0)),
    "11": ("R36.1", "/VBIAS", (0, 4.6)),
    "12": ("R44.1", "/X_SE1", (-5, 0)), "13": ("R45.1", "/X_SE2", (-5, 0)),
    "14": ("R59.1", "/Y_SE1", (-5, 0)), "15": ("R60.1", "/Y_SE2", (-5, 0)),
    "K": ("TP3.1", "/K", (0, -5)),
    "16": ("PS1.6", "/V9K", (3.5, 4.5)), "−": ("PS1.4", "/K", (0, 5)),
    "17": ("C26.1", "/V5K", (-5, 1.5)), "18": ("J3.3", "/HTR", (-6, 0)),
    "19": ("R80.1", "/BRT_DAC", (-3, 4.6)),
}
WIRES1 = [("J5.1", "J5.2", "#0a7d38"), ("J2.1", "J2.3", "#7a3fc0"), ("J2.1", "J2.2", "#7a3fc0")]

REFS1 = (("J2", 0, 13), ("J3", -4, -9.5), ("J5", 5.5, -1.5), ("PS1", 14, 1), ("L1", 0, 0), ("D2", 0, 4.2), ("J7", 0, -4))

# Sheet 2; H: high voltage once L1 is in
POINTS2 = {
    "G": ("TP5.1", "GND", (5, 0)), "1": ("J5.2", "/VIN15", (4.5, 2)), "2": ("C6.1", "+12V", (5, 0)),
    "3": ("C72.1", "/VREF", (0, 4.6)), "4": ("R9.1", "/GATE", (-1, -5)),
    "5": ("C22.1", "/V9K", (-5, 1)), "6": ("C26.1", "/V5K", (-5, 1.5)), "7": ("J3.3", "/HTR", (-6, 0)),
    "8": ("R26.1", "/Q3C", (0, 4.6)), "9": ("R80.1", "/BRT_DAC", (-3, 4.6)), "10": ("R6.1", "/SRC", (-5, 1)),
    "K": ("J3.2", "/K", (-6, -1)),
    "H1": ("TP2.1", "/HT", (0, -5)), "H2": ("J4.3", "/ANODE", (7, 0)),
    "H3": ("J4.4", "/PLATE_X1", (-7, -1)), "H4": ("J4.5", "/PLATE_X2", (7, -1)),
    "H5": ("J4.1", "/PLATE_Y1", (7, 1)), "H6": ("J4.2", "/PLATE_Y2", (-7, 1)),
    "H7": ("TP4.1", "/G_NEG", (0, -5)), "H8": ("J6.1", "/A2", (6, 0)),
    "H9": ("J3.1", "/G1_OUT", (0, -5.5)), "H10": ("J3.5", "/G3_OUT", (0, 5.5)),
}
WIRES2 = [("J5.1", "J5.2", "#0a7d38"), ("J2.1", "J2.2", "#7a3fc0"), ("J2.3", "J2.4", "#7a3fc0")]
REFS2 = (("J2", 0, 13), ("J3", -7.5, 9), ("J4", 0, 9.5), ("J5", 5.5, -1.5), ("PS1", 0, 1), ("L1", 0, 0), ("RV1", 0, 0),
         ("RV2", 0, 0), ("J6", 0, 6), ("C10", 0, 6.5), ("J7", 0, -4))


def row(p, where, want, unit="V"):
    return (f"<tr><td class=b><i></i></td><td class=n><b>{p}</b></td><td>{where}</td><td class=w>{want}</td>"
            f"<td class=m>{unit}</td></tr>")


def table(rows, head="Expected"):
    return f"<table><tr><th></th><th></th><th>Where</th><th>{head}</th><th>Measured</th></tr>{''.join(rows)}</table>"


def plan(board, png, points, wires, refs):
    """The board's plot with the points on it, as SVG."""
    bb = board.GetBoardEdgesBoundingBox()
    x0, y0, w, h = (pcbnew.ToMM(v) for v in (bb.GetX(), bb.GetY(), bb.GetWidth(), bb.GetHeight()))

    def pad(spec, net=None):
        ref, num = spec.split(".")
        p = next(p for p in board.FindFootprintByReference(ref).Pads() if p.GetNumber() == num)
        assert net is None or p.GetNetname() == net, (spec, p.GetNetname(), net)
        return pcbnew.ToMM(p.GetPosition().x) - x0, pcbnew.ToMM(p.GetPosition().y) - y0

    s = [f"<image width='{w}' height='{h}' opacity='.42' href='data:image/png;base64,{b64(png)}'/>"]
    for a, b, c in wires:
        (ax, ay), (bx, by) = pad(a), pad(b)
        s.append(f"<line x1='{ax}' y1='{ay}' x2='{bx}' y2='{by}' stroke='{c}' stroke-width='1.1' stroke-linecap='round'/>")
    for ref, dx, dy in refs:
        c = board.FindFootprintByReference(ref).GetBoundingBox(False).GetCenter()
        s.append(f"<text x='{pcbnew.ToMM(c.x) - x0 + dx}' y='{pcbnew.ToMM(c.y) - y0 + dy}' class='r'>{ref}</text>")
    for label, (spec, net, (dx, dy)) in points.items():
        x, y = pad(spec, net)
        col = "#111" if label in "GK−" else "#c8102e"
        r, half = (dx * dx + dy * dy) ** .5, 2.05 + .75 * max(len(label) - 2, 0) + (.35 if label[0] == "H" else 0)
        s.append(f"<circle cx='{x}' cy='{y}' r='1' fill='none' stroke='{col}' stroke-width='.45'/>"
                 f"<line x1='{x + dx / r}' y1='{y + dy / r}' x2='{x + dx}' y2='{y + dy}' stroke='{col}' stroke-width='.4'/>"
                 f"<rect x='{x + dx - half}' y='{y + dy - 2.05}' width='{2 * half}' height='4.1' "
                 f"rx='{.5 if label[0] == 'H' else 2.05}' fill='{col}'/>"
                 f"<text x='{x + dx}' y='{y + dy + .95}' class='l'>{label}</text>")
    return f"<svg class=plan viewBox='-1 -1 {w + 2} {h + 2}'>{''.join(s)}</svg>"


def main():
    board = pcbnew.LoadBoard(PCB)
    with tempfile.TemporaryDirectory() as tmp:
        svg, png, bare, bpcb = (os.path.join(tmp, n) for n in ("b.svg", "b.png", "bare.png", "bare.kicad_pcb"))
        subprocess.run([CLI, "pcb", "export", "svg", "--mode-single", "--page-size-mode", "2", "--exclude-drawing-sheet",
                        "--black-and-white", "--drill-shape-opt", "0", "--layers", "Edge.Cuts,F.Mask,F.Silkscreen",
                        "-o", svg, PCB], check=True, capture_output=True)
        subprocess.run(["rsvg-convert", "-w", "2600", "-b", "white", svg, "-o", png], check=True)
        plans = [plan(board, png, POINTS1, WIRES1, REFS1), plan(board, png, POINTS2, WIRES2, REFS2)]

        for r in HAND:
            board.FindFootprintByReference(r).Models().clear()
        board.Save(bpcb)
        subprocess.run([CLI, "pcb", "render", "--side", "top", "--background", "opaque", "--quality", "high", "--zoom", "1.75",
                        "-w", "3200", "-h", "1780", "-o", bare, bpcb], check=True, capture_output=True)
        subprocess.run(["sips", "-r", "90", bare], check=True, capture_output=True)   # upright, to fill the page

        for n, body in ((1, sheet1(plans[0], b64(bare))), (2, sheet2(plans[1]))):
            page = os.path.join(tmp, f"p{n}.html")
            with open(page, "w") as f:
                f.write(HEAD + body + "</html>")
            subprocess.run([CHROME, "--headless", "--disable-gpu", f"--user-data-dir={tmp}/chrome{n}", "--no-pdf-header-footer",
                            f"--print-to-pdf={OUT % n}", "file://" + page], check=True, capture_output=True, timeout=60)
            print(OUT % n)


def b64(path):
    with open(path, "rb") as f:
        return base64.b64encode(f.read()).decode()


HEAD = """<!DOCTYPE html><html lang=en><meta charset=utf-8><title>DG7-74A tube board: tests</title><style>
@page{size:A4;margin:11mm 12mm} *{box-sizing:border-box}
body{font:10pt/1.35 Helvetica,Arial,sans-serif;color:#111;margin:0;-webkit-print-color-adjust:exact}
h1{font-size:17pt;margin:0 0 1mm} h2{font-size:12pt;margin:4.5mm 0 1mm} p{margin:1mm 0}
section{break-inside:avoid} .page{break-before:page}
.warn{border:.6mm solid #c8102e;padding:2mm 3mm;margin:2mm 0}
table{border-collapse:collapse;width:100%;margin-top:1.5mm} th{text-align:left;font-size:8pt;color:#555;font-weight:400}
td,th{border-bottom:.2mm solid #aaa;padding:.95mm 1.5mm;vertical-align:middle}
i{display:inline-block;width:3.8mm;height:3.8mm;border:.35mm solid #111;vertical-align:-.6mm}
.b{width:7mm} .n{width:15mm;color:#c8102e;white-space:nowrap} .w{width:50mm} .m{width:33mm;text-align:right;color:#777}
ul{list-style:none;padding:0;margin:1mm 0} li{padding:.8mm 0 .8mm 7mm;text-indent:-6mm} li i{margin-right:2.2mm;text-indent:0}
.plan{width:100%;display:block;margin:2mm 0} .l{font:bold 2.6px Helvetica;fill:#fff;text-anchor:middle}
.r{font:bold 3px Helvetica;fill:#1557a8;text-anchor:middle;stroke:#fff;stroke-width:.8px;paint-order:stroke}
.bare{height:245mm;display:block;margin:0 auto} .s{font-size:8.5pt;color:#444}
</style>
"""


def sheet1(plan, bare):
    look = ["No solder bridges at U1 and between the pins of J1",
            "U2–U10, Q2 and the diodes sit as in the picture: pin-1 dots and diode bands on the same side",
            "Nothing missing, tilted or standing on end; the empty places are the hand-fitted parts"]
    look = "".join(f"<li><i></i>{t}</li>" for t in look)
    ohm = table([
        row(1, "J5 pin 1 (square pad) to G", "no short: above 500 Ω", "Ω"),
        row(2, "J5 pin 2 to G", "no short: above 500 Ω", "Ω"),
        row(3, "+12 V, at C6, to G", "no short: above 500 Ω", "Ω"),
        row(4, "HT, at TP2: red on 4, black on G", "about 100–200 kΩ", "Ω"),
        row("K", "Cathode side, at TP3: red on G, black on K", "above 1 MΩ", "Ω")])
    usb = table([row(1, "J5 pin 1", "14.2–15.8 V")])
    low = table([
        row(2, "J5 pin 2. The red LED D2 is on", "14.2–15.8 V"),
        row(3, "+12 V, at C6", "11.5–12.5 V"),
        row(5, "U3's reference, at C72", "4.9–5.1 V"),
        row(11, "Bias of the current sinks, at R36", "3.0–3.4 V"),
        row(7, "X buffer, U7, at R42", "7.5–8.4 V"),
        row(9, "Y buffer, U8, at R57", "7.5–8.4 V"),
        row(4, "HT, at TP2", "below 15 V"),
        row(6, "Q2's gate, at R9 (scope, 10:1 probe)", "about 96 kHz, 0 to 15 V,<br>mostly high, short dips", "kHz")])
    defl = table([
        row(7, "X buffer, U7, at R42", "5.6–6.3 V"),
        row(8, "X sum, U7, at R41", "as 7, within 0.1 V"),
        row(9, "Y buffer, U8, at R57", "5.6–6.3 V"),
        row(10, "Y sum, U8, at R56", "as 9, within 0.1 V"),
        row(12, "X current sink 1, at R44", "2.3–2.7 V"),
        row(13, "X current sink 2, at R45", "2.3–2.7 V"),
        row(14, "Y current sink 1, at R59", "2.3–2.7 V"),
        row(15, "Y current sink 2, at R60", "2.3–2.7 V")])
    cath = table([
        row(16, "Battery, at PS1 pin 6", "7–9.5 V"),
        row(17, "+5 V, at C26", "4.8–5.2 V"),
        row(18, "Heater supply, at J3 pin 3", "5.8–6.4 V")])
    bright = table([
        row(19, "Brightness DAC, at R80, before you change anything", "steady, 0–5 V"),
        row(19, "BRIGHTNESS 10", "below 0.05 V"),
        row(19, "BRIGHTNESS 1", "4.1–4.6 V"),
        row(19, "BRIGHTNESS 5, then close the menu", "2.3–2.5 V"),
        row(19, "Battery off for 10 seconds and on again", "still 2.3–2.5 V")])
    return f"""
<h1>DG7-74A tube board: checklist 1, as delivered</h1>
<p>Before the hand-fitted parts are in. Date: ____________________</p>
<div class=warn><b>Only while L1 is not fitted.</b> Without it the board makes no high voltage and nothing gets above about 15 V.
Unplug before every change. If something gets hot, smells or is far off its value: unplug and stop.</div>
{plan}
<p class=s>Seen from the top. <b>G</b> is the ground hole TP5: the meter's black lead stays there, except in tests F and G.
Green: the bridge for test D. Purple: the wires for test E.</p>
<section><h2>A. Look, no power</h2><p>Compare with the picture on the last page.</p><ul>{look}</ul></section>
<section><h2>B. Resistance, no power</h2>{ohm}
<p class=s>Wait until the reading settles: capacitors charge first.</p></section>
<section><h2>C. USB-C plugged in, J5 open</h2>{usb}
<p class=s>5 V: the charger or cable doesn't offer 15 V; try another one. 0 V: stop, and check U1 and J1.<br>
<b>9 V on a v0.2 board:</b> the track from R3 down to U1's pins 12 and 13 isn't cut yet (tube-board-74a-u1-cut.png). Unplug, cut it, and check that R3 is still
connected to U1's pin 19: without R3 the board gets 20 V. 9 V on a v0.3 board: the charger has no 15 V, or shares its power with a second port.</p></section>
<section><h2>D. J5 bridged</h2><p>Unplug. Solder a short wire into J5's two holes (green). Leave J2 open. Plug in.</p>{low}
<p class=s>Nothing may get hot. The LED stays dark but 2 has 15 V: check D2.</p></section>
<section><h2>E. Deflection inputs at ground</h2><p>Unplug. Join J2 pins 1, 2 and 3 with wire (purple): X and Y to ground. Plug in.</p>{defl}
<p class=s>7–10 read lower than in test D: that is right, the grounded inputs load the 8 V divider.</p>
<p>With the circle generator, if you like: unplug, remove the purple wires, connect only X (J2 pin 1), Y (pin 3) and GND (pin 2) from its J6, same pin numbers.
Points 8 and 10 then show X and Y on the scope at their full size, shifted up by about 6 V.</p></section>
<section><h2>F. Heater and +5 V supplies, from a 9 V battery</h2>
<p><b>Unplug USB-C and leave it unplugged.</b> In PS1's empty holes: battery minus to pin 4 (<b>−</b>), plus to pin 6 (<b>16</b>).
Mind the polarity. The black lead now goes to <b>K</b> (TP3), not to G.</p>{cath}</section>
<section><h2>G. Brightness from the clock, over I2C</h2>
<p>Needs the clock firmware with BRIGHTNESS. The battery stays on as in test F, USB-C stays unplugged. With the clock off, four wires from the controller's J3
to J7's holes, pin 1 to pin 1 (GND, 3.3 V, SDA, SCL; J7's pin 1 is the square pad). Clock on, black lead on <b>K</b>.
On the clock: menu, SETTINGS, BRIGHTNESS (the first line), left and right.</p>{bright}
<p class=s>BRIGHTNESS says NO I2C: the DAC doesn't answer. Check the battery and the four wires, then press A on that line: the clock looks again.
Over the serial console, @bright says the same. Leave it at 5.</p></section>
<section><h2>Before you go on</h2><ul>
<li><i></i>Battery, USB-C and the clock disconnected; the wires in J2, J5 and J7 removed</li>
<li><i></i>Go on with checklist 2. <b>L1 goes in last:</b> with it the board makes up to 760 V, lethal</li></ul>
<p class=s>Has to wait: high voltage, deflection outputs, focus, grid and blanking, the tube.</p></section>
<section class=page><h2>For test A: the board as it should arrive</h2><img class=bare src="data:image/png;base64,{bare}">
<p class=s>Rendered from the board file. Empty on purpose: J2–J7, L1, C10–C20, PS1, RV1, RV2. Turned: the USB-C socket is at the top.</p></section>"""


def sheet2(plan):
    ul = lambda *a: "<ul>" + "".join(f"<li><i></i>{x}</li>" for x in a) + "</ul>"
    ohm = table([
        row(1, "J5 pin 2 to G", "no short: above 500 Ω", "Ω"),
        row("H1", "HT, at TP2: red on H1, black on G", "about 100–200 kΩ", "Ω"),
        row("K", "Cathode side, at J3 pin 2: red on G, black on K", "about 3 MΩ", "Ω")])
    low = table([
        row(1, "15 V, at J5 pin 2. The red LED is on", "14.2–15.8 V"),
        row(2, "+12 V, at C6", "11.5–12.5 V"),
        row(3, "U3's reference, at C72", "4.9–5.1 V"),
        row("H1", "HT, at TP2", "below 15 V")])
    cath = table([
        row(5, "PS1's output, at C22", "8–10 V"),
        row(6, "+5 V, at C26", "4.8–5.2 V"),
        row(7, "Heater supply into the 22 Ω, at J3 pin 3", "5.7–6.4 V"),
        row(9, "Brightness DAC, at R80 (left at 5 in checklist 1)", "2.3–2.5 V"),
        row(8, "Blanking, at R26, beam off", "below 0.3 V"),
        row(8, "The same with the 4.5 V pack on J2, beam on", "4.5–5.2 V")])
    hv = table([
        row("H1", "HT, at TP2. <b>First of all</b>", "240–264 V"),
        row("H2", "a1, at J4 pin 3", "117–134 V"),
        row("K", "Cathode, at J3 pin 2", "−470 to −520 V"),
        row("H7", "Grid rail, at TP4", "110–130 V below K"),
        row("H8", "a2, at J6", "560–650 V")])
    scope = table([
        row(4, "Q2's gate, at R9", "about 96 kHz, 0 to 15 V", "kHz"),
        row(10, "L1's current, at R6", "straight ramp to 0.6–0.9 V,<br>short spike at its start", "V")])
    rest = table([
        row("H3", "X1, at J4 pin 4, inputs at ground", "115–140 V"),
        row("H4", "X2, at J4 pin 5, inputs at ground", "within 10 V of H3"),
        row("H5", "Y1, at J4 pin 1, inputs at ground", "115–140 V"),
        row("H6", "Y2, at J4 pin 2, inputs at ground", "within 10 V of H5"),
        row("H4−H3", "X: AA cell on J2, plus on pin 1, minus on pin 2.<br>Red on H4, black on H3", "33–43 V more than before"),
        row("H6−H5", "Y: AA cell, plus on pin 3, minus on pin 4.<br>Red on H6, black on H5", "19–26 V more than before")])
    grid = table([
        row("H9", "g1, at J3 pin 1, beam off", "−110 to −130 V"),
        row("H9", "g1, beam on, RV1 at its darker end<br>(the more negative of the two)", "−25 to −34 V"),
        row("H9", "g1, beam on, RV1 at its brighter end", "−18 to −27 V"),
        row("H9", "The same, BRIGHTNESS 10", "−1 to −10 V"),
        row("H9", "The same, BRIGHTNESS 1", "−32 to −40 V"),
        row("H10", "g3 (focus), at J3 pin 5, RV2 at one end", "0–5 V"),
        row("H10", "g3, RV2 at the other end", "145–175 V")])
    return f"""
<h1>DG7-74A tube board: checklist 2, all parts, no tube</h1>
<p>After checklist 1. Low voltage first (A–C), then L1 and the high voltage (D–H). Date: ____________________</p>
<div class=warn><b>From test D on the board is lethal: −760 V to +760 V, on both sides of the board.</b>
The tube, its cables and the a2 wire stay off for this whole sheet.</div>
{plan}
<p class=s>Seen from the top. <b>G</b> (TP5) is ground, <b>K</b> (J3 pin 2) the cathode side's own ground. <b>H</b> points and everything
round K carry high voltage once L1 is in. Green: J5's jumper. Purple: X and Y to ground, two jumpers on J2 (pins 1–2 and 3–4).</p>
<p><b>You need:</b> a battery multimeter and leads for 1000 V DC, insulated clips, a 22 Ω 5 W resistor, a 4.5 V battery pack (3 × AA), one AA cell,
plastic standoffs. For E and H: a scope with 10:1 probes for at least 300 V.</p>
<div class=warn><b>Not with a meter that ends at 250 V, such as the VC130-1:</b> from test D on there are up to 264 V at HT, −520 V at K and 650 V at a2.
Use a meter for 1000 V DC.</div>
<section><h2>A. Fit the parts, all but L1</h2>{ul(
    "The test wires in J2 and J5 are out",
    "C10: plus in the square pad, at the + mark. The wrong way round it bursts",
    "PS1: pin 1 in the square pad. J2, J3, J4: turned as printed",
    "J5, J7, RV1, RV2, C11–C20 in; <b>L1's place still empty</b>",
    "Flux cleaned off around the high-voltage parts and under J3, J4 and J6; no solder splashes",
    "The board stands on plastic standoffs, nothing metal under it")}</section>
<section><h2>B. Resistance, no power</h2>{ohm}</section>
<section><h2>C. 15 V, still without L1</h2>
<p>The jumpers on J5 and J2, the 22 Ω resistor between J3 pins 2 and 3 (it gets hot). Plug in USB-C. Black lead on <b>G</b>:</p>{low}
<p>Black lead on <b>K</b>:</p>{cath}
<p class=s>4.5 V pack: plus on J2 pin 5, minus on pin 6. All of this has to be right before L1 goes in.</p></section>
<section class=page><h2>D. L1 in, first high voltage</h2>
<div class=warn><b>For every single reading from here on:</b> 1. Unplug. 2. Wait 30 seconds. 3. Check H1 and K against G: both below 10 V.
4. Clip the meter on, highest DC range. 5. Hands off, plug in, read. 6. Unplug.
<br>Never hold a probe or touch the board, meter or trimmers while it is on. Don't work on it alone.
If a capacitor doesn't discharge, stop.</div>{ul(
    "Unplugged. L1 soldered in; the 22 Ω resistor and the 4.5 V pack removed; J2's two jumpers on",
    "Short insulated wire ends soldered to TP2, TP4 and J6 for the clips, pointing away from each other",
    "A clear plastic cover over the board, or eye protection")}
<p>Black lead on <b>G</b>:</p>{hv}
<p class=s><b>Unplug at once</b> if H1 isn't 240–264 V within about two seconds, or at a hiss, crackle, smell or smoke. a2 would be about 630 V;
a 10 MΩ meter pulls it down to about 600 V. With a bench supply (15 V on J5 pin 2, minus on TP5, limit 1 A) the current should settle clearly below 0.6 A.</p></section>
<section><h2>E. The boost, on the scope</h2><p>10:1 probe, its ground clip on <b>G</b> (TP5) and nowhere else, never on K. Clip on with the power off.
<b>Never put the probe on L1's pins or Q2's tab:</b> 250 V in fast edges.</p>{scope}</section>
<section class=page><h2>F. Deflection outputs</h2><p>Black lead on <b>G</b>, except in the last two rows. The routine from D for every reading.
A female Dupont wire fits J4's pins. For the AA cell, take the jumper off that pair of pins only.</p>{rest}
<p class=s>A minus reading in the last two rows: X1 and X2, or Y1 and Y2, are swapped at the meter.</p></section>
<section><h2>G. Grid and focus</h2><p>Black lead on <b>K</b>: the whole meter is then at −490 V, so it lies on something insulating and nobody touches it.
Beam on: the 4.5 V pack, plus on J2 pin 5, minus on pin 6. Turn RV1 and RV2 (25 turns) only when unplugged and discharged.</p>{grid}
<p class=s>The first three g1 rows with BRIGHTNESS at 5. For the last two, wire the controller's J3 to J7, pin 1 to pin 1, while the board is unplugged;
J7 is on the ground side. BRIGHTNESS may be changed with the gamepad while the board is on. If g1 gets above 0 V: unplug, that would harm the tube.
<b>At the end:</b> BRIGHTNESS back to 5, and RV1 at its darker end for the tube's first start.</p></section>
<section><h2>H. The clock through the board, on the scope</h2>
<p>Unplugged: J2's jumpers and batteries off, the circle generator's J6 to J2. Two 10:1 probes: X to H3, Y to H5, both ground clips on G, inputs on AC, XY mode.
Then power the clock and the board.</p>{ul(
    "The clock's picture shows, turned by 180° and flatter than usual: about 0.6 as high as wide, at the same scope gain",
    "Lines and circles are clean, without kinks or flat edges",
    "After 10 minutes: unplug, wait 30 seconds, check H1 and K, then feel: Q2, L1, U4 and Q6–Q11 warm, not too hot to touch")}
<p class=s>The largest circle is about 60 V wide and 35 V high at the board: 6 V and 3.5 V at the scope, behind the 10:1 probes.</p></section>
<section><h2>Before the tube</h2>{ul(
    "All values above are right and written down",
    "Unplugged and discharged; the wire ends at TP2, TP4 and J6 and all clips removed")}
<p class=s>Has to wait for the tube: beam, focus and the brightness levels' curve.</p></section>"""


main()
