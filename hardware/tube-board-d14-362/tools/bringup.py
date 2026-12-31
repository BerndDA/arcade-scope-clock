#!/usr/bin/env python3
"""The printable checklists for the first tests, with the measuring points on the board's picture.

    $KPY hardware/tube-board-d14-362/tools/bringup.py

    tube-board-d14-362-bringup-1.pdf   as delivered, before the hand-fitted parts (no L1: no high voltage)
    tube-board-d14-362-bringup-2.pdf   all parts fitted, no tube: low voltage first, then L1 and the high voltage

The way of tube-board-74a's script. The expected values come from design.py, the README's simulations and a DC
calculation of the deflection amplifiers with HT at 0 (without L1 it floats at 4 to 10 V), not from a built board.
Needs kicad-cli, rsvg-convert and Google Chrome.
"""
import base64, os, subprocess, tempfile
import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "tube-board-d14-362"
PCB = os.path.join(HERE, "..", NAME + ".kicad_pcb")
OUT = os.path.abspath(os.path.join(HERE, "..", NAME + "-bringup-%d.pdf"))
CLI = os.environ.get("KICAD_CLI", "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli")
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
HAND = ["J2", "J3", "J4", "J5", "J6", "J7", "J8", "L1", "PS1", "C10", "C11", "C12"] + [f"RV{i}" for i in range(1, 8)]

# label: (pad, net it must be on, badge offset in mm)
POINTS1 = {
    "G": ("TP5.1", "GND", (5, 0)),
    "1": ("J5.1", "/VPD", (-5, -1)), "2": ("J5.2", "/VIN15", (4.5, 2)),
    "3": ("C6.1", "+12V", (5, 0)), "4": ("C44.1", "+5V", (5, 0)), "5": ("TP2.1", "/HT", (0, -5)),
    "6": ("C72.1", "/VREF", (0, 4.6)), "7": ("R9.1", "/GATE", (-1, -5)),
    "8": ("R42.1", "/X_R", (-5, 0)), "9": ("R41.1", "/X_S", (-5, 0)),
    "10": ("R57.1", "/Y_R", (-5, 0)), "11": ("R56.1", "/Y_S", (-5, 0)),
    "12": ("R36.1", "/VBIAS", (0, 4.6)),
    "13": ("R44.1", "/X_SE1", (-5, 0)), "14": ("R45.1", "/X_SE2", (-5, 0)),
    "15": ("R59.1", "/Y_SE1", (-5, 0)), "16": ("R60.1", "/Y_SE2", (-5, 0)),
    "17": ("TP10.1", "/ISO_IN", (5, 0)),
    "K": ("TP3.1", "/K", (0, -5)),
    "18": ("PS1.3", "/V20K", (-4.5, 3.5)), "−": ("PS1.5", "/K", (4.5, -3.5)),
    "19": ("C26.1", "/V5K", (-5, 1.5)), "20": ("J3.3", "/HTR", (-6, 0)),
    "21": ("R80.1", "/BRT_DAC", (-3, 4.6)),
}
WIRES1 = [("J5.1", "J5.2", "#0a7d38"), ("J2.1", "J2.3", "#7a3fc0"), ("J2.1", "J2.2", "#7a3fc0")]
REFS1 = (("J2", 0, 0), ("J3", 0, 0), ("J5", 4, -1.5), ("PS1", 0, 0), ("L1", 0, 0), ("D2", 0, 4.2), ("J7", 0, 0))

# Sheet 2; H: high voltage once L1 is in
POINTS2 = {
    "G": ("TP5.1", "GND", (5, 0)), "1": ("J5.2", "/VIN15", (4.5, 2)), "2": ("C6.1", "+12V", (5, 0)),
    "3": ("C44.1", "+5V", (5, 0)), "4": ("C72.1", "/VREF", (0, 4.6)), "5": ("R9.1", "/GATE", (-1, -5)),
    "6": ("R42.1", "/X_R", (-5, 0)), "7": ("R41.1", "/X_S", (-5, 0)),
    "8": ("R57.1", "/Y_R", (-5, 0)), "9": ("R56.1", "/Y_S", (-5, 0)),
    "10": ("C22.1", "/V20K", (-5, 1)), "11": ("C26.1", "/V5K", (-5, 1.5)), "12": ("J3.3", "/HTR", (-6, 0)),
    "13": ("R80.1", "/BRT_DAC", (-3, 4.6)), "14": ("R26.1", "/Q3C", (0, 4.6)),
    "15": ("TP9.1", "/DEFL_OK", (5, 0)), "16": ("TP10.1", "/ISO_IN", (5, 0)), "17": ("R6.1", "/SRC", (-5, 1)),
    "K": ("TP3.1", "/K", (5, 0)),
    "H1": ("TP2.1", "/HT", (0, -5)), "H2": ("TP6.1", "/ACC", (0, -5)), "H3": ("TP8.1", "/G5", (0, -5)),
    "H4": ("TP4.1", "/G_NEG", (0, -5)), "H5": ("TP7.1", "/G1_OUT", (0, -5)), "H6": ("J6.1", "/G3_OUT", (0, -6)),
    "H7": ("J4.5", "/PLATE_X1", (-7, 0)), "H8": ("J4.6", "/PLATE_X2", (-7, 0)),
    "H9": ("J4.1", "/PLATE_Y1", (-7, 0)), "H10": ("J4.2", "/PLATE_Y2", (-7, 0)),
}
WIRES2 = [("J5.1", "J5.2", "#0a7d38"), ("J2.1", "J2.2", "#7a3fc0"), ("J2.3", "J2.4", "#7a3fc0")]
REFS2 = tuple((r, 0, 0) for r in ("J2", "J3", "J4", "J5", "J7", "J8", "PS1", "L1", "C10", "C11", "C12", "RV1", "RV2", "RV3", "RV4",
                                  "RV5", "RV6", "RV7"))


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
        subprocess.run([CLI, "pcb", "render", "--side", "top", "--background", "opaque", "--quality", "high", "--zoom", "1.5",
                        "-w", "3200", "-h", "2200", "-o", bare, bpcb], check=True, capture_output=True)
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


HEAD = """<!DOCTYPE html><html lang=en><meta charset=utf-8><title>D14-362 tube board: tests</title><style>
@page{size:A4;margin:11mm 12mm} *{box-sizing:border-box}
body{font:10pt/1.35 Helvetica,Arial,sans-serif;color:#111;margin:0;-webkit-print-color-adjust:exact}
h1{font-size:17pt;margin:0 0 1mm} h2{font-size:12pt;margin:4.5mm 0 1mm} p{margin:1mm 0}
section{break-inside:avoid} .page{break-before:page}
.warn{border:.6mm solid #c8102e;padding:2mm 3mm;margin:2mm 0}
table{border-collapse:collapse;width:100%;margin-top:1.5mm} th{text-align:left;font-size:8pt;color:#555;font-weight:400}
td,th{border-bottom:.2mm solid #aaa;padding:.95mm 1.5mm;vertical-align:middle}
i{display:inline-block;width:3.8mm;height:3.8mm;border:.35mm solid #111;vertical-align:-.6mm}
.b{width:7mm} .n{width:15mm;color:#c8102e;white-space:nowrap} .w{width:50mm} .m{width:33mm;text-align:right;color:#777}
.d{width:25mm;text-align:right;color:#777} .e{width:44mm}
ul{list-style:none;padding:0;margin:1mm 0} li{padding:.8mm 0 .8mm 7mm;text-indent:-6mm} li i{margin-right:2.2mm;text-indent:0}
.plan{width:100%;display:block;margin:2mm 0} .l{font:bold 2.6px Helvetica;fill:#fff;text-anchor:middle}
.r{font:bold 3px Helvetica;fill:#1557a8;text-anchor:middle;stroke:#fff;stroke-width:.8px;paint-order:stroke}
.bare{height:245mm;display:block;margin:0 auto} .s{font-size:8.5pt;color:#444}
</style>
"""


def ul(*items):
    return "<ul>" + "".join(f"<li><i></i>{x}</li>" for x in items) + "</ul>"


def sheet1(plan, bare):
    look = ul("No solder bridges at U1 and between the pins of J1",
              "U2–U12, the transistors and the diodes sit as in the picture: pin-1 dots and diode bands on the same side",
              "Nothing missing, tilted or standing on end; the empty places are the hand-fitted parts")
    ohm = table([
        row(1, "J5 pin 1 (square pad) to G", "no short: above 500 Ω", "Ω"),
        row(2, "J5 pin 2 to G", "no short: above 500 Ω", "Ω"),
        row(3, "+12 V, at C6, to G", "no short: above 500 Ω", "Ω"),
        row(4, "+5 V, at C44, to G", "no short: above 500 Ω", "Ω"),
        row(5, "HT, at TP2: red on 5, black on G", "about 2 MΩ", "Ω"),
        row("K", "Cathode side, at TP3: red on G, black on K", "about 12 MΩ, at least 5", "Ω")])
    usb = table([row(1, "J5 pin 1", "14.2–15.8 V")])
    low = table([
        row(2, "J5 pin 2. The red LED D2 is on", "14.2–15.8 V"),
        row(3, "+12 V, at C6", "11.5–12.5 V"),
        row(4, "+5 V for the blanking input, at C44", "4.8–5.2 V"),
        row(6, "U3's reference, at C72", "4.9–5.1 V"),
        row(12, "Bias of the current sinks, at R36", "3.0–3.4 V"),
        row(8, "X buffer, U7, at R42", "7.5–8.4 V"),
        row(10, "Y buffer, U8, at R57", "7.5–8.4 V"),
        row(17, "U11's output, at TP10: beam off", "4.5–5.2 V"),
        row(5, "HT, at TP2", "below 15 V"),
        row(7, "Q2's gate, at R9 (scope, 10:1 probe)", "about 96 kHz, 0 to 15 V,<br>mostly high, short dips", "kHz")])
    defl = table([
        row(8, "X buffer, U7, at R42", "5.6–6.3 V"),
        row(9, "X sum, U7, at R41", "as 8, within 0.1 V"),
        row(10, "Y buffer, U8, at R57", "5.6–6.3 V"),
        row(11, "Y sum, U8, at R56", "as 10, within 0.1 V"),
        row(13, "X current sink 1, at R44", "2.3–2.7 V"),
        row(14, "X current sink 2, at R45", "2.3–2.7 V"),
        row(15, "Y current sink 1, at R59", "2.3–2.7 V"),
        row(16, "Y current sink 2, at R60", "2.3–2.7 V")])
    cath = table([
        row(18, "The two batteries, at PS1 pin 3", "15–19.5 V"),
        row(19, "+5 V, at C26", "4.8–5.2 V"),
        row(20, "Heater supply, at J3 pin 3, right after connecting", "0 V for about 2 s,<br>then slowly up"),
        row(20, "The same, 20 seconds after connecting", "6.0–6.5 V")])
    bright = table([
        row(21, "Brightness DAC, at R80, before you change anything", "steady, 0–5 V"),
        row(21, "BRIGHTNESS 10", "below 0.05 V"),
        row(21, "BRIGHTNESS 1", "4.1–4.6 V"),
        row(21, "BRIGHTNESS 5, then close the menu", "2.3–2.5 V"),
        row(21, "Batteries off for 10 seconds and on again", "still 2.3–2.5 V")])
    return f"""
<h1>D14-362 tube board: checklist 1, as delivered</h1>
<p>Before the hand-fitted parts are in. Date: ____________________</p>
<div class=warn><b>Only while L1 is not fitted.</b> Without it the board makes no high voltage and nothing gets above about 20 V.
Unplug before every change. If something gets hot, smells or is far off its value: unplug and stop.</div>
{plan}
<p class=s>Seen from the top. <b>G</b> is the ground hole TP5: the meter's black lead stays there, except in tests F and G.
Green: the bridge for test D. Purple: the wires for test E.</p>
<section><h2>A. Look, no power</h2><p>Compare with the picture on the last page.</p>{look}</section>
<section><h2>B. Resistance, no power</h2>{ohm}
<p class=s>Wait until the reading settles: capacitors charge first.</p></section>
<section><h2>C. USB-C plugged in, J5 open</h2>{usb}
<p class=s>5 V or 9 V: the charger or cable doesn't offer 15 V, or the charger shares its power with a second port; try another one.
0 V: stop, and check U1 and J1.</p></section>
<section><h2>D. J5 bridged</h2><p>Unplug. Solder a short wire into J5's two holes (green). Leave J2 open. Plug in.</p>{low}
<p class=s>Nothing may get hot. The LED stays dark but 2 has 15 V: check D2.</p></section>
<section><h2>E. Deflection inputs at ground</h2><p>Unplug. Join J2 pins 1, 2 and 3 with wire (purple): X and Y to ground. Plug in.</p>{defl}
<p class=s>8 and 10 read lower than in test D: that is right, the grounded inputs load the 8 V divider.</p></section>
<section><h2>F. Heater and +5 V supplies, from two 9 V batteries in series</h2>
<p><b>Unplug USB-C and leave it unplugged.</b> In PS1's empty holes: the minus end to pin 5 (<b>−</b>), the plus end to pin 3 (<b>18</b>).
Mind the polarity. One battery isn't enough: the heater supply starts at about 13–14 V.
The black lead now goes to <b>K</b> (TP3), not to G.</p>{cath}</section>
<section><h2>G. Brightness from the clock, over I2C</h2>
<p>Needs the clock firmware with BRIGHTNESS. The batteries stay on as in test F, USB-C stays unplugged. With the clock off, four wires from the controller's J3
to J7's holes, pin 1 to pin 1 (GND, 3.3 V, SDA, SCL; J7's pin 1 is the square pad). Clock on, black lead on <b>K</b>.
On the clock: menu, SETTINGS, BRIGHTNESS (the first line), left and right.</p>{bright}
<p class=s>BRIGHTNESS says NO I2C: the DAC doesn't answer. Check the batteries and the four wires, then press A on that line: the clock looks again.
Over the serial console, @bright says the same. Leave it at 5.</p></section>
<section><h2>Before you go on</h2>{ul(
    "Batteries, USB-C and the clock disconnected; the wires in J2, J5, J7 and PS1's holes removed",
    "Go on with checklist 2. <b>L1 goes in last:</b> with it the board makes up to 1750 V, lethal")}
<p class=s>Has to wait: high voltage, deflection outputs, focus, grid and blanking, rotation, the tube.</p></section>
<section class=page><h2>For test A: the board as it should arrive</h2><img class=bare src="data:image/png;base64,{bare}">
<p class=s>Rendered from the board file. Empty on purpose: J2–J8, L1, C10–C12, PS1, RV1–RV7. Turned: the USB-C socket's edge is at the top.</p></section>"""


def sheet2(plan):
    ohm = table([
        row(1, "J5 pin 2 to G", "no short: above 500 Ω", "Ω"),
        row("H1", "HT, at TP2: red on H1, black on G", "about 100–130 kΩ", "Ω"),
        row("K", "Cathode side, at TP3: red on G, black on K", "about 10 MΩ, at least 5", "Ω")])
    low = table([
        row(1, "15 V, at J5 pin 2. The red LED is on", "14.2–15.8 V"),
        row(2, "+12 V, at C6", "11.5–12.5 V"),
        row(3, "+5 V for the blanking input, at C44", "4.8–5.2 V"),
        row(4, "U3's reference, at C72", "4.9–5.1 V"),
        row("H1", "HT, at TP2", "below 15 V"),
        row("7−6", "X centre: red on 7, black on 6. Turn <b>RV4</b>", "0 V, within 0.01 V"),
        row("9−8", "Y centre: red on 9, black on 8. Turn <b>RV5</b>", "0 V, within 0.01 V")])
    rot = table([
        row("J8", "Across the 180 Ω, RV7 at one end", "below 0.05 V"),
        row("J8", "RV7 at the other end. <b>Then back to 0</b>", "5–7.6 V")])
    cath = table([
        row(10, "PS1's output, at C22", "18.5–22 V"),
        row(11, "+5 V, at C26", "4.8–5.2 V"),
        row(12, "Heater supply into the 27 Ω, at J3 pin 3,<br>20 seconds after plugging in", "6.0–6.5 V"),
        row(13, "Brightness DAC, at R80 (left at 5 in checklist 1)", "2.3–2.5 V"),
        row(14, "Blanking, at R26, beam off", "below 0.3 V"),
        row(14, "The same with the 4.5 V pack and the wire to TP9: beam on", "4.5–5.2 V")])
    probe = table([row(1, "15 V, at J5 pin 2, through the HV probe, 200 mV range", "14–16 mV", "mV")], "Meter shows")
    hv = table([
        row("H1", "HT, at TP2. <b>First of all</b>", "0.240–0.264 V"),
        row("H2", "ACC (g2, g4), at TP6, RV6 in the middle", "116–134 mV", "mV"),
        row("H3", "G5, at TP8, RV3 in the middle", "112–136 mV", "mV"),
        row("K", "Cathode, at TP3", "−1.300 to −1.460 V"),
        row("H4", "Grid rail, at TP4", "about 0.12 V more<br>negative than K")], "Meter shows")
    scope = table([
        row(5, "Q2's gate, at R9", "about 96 kHz, 0 to 15 V", "kHz"),
        row(17, "L1's current, at R6", "straight ramp to 0.5–0.9 V,<br>short spike at its start", "V")])
    rest = table([
        row("H7", "X1, at J4 pin 5, inputs at ground", "112–145 mV", "mV"),
        row("H8", "X2, at J4 pin 6, inputs at ground", "within 8 mV of H7", "mV"),
        row("H9", "Y1, at J4 pin 1, inputs at ground", "112–145 mV", "mV"),
        row("H10", "Y2, at J4 pin 2, inputs at ground", "within 8 mV of H9", "mV"),
        row("H8−H7", "X: AA cell on J2, plus on pin 1, minus on pin 2.<br>Read both, H8 minus H7", "47–57 mV more than before", "mV"),
        row("H10−H9", "Y: AA cell, plus on pin 3, minus on pin 4.<br>Read both, H10 minus H9", "28–35 mV more than before", "mV"),
        row("H2", "ACC after turning <b>RV6</b>: the mean of H9 and H10", "within 2 mV of it", "mV"),
        row("H3", "G5 after turning <b>RV3</b>: the mean of H7 and H8", "within 5 mV of it", "mV")], "Meter shows")
    mon = table([
        row(15, "DEFL_OK, at TP9 (scope)", "2.1–3.1 V"),
        row(16, "U11's output, at TP10, beam off (scope)", "4.5–5.2 V"),
        row(16, "The same, beam on (the 4.5 V pack on J2)", "below 0.3 V"),
        row(16, "Scope: switch-off with the beam on", "up to 5 V before +12 V<br>is below 6 V, within 1 ms", "ms")])
    grid = ("<table><tr><th></th><th></th><th>Where</th><th>Meter shows</th><th>Minus K</th><th>Expected difference</th></tr>"
            + "".join(f"<tr><td class=b><i></i></td><td class=n><b>{p}</b></td><td>{where}</td><td class=d>V</td>"
                      f"<td class=d>{'mV' if p != 'K' else ''}</td><td class=e>{want}</td></tr>" for p, where, want in (
                ("K", "Cathode, at TP3, <b>first</b>", "(−1.300 to −1.460 V)"),
                ("H4", "Grid rail, at TP4", "−108 to −128 mV"),
                ("H5", "g1, at TP7, beam off", "−106 to −128 mV"),
                ("H5", "g1, beam on, BRIGHTNESS 1", "−54 to −68 mV"),
                ("H5", "g1, beam on, BRIGHTNESS 10", "−39 to −51 mV"),
                ("H5", "The same, RV1 at its brighter end", "−31 to −43 mV"),
                ("H6", "Focus, at J6, RV2 at one end", "+115 to +158 mV"),
                ("H6", "Focus, RV2 at the other end", "+300 to +364 mV"),
                ("K", "Cathode once more, <b>last</b>", "within 0.003 V of the first"))) + "</table>")
    return f"""
<h1>D14-362 tube board: checklist 2, all parts, no tube</h1>
<p>After checklist 1. Low voltage first (A–C), then L1 and the high voltage (D–I). Date: ____________________</p>
<div class=warn><b>From test D on the board is lethal: +264 V down to −1650 V, −1750 V while it starts, on both sides of the board.</b>
The tube and its cables stay off for this whole sheet.</div>
{plan}
<p class=s>Seen from the top. <b>G</b> (TP5) is ground, <b>K</b> (TP3) the cathode side's own ground. <b>H</b> points and everything
round K carry high voltage once L1 is in. Green: J5's jumper. Purple: X and Y to ground, two jumpers on J2 (pins 1–2 and 3–4).</p>
<p><b>You need:</b> a multimeter with a 10 MΩ input (the VC130-1 will do); <b>an HV probe 1000:1 for 10 MΩ meters, at least 2 kV DC</b>, and a way to
fix its tip to a wire end, so that nobody holds it. Resistors 27&nbsp;Ω 5&nbsp;W and 180&nbsp;Ω 1&nbsp;W,
a 4.5 V battery pack (3 × AA), one AA cell, plastic standoffs, an insulated trimming tool, the tube's VH plugs for J4 and J6 with one or two wires crimped.
For E, G and I: a scope with 10:1 probes for at least 300 V.</p>
<div class=warn><b>From test D on the meter only ever measures through the HV probe, and always to G.</b> The VC130-1 ends at 250 V; HT alone can be
264 V. Behind the probe <b>1 mV is 1 V on the board</b>: 200 mV range for H2, H3 and H7–H10, 2 V range for H1, H4–H6 and K.</div>
<section><h2>A. Fit the parts, all but L1</h2>{ul(
    "The test wires in J2, J5, J7 and PS1's holes are out",
    "C10 and C12: plus in the square pad, at the + mark. The wrong way round they burst",
    "RV1, before soldering: about 50 kΩ between pins 1 and 2, its darker end",
    "RV7, before soldering: about 0 Ω between pins 2 and 3, no rotation current",
    "RV2–RV6, before soldering: in the middle, the same resistance from pin 2 to pins 1 and 3",
    "PS1: pin 1 in the square pad. J2, J3, J4, J6: turned as printed",
    "J5, J7, J8, C11 in; <b>L1's place still empty</b>",
    "Flux cleaned off around the high-voltage parts and under J3, J4 and J6; no solder splashes",
    "The board stands on plastic standoffs, nothing metal under it")}</section>
<section><h2>B. Resistance, no power</h2>{ohm}</section>
<section><h2>C. 15 V, still without L1</h2>
<p>The jumpers on J5 and J2, the 27 Ω between J3 pins 2 and 3, the 180 Ω across J8. Plug in USB-C. Black lead on <b>G</b>:</p>{low}
<p class=s>Only here, without L1, may a trimmer be turned with the power on.</p>
<p>Rotation: the meter across J8's two pins.</p>{rot}</section>
<section><p>Black lead on <b>K</b>:</p>{cath}
<p class=s>Beam on, only in this test: the pack's plus on J2 pin 5, minus on pin 6, <b>and a wire from its plus to TP9</b> (15). Without HT the monitor
would keep the beam off.</p>
<p>The HV probe on a voltage you know: its ground clip on <b>G</b>, its plugs in the meter as for volts.</p>{probe}
<p class=s>It has to agree with the 15 V measured above, within 0.5. All of this has to be right before L1 goes in.</p></section>
<section class=page><h2>D. L1 in, first high voltage</h2>
<div class=warn><b>For every single reading from here on:</b> 1. Unplug. 2. Wait 30 seconds. 3. HV probe, 200 mV range: H1, H2 and K all below 10 mV
(10 V). “1” alone is over-range: still charged. 4. Ground clip on G first, then fix the tip; choose the range. 5. Hands off, plug in, read. 6. Unplug.
<br><b>A 0 only counts if the ground clip is on G</b> and the probe showed the voltage before: a loose clip or plug reads 0, too.
<br>Never hold a probe or touch the board, meter or trimmers while it is on. Trimmers only when unplugged and discharged. Don't work on it alone.
If a capacitor doesn't discharge, stop.</div>{ul(
    "Unplugged. L1 soldered in; the 27 Ω, the 180 Ω, the 4.5 V pack <b>and the wire to TP9</b> removed; J2's two jumpers on",
    "Short insulated wire ends soldered to TP2, TP3, TP4, TP6, TP7 and TP8 for the probe, pointing away from each other",
    "A clear plastic cover over the board, or eye protection")}
<p>The HV probe's ground clip on <b>G</b>:</p>{hv}
<p class=s><b>Unplug at once</b> if H1 isn't 0.240–0.264 V within about two seconds, or at a hiss, crackle, smell or smoke.
H4 comes again in test H. With a bench supply (15 V on J5 pin 2, minus on TP5, limit 1.5 A) the current should settle clearly below 0.9 A.</p></section>
<section><h2>E. The boost, on the scope</h2><p>10:1 probe, its ground clip on <b>G</b> (TP5) and nowhere else, never on K. Clip on with the power off.
<b>Never put the probe on L1's pins or Q2's tab:</b> 250 V in fast edges.</p>{scope}</section>
<section><h2>F. Deflection outputs, astigmatism, geometry</h2><p>Everything through the HV probe, 200 mV range, ground clip on <b>G</b>. The routine from D for every reading.
For J4 use its VH plug with only the wires you measure. For the AA cell, take the jumper off that pair of pins only.</p>{rest}
<p class=s>A difference that falls instead of rising: the two plates or the cell are swapped. RV6 moves ACC by about 2 V per turn, RV3 G5 by about 4 V per turn.</p></section>
<section><h2>G. The monitor, and switch-off</h2><p>On the scope, DC coupled, 10:1 probes, ground clips on <b>G</b>: these are too small for the HV probe. Solder wire ends to TP9, TP10 and C6's +12 V end (2). Beam on: the 4.5 V pack, plus on J2 pin 5,
minus on pin 6; no wire to TP9 any more.</p>{mon}
<p class=s>Scope: TP10 and +12 V on two 10:1 probes, 0.2 ms/div, single sweep, trigger on +12 V falling. Pull the USB-C plug, not J5's jumper.
A storage scope is best; on an analog one repeat it in a dark room. If TP10 stays low: no tube on this board, a still spot would burn its screen.</p></section>
<section><h2>H. Grid and focus</h2>
<div class=warn><b>The ground clip stays on G, never on K.</b> Every point is measured to ground through the HV probe, one after the other, with the routine
from D; then subtract K. All on the 2 V range, so that the meter's own error mostly cancels.</div>
<p>Beam on: the 4.5 V pack as in G. Turn RV1 and RV2 only when unplugged and discharged, with the insulated tool.
For J6 use its plug with one wire.</p>{grid}
<p class=s>For BRIGHTNESS, wire the controller's J3 to J7, pin 1 to pin 1, while the board is unplugged; J7 is on the ground side. It may be changed with the
gamepad while the board is on. Example: g1 −1.432 V, K −1.375 V: −57 mV, so −57 V. The result can be about 3 V off. If g1 comes closer to K than 30 mV: unplug, that
could harm the tube. K differs at the end by more than 3 mV: something drifts, measure again.</p></section>
<section><h2>I. The clock through the board, on the scope</h2>
<p>Unplugged: J2's jumpers and batteries off, the circle generator's J6 to J2. Two 10:1 probes: X to H7, Y to H9, both ground clips on G, inputs on AC, XY mode.
Then power the clock and the board.</p>{ul(
    "The clock's picture shows, turned by 180° and flatter than usual: about 0.6 as high as wide, at the same scope gain",
    "Lines and circles are clean, without kinks or flat edges",
    "After 10 minutes, nothing discoloured and no smell. <b>Don't feel for warm parts:</b> Q2 gets up to about 100 °C by the estimate; use a thermometer")}
<p class=s>With ±2.5 V at J2 a circle is about 85 V wide and 51 V high at the board: 8.5 V and 5.1 V at the scope, behind the 10:1 probes.</p></section>
<section><h2>Before the tube</h2>{ul(
    "All values above are right and written down",
    "RV1 at its darker end, RV2 in the middle, RV7 at 0, BRIGHTNESS 1",
    "Unplugged and discharged; clips and wire ends removed. Those at TP3 and TP7 may stay, apart from each other, for the cut-off",
    "J3, J4 and J6 always go on together, or none of them")}
<p class=s>Has to wait for the tube: its cut-off and R79 (do that first: README, “Brightness”), beam, focus, rotation.</p></section>"""


main()
