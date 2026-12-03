"""The arcade scope clock circle generator as data: every part, its pin -> net map and its place
on the A3 sheet. hardware/tools/gen_schematic.py turns this into circle-generator.kicad_sch.

Signal chain (see scope-clock-design.md, "Circle generator board"):

  SIN_SQ/COS_SQ (5 V logic from the controller)
    -> 74LVC2G04 powered from the 2.5 V reference: clean 2.5 V p-p squares
    -> MFB bandpass per channel, f0 = 31.25 kHz, Q ~ 20, gain ~ -3.8: SIN_A, COS_A ~ +-6 V
    -> unity inverter: NSIN_A
    -> DG409: X always gets SIN_A (through section a, so X and Y see the same switch);
       Y gets COS_A / SIN_A / NSIN_A / 0 V by MUX_A1..A0 = 00 / 01 / 10 / 11
    -> DAC8812 (16-bit multiplying DAC): X_SHAPE = -X_REF * Dx / 65536, same for Y
    -> inverting summer per axis: X_DRV = -(0.4 * X_SHAPE + 2 * (X_POS - 1.25 V))
       X_POS from the MCP4922 (0..2.5 V); -2.5 V through 20k centres it
    -> 100 ohm -> X_OUT / Y_OUT: +-2.5 V range, +-2.44 V largest circle (interface levels)

Values, following Oscilloscope Clock II's analog card (s2_analogue2, 2012) and adapted:
- MFB bandpass: Clock II uses 22k in, 56R shunt, 2n2 + 2n2 NP0, 68k + 50k 20-turn trim in
  the feedback, TL081 at +-12 V, f0 31.25 kHz, Q ~ 20. Here the square wave is 2.5 V p-p
  (Clock II: 5 V straight from the AVR), so the input resistor is 12k for a gain of ~3.8,
  the shunt 59R keeps f0, and the feedback is 82k + 20k trim: +-5.5 % tuning range
  instead of +-14 %, so the 25-turn trimmer sets the phase more finely (about 10 deg per
  turn instead of 23). Centre: R3 = 92k, f0 = 31.3 kHz, Q = pi f0 C R3 = 19.9.
  Third harmonic after the filter: about -44 dB.
- Both filters have a tuning trimmer (as in Clock II); they're the only trimmers. Sine/
  cosine amplitude match, size and centre are calibrated in firmware.
- OPA1655 (single, 56 MHz) for the two filters, one per channel: the PCB lays out both
  filter channels as identical copies (placement.py). OPA1678 (dual, 16 MHz) elsewhere.
- Clock II uses one AD7304 (quad 8-bit, voltage output) for size and position. Here: DAC8812
  (2x 16-bit, current output, VREF +-15 V) for size, MCP4922 (2x 12-bit) for position;
  both load on SPI and update together on LDAC (low = update). (First design: AD5415,
  replaced because JLC doesn't stock it; the DAC8812 is in stock and has 16 bits.)

DAC8812 notes (TI SBAS349F, https://www.ti.com/lit/ds/symlink/dac8812.pdf):
- RFBx to the I/V op-amp output, IOUTx to its -input, AGNDx to GND: VOUT = -VREF x D/65536.
  Reference inputs 5k +-20 % (the DG409's ~100 R on-resistance takes ~2 %, the same on X
  and Y), multiplying bandwidth 10 MHz. CFB 4-20 pF suggested: 6.8 pF C0G (0.3 deg at
  31 kHz with the 5k RFB).
- 18-bit words, MSB first, rising CLK edge: A1 A0 D15..D0; A1 A0 = 01 DAC A (X), 10 DAC B
  (Y), 11 both. CS high loads the input register, LDAC low (level) copies both to the DACs.
- RS (reset) high = inactive; MSB = GND: power-on and reset give zero scale (no shape).
- VDD only drives the switches; TI wants it clean: +5VA (behind a ferrite) with 10 nF and
  1 uF at the pin, as the datasheet suggests.

Power: from the separate power board (hardware/power) over J1: +5 V (USB-C, for the
controller and the logic) and +-14.5 V (TPS65131 behind LC filters). L78L12 / L79L12 here
make the analog +-12 V right next to the op-amps. +5VA (DAC supplies, mux enable) is +5 V
behind a ferrite. REF5025 (from +12 V) makes +2V5 for the square-wave gate and the
position DACs; an op-amp inverts it to -2V5 for centring. +3V3 (XC6206) for the interface
logic.

Blanking and beam protection (3.3 V logic, 74LVC: 5 V tolerant inputs):
- SYNC and BLANK from the controller through a 74LVC2G17, 100k pull-downs: an unplugged
  controller means BLANK low (dark) and no SYNC.
- Spot killer: 74LVC1G123 retriggered by SYNC, ~100 us (3 orbits). ALIVE = Q.
- BLANK_OK = BLANK AND ALIVE (74LVC1G08), then a 74LVC1G86 with jumper JP1 for the Z input
  polarity (no jumper / 1-2: high = beam on; 2-3: inverted).
- BLANK_OUT and SYNC_OUT through 100 ohm to the Z BNC and the 2x5 display header.
"""
from parts import *

TITLE = "Arcade scope clock circle generator"
REV = "0.1"
PAPER = "A2"
COMMENTS = ["Values and decisions: hardware/circle-generator/tools/design.py"]

POWER_NETS = {"GND", "+15V", "-15V", "+12V", "-12V", "+5V", "+5VA", "+3V3", "+2V5"}   # -2V5 is a label: an op-amp drives it

FP_SOIC8 = "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm"
FP_SOT23_3 = "Package_TO_SOT_SMD:SOT-23-3"
FP_SOT23_5 = "Package_TO_SOT_SMD:SOT-23-5"
FP_SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"
FP_SSOP8 = "Package_SO:SSOP-8_2.95x2.8mm_P0.65mm"
FP_TSSOP16 = "Package_SO:TSSOP-16_4.4x5mm_P0.65mm"
FP_FB = "Inductor_SMD:L_0805_2012Metric"
FP_BNC = "Connector_Coaxial:BNC_Amphenol_B6252HB-NPP3G-50_Horizontal"
FP_IDC20 = "Connector_IDC:IDC-Header_2x10_P2.54mm_Vertical"
FP_IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
FP_HDR3 = "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical"

# ---------------------------------------------------------------- helpers
_count = {}


def nref(prefix):
    _count[prefix] = _count.get(prefix, 0) + 1
    return f"{prefix}{_count[prefix]}"


def r(value, x, y, a, b, **kw):
    """Resistor, vertical (a on top) or rot=90 horizontal (a on the left)."""
    R(nref("R"), value, x, y, a, b, **kw)


def c(value, x, y, a, b="GND", **kw):
    C(nref("C"), value, x, y, a, b, **kw)


def opamp(ref, a_xy, b_xy, pwr_xy, a, b):
    """OPA1678: a/b = (out, minus, plus) for units A and B; unit 3 is the supply (+-12 V).
    Its two 100 nF decoupling caps sit right of the power unit."""
    nets = {"1": a[0], "2": a[1], "3": a[2], "7": b[0], "6": b[1], "5": b[2], "8": "+12V", "4": "-12V"}
    part(ref, "Amplifier_Operational:OPA1678", "OPA1678", FP_SOIC8, *a_xy, nets,
         units={2: (*b_xy, 0), 3: (*pwr_xy, 0)}, mpn="OPA1678IDR")
    c("100nF", pwr_xy[0] + 5, pwr_xy[1] - 2, "+12V")
    c("100nF", pwr_xy[0] + 8, pwr_xy[1] + 2, "GND", "-12V")


GROUPS, NOTES = [], []


def group(title, x0, y0, x1, y1):
    GROUPS.append((title, x0, y0, x1, y1))


# ================================================================ power  (x 4-74, y 6-62)
group("Power in (from the power board): +5 V, +-15 V; +-12 V LDOs, 3.3 V", 4, 6, 74, 62)
# J1 from the power board (hardware/power): +5 V straight from USB-C, +-14.5 V from its
# TPS65131 behind LC filters. The analog rails are regulated here, next to their loads.
FP_JST5 = "Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical"
FP_SOT89 = "Package_TO_SOT_SMD:SOT-89-3"
part("J1", "Connector_Generic:Conn_01x05", "Power in", FP_JST5, 8, 20,
     {"1": "+5V", "2": "GND", "3": "+15V", "4": "GND", "5": "-15V"}, mpn="JST B5B-XH-A")
C("C1", "22uF", 16, 24, "+5V", fp=FP_C1206)
part("U1", "Regulator_Linear:L78L12_SOT89", "L78L12", FP_SOT89, 36, 14,
     {"3": "+15V", "2": "GND", "1": "+12V"}, mpn="L78L12ACUTR")
part("U2", "Regulator_Linear:L79L12_SOT89", "L79L12", FP_SOT89, 36, 30,
     {"1": "GND", "2": "-15V", "3": "-12V"}, mpn="L79L12ACUTR")
C("C2", "1uF 25V", 26, 16, "+15V", fp=FP_C0805)
C("C3", "1uF 25V", 26, 32, "GND", "-15V", fp=FP_C0805)
C("C4", "10uF 25V", 48, 16, "+12V", fp=FP_C1206)
C("C5", "10uF 25V", 48, 32, "GND", "-12V", fp=FP_C1206)
C("C6", "100nF", 54, 16, "+12V")
C("C7", "100nF", 54, 32, "GND", "-12V")
_count["C"] = 11      # C8-C11 free: keeps the numbering of the rest of the board
# +5VA: +5 V behind a ferrite, for the DACs and the mux enable
part("FB2", "Device:FerriteBead", "600R@100MHz", FP_FB, 12, 54, {"1": "+5V", "2": "+5VA"})
c("10uF", 18, 56, "+5VA", fp=FP_C0805)
c("100nF", 22, 56, "+5VA")
# +3V3 for the interface logic
part("U4", "Regulator_Linear:XC6206PxxxMR", "XC6206P332MR", FP_SOT23_3, 46, 54,
     {"3": "+5V", "1": "GND", "2": "+3V3"}, lcsc="C5446", mpn="XC6206P332MR")
c("1uF", 38, 56, "+5V")
c("1uF", 54, 56, "+3V3")
NOTES += [("+-14.5 V in: the 78L12 / 79L12 need ~1.7 V headroom", 6, 40)]

# ================================================================ filters  (x 78-160, y 6-62)
group("Square waves (2.5 V p-p) and bandpass filters, f0 = 31.25 kHz, Q ~ 20", 78, 6, 160, 62)
part("U6", "74xGxx:74LVC2G04", "74LVC2G04", FP_SOT23_6, 86, 16,
     {"1": "SIN_SQ", "6": "SIN_SQ_C", "3": "COS_SQ", "4": "COS_SQ_C", "5": "+2V5", "2": "GND"},
     units={2: (86, 40, 0), 3: (86, 54, 0)}, mpn="SN74LVC2G04DBVR")
c("100nF", 92, 56, "+2V5")


def bandpass(sig, x, y):
    """MFB bandpass, inverting: SQ_C -> 1uF -> 12k -> N1; 59R N1-GND; 2n2 N1-out (A);
    2n2 N1-INV; 82k + 20k trimmer from out (A) to INV."""
    c("1uF", x, y, f"{sig}_SQ_C", f"{sig}_AC", rot=90)
    r("12k 1%", x + 12, y, f"{sig}_AC", f"{sig}_N1", rot=90)
    r("59R 1%", x + 20, y + 6, f"{sig}_N1", "GND")
    c("2.2nF C0G 1%", x + 26, y - 6, f"{sig}_N1", f"{sig}_A", rot=90, fp=FP_C0805)
    c("2.2nF C0G 1%", x + 26, y + 4, f"{sig}_N1", f"{sig}_INV", rot=90, fp=FP_C0805)
    r("82k 1%", x + 40, y - 10, f"{sig}_A", f"{sig}_T", rot=90)
    part(nref("RV"), "Device:R_Potentiometer_Trim", "20k 25-turn", FP_TRIM, x + 52, y - 10,
         {"1": f"{sig}_T", "2": f"{sig}_INV", "3": f"{sig}_INV"}, mpn="Bourns 3296W-1-203LF", rot=90)


bandpass("SIN", 100, 20)
bandpass("COS", 100, 44)
# Filter op-amps: two single OPA1655 (56 MHz: ~1800x open-loop gain at 31 kHz, above the
# 2 Q^2 ~ 800 a Q-20 bandpass wants), so both filter channels have identical footprints
# and the PCB can carry them as exact copies. U7 = sine; U18 (cosine) is at the end of
# this file to keep the reference numbering.
FP_OPA1655 = FP_SOIC8


def opamp1(ref, xy, out, minus, plus):
    part(ref, "Amplifier_Operational:OPA1655D", "OPA1655", FP_OPA1655, *xy,
         {"6": out, "2": minus, "3": plus, "7": "+12V", "4": "-12V", "1": None, "5": None, "8": None},
         mpn="OPA1655DR")
    c("100nF", xy[0] - 8, xy[1] + 8, "+12V")
    c("100nF", xy[0] - 4, xy[1] + 8, "GND", "-12V")


opamp1("U7", (148, 22), "SIN_A", "SIN_INV", "GND")
NOTES += [("Only trimmers on the board: RV1/RV2 tune each filter to 31.25 kHz (phase)", 96, 60)]

# ================================================================ mux, size DACs  (x 164-232, y 6-96)
group("Shape mux, size DACs (DAC8812)", 164, 6, 229, 96)
part("U9", "ScopeClock:DG409", "DG409", FP_SOIC16, 186, 26,
     {"4": "SIN_A", "5": "SIN_A", "6": "SIN_A", "7": "SIN_A", "8": "X_REF",
      "13": "COS_A", "12": "SIN_A", "11": "NSIN_A", "10": "GND", "9": "Y_REF",
      "1": "MUX_A0", "16": "MUX_A1", "2": "+5VA", "14": "+12V", "3": "-12V", "15": "GND"},
     mpn="DG409DY-E3")
c("100nF", 204, 14, "+12V")
c("100nF", 208, 14, "GND", "-12V")
NOTES += [("Y: A1 A0 = 00 cos (circle), 01 sin (/), 10 -sin (\\), 11 0 V", 168, 44),
          ("X: always sin, through section a for equal delay", 168, 46)]
part("U10", "ScopeClock:DAC8812", "DAC8812", FP_TSSOP16, 186, 72,
     {"11": "CS_SIZE", "16": "SCK", "9": "MOSI", "15": "LDAC", "10": "+5VA", "14": "GND",
      "13": "+5VA", "12": "GND",
      "2": "X_REF", "3": "X_IOUT", "1": "X_SHAPE", "4": "GND",
      "7": "Y_REF", "6": "Y_IOUT", "8": "Y_SHAPE", "5": "GND"},
     mpn="DAC8812IBPWR")
c("10nF", 172, 88, "+5VA")
c("1uF", 176, 88, "+5VA")
# U11: current-to-voltage for the DAC8812 (A = X, B = Y), 6.8 pF across RFB
opamp("U11", (220, 58), (220, 76), (212, 88), ("X_SHAPE", "X_IOUT", "GND"), ("Y_SHAPE", "Y_IOUT", "GND"))
c("6.8pF C0G", 220, 52, "X_IOUT", "X_SHAPE", rot=90)
c("6.8pF C0G", 220, 70, "Y_IOUT", "Y_SHAPE", rot=90)

# ================================================================ reference, position DAC  (x 4-74, y 66-120)
group("2.5 V reference, -2.5 V, position DAC", 4, 66, 74, 120)
part("U5", "Reference_Voltage:REF5025ID", "REF5025", FP_SOIC8, 18, 78,
     {"2": "+12V", "4": "GND", "6": "+2V5", "5": "REF_NR", "3": None, "1": None, "7": None, "8": None},
     mpn="REF5025IDR")
c("1uF", 8, 90, "+12V")
c("1uF", 30, 90, "REF_NR")               # noise reduction
c("10uF", 34, 90, "+2V5", fp=FP_C0805)
part("U12", "Analog_DAC:MCP4922", "MCP4922", FP_SOIC14, 56, 86,
     {"1": "+5VA", "3": "CS_POS", "4": "SCK", "5": "MOSI", "8": "LDAC", "9": "+5VA",
      "14": "X_POS", "10": "Y_POS", "13": "+2V5", "11": "+2V5", "12": "GND",
      "2": None, "6": None, "7": None},
     mpn="MCP4922-E/SL")
c("100nF", 66, 104, "+5VA")
# U8: A = sine inverter (NSIN_A), B = -2.5 V for centring
r("10k 0.1%", 12, 110, "+2V5", "N25_INV", rot=90)
r("10k 0.1%", 24, 104, "N25_INV", "-2V5", rot=90)

# ================================================================ summers, outputs  (x 78-160, y 66-120)
group("Inverter, summers (size + position), outputs", 78, 66, 160, 120)
r("10k 0.1%", 84, 80, "SIN_A", "NSIN_INV", rot=90)
r("10k 0.1%", 116, 72, "NSIN_INV", "NSIN_A", rot=90)
opamp("U8", (122, 78), (36, 112), (138, 76), ("NSIN_A", "NSIN_INV", "GND"), ("-2V5", "N25_INV", "GND"))


def summer(axis, x, y):
    r("49.9k 0.1%", x, y - 4, f"{axis}_SHAPE", f"{axis}_SUM", rot=90)
    r("10k 0.1%", x, y, f"{axis}_POS", f"{axis}_SUM", rot=90)
    r("20k 0.1%", x, y + 4, "-2V5", f"{axis}_SUM", rot=90)
    r("20k 0.1%", x + 14, y - 8, f"{axis}_SUM", f"{axis}_DRV", rot=90)
    r("100R", x + 32, y, f"{axis}_DRV", f"{axis}_OUT", rot=90)


summer("X", 84, 92)
summer("Y", 84, 110)
opamp("U13", (104, 94), (104, 112), (128, 116), ("X_DRV", "X_SUM", "GND"), ("Y_DRV", "Y_SUM", "GND"))
part("J3", "Connector:Conn_Coaxial", "X", FP_BNC, 144, 88, {"1": "X_OUT", "2": "GND"})
part("J4", "Connector:Conn_Coaxial", "Y", FP_BNC, 144, 98, {"1": "Y_OUT", "2": "GND"})
part("J5", "Connector:Conn_Coaxial", "Z", FP_BNC, 144, 108, {"1": "BLANK_OUT", "2": "GND"})
NOTES += [("X_DRV = -(0.4 X_SHAPE + 2 (X_POS - 1.25 V)): +-2.5 V range", 116, 70)]

# ================================================================ blanking  (x 164-232, y 100-146)
group("Blanking, spot killer, Z polarity (3.3 V logic)", 164, 100, 229, 146)
part("U14", "74xGxx:74LVC2G17", "74LVC2G17", FP_SOT23_6, 180, 108,
     {"1": "SYNC", "6": "SYNC_3", "3": "BLANK", "4": "BLANK_3", "5": "+3V3", "2": "GND"},
     units={2: (180, 128, 0), 3: (172, 140, 0)}, mpn="SN74LVC2G17DBVR")
c("100nF", 178, 142, "+3V3")
r("100k", 170, 112, "SYNC", "GND")
r("100k", 170, 132, "BLANK", "GND")
part("U15", "74xGxx:74LVC1G123", "74LVC1G123", FP_SSOP8, 200, 110,
     {"1": "GND", "2": "SYNC_3", "3": "+3V3", "5": "ALIVE", "6": "SK_C", "7": "SK_RC",
      "4": "GND", "8": "+3V3"},
     units={2: (190, 140, 0)}, mpn="SN74LVC1G123DCTR")
c("100nF", 196, 142, "+3V3")
r("10k", 214, 104, "+3V3", "SK_RC")
c("10nF C0G", 222, 106, "SK_C", "SK_RC", rot=90, fp=FP_C0805)   # ~100 us: 3 missed orbits
part("U16", "74xGxx:74LVC1G08", "74LVC1G08", FP_SOT23_5, 200, 126,
     {"1": "BLANK_3", "2": "ALIVE", "4": "BLANK_OK", "5": "+3V3", "3": "GND"},
     mpn="SN74LVC1G08DBVR")
part("U17", "74xGxx:74LVC1G86", "74LVC1G86", FP_SOT23_5, 218, 126,
     {"1": "BLANK_OK", "2": "BLANK_POL", "4": "BLANK_DRV", "5": "+3V3", "3": "GND"},
     mpn="SN74LVC1G86DBVR")
c("100nF", 204, 142, "+3V3")
c("100nF", 208, 142, "+3V3")
part("JP1", "Connector_Generic:Conn_01x03", "Z polarity", FP_HDR3, 226, 138,
     {"1": "GND", "2": "BLANK_POL", "3": "+3V3"})
r("10k", 216, 140, "BLANK_POL", "GND")
r("100R", 218, 118, "BLANK_DRV", "BLANK_OUT", rot=90)
r("100R", 186, 118, "SYNC_3", "SYNC_OUT", rot=90)

# ================================================================ connectors  (x 4-74, y 124-160)
group("Controller link (2x10, same pinout as controller J1), display interface (2x5)", 4, 124, 112, 160)
part("J2", "Connector_Generic:Conn_02x10_Odd_Even", "From controller", FP_IDC20, 24, 140, {
    "1": "GND", "2": "SIN_SQ", "3": "GND", "4": "COS_SQ", "5": "GND", "6": "SYNC",
    "7": "GND", "8": "BLANK", "9": "GND", "10": "LDAC", "11": "GND", "12": "SCK",
    "13": "MOSI", "14": "GND", "15": "CS_SIZE", "16": "CS_POS", "17": "MUX_A0",
    "18": "MUX_A1", "19": "+5V", "20": "+5V"})
part("J6", "Connector_Generic:Conn_02x05_Odd_Even", "Display (scope / tube board)", FP_IDC10, 64, 140, {
    "1": "X_OUT", "2": "GND", "3": "Y_OUT", "4": "GND", "5": "BLANK_OUT", "6": "GND",
    "7": "SYNC_OUT", "8": "GND", "9": "GND", "10": None})
for i, net in enumerate(("SIN_A", "COS_A", "NSIN_A", "X_REF", "Y_REF", "GND", "GND")):
    TP(nref("TP"), net, 82 + 4 * i, 132)
for i in range(4):
    part(nref("H"), "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3", 82 + 4 * i, 150, {})

opamp1("U18", (148, 46), "COS_A", "COS_INV", "GND")

PWR_FLAGS = {
    "GND": (8 * G, 28 * G),
    "+5V": (16 * G, 10 * G),     # from J1 (passive pins)
    "+15V": (22 * G, 10 * G),
    "-15V": (22 * G, 38 * G),
    "+5VA": (16 * G, 50 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com and lcsc.com on 2026-12-01. JLC basic parts
# where there are any; the 0.1 % resistors and C0G caps are extended parts. THT parts
# are hand-fitted (cheaper than JLC's THT assembly): their order numbers are in the MPN.
# All ICs are assembled by JLC: hand-soldering them meant a separate Mouser order that
# cost more than JLC's extended-part fees (and the AD5415, not stocked at JLC, is replaced
# by the DAC8812, which is).
JLC = {
    ('10nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C57112', '0603B103K500NT'),
    ('100R', 'Resistor_SMD:R_0603_1608Metric'): ('C22775', '0603WAF1000T5E'),
    ('100k', 'Resistor_SMD:R_0603_1608Metric'): ('C25803', '0603WAF1003T5E'),
    ('100nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C14663', 'CC0603KRX7R9BB104'),
    ('10k 0.1%', 'Resistor_SMD:R_0603_1608Metric'): ('C374544', 'AR03BTDX1002A010'),
    ('10k', 'Resistor_SMD:R_0603_1608Metric'): ('C25804', '0603WAF1002T5E'),
    ('10nF C0G', 'Capacitor_SMD:C_0805_2012Metric'): ('C237168', '0805N103J500CT'),
    ('10uF 25V', 'Capacitor_SMD:C_1206_3216Metric'): ('C13585', 'CL31A106KBHNNNE'),
    ('10uF', 'Capacitor_SMD:C_0805_2012Metric'): ('C15850', 'CL21A106KAYNNNE'),
    ('12k 1%', 'Resistor_SMD:R_0603_1608Metric'): ('C22790', '0603WAF1202T5E'),
    ('1uF 25V', 'Capacitor_SMD:C_0805_2012Metric'): ('C28323', 'CL21B105KBFNNNE'),
    ('1uF', 'Capacitor_SMD:C_0603_1608Metric'): ('C15849', 'CL10A105KB8NNNC'),
    ('2.2nF C0G 1%', 'Capacitor_SMD:C_0805_2012Metric'): ('C541569', 'CC0805FKNPO9BN222'),
    ('6.8pF C0G', 'Capacitor_SMD:C_0603_1608Metric'): ('C1679', '0603CG6R8C500NT'),
    ('20k 0.1%', 'Resistor_SMD:R_0603_1608Metric'): ('C154077', 'MCT06030D2002BP500'),
    ('22uF', 'Capacitor_SMD:C_1206_3216Metric'): ('C12891', 'CL31A226KAHNNNE'),
    ('49.9k 0.1%', 'Resistor_SMD:R_0603_1608Metric'): ('C705780', 'RT0603BRD0749K9L'),
    ('59R 1%', 'Resistor_SMD:R_0603_1608Metric'): ('C321956', 'RS-03K59R0FT'),
    ('82k 1%', 'Resistor_SMD:R_0603_1608Metric'): ('C23254', '0603WAF8202T5E'),
}
BY_REF = {
    'U1': ('C69601', 'L78L12ACUTR'),
    'U2': ('C157399', 'L79L12ACUTR'),
    'FB2': ('C1017', 'GZ2012D601TF'),
    'U4': ('C5446', 'XC6206P332MR-G'),
    'U6': ('C10428', 'SN74LVC2G04DBVR'),
    'U7': ('C4366899', 'OPA1655DR'),
    'U18': ('C4366899', 'OPA1655DR'),
    'U8': ('C192421', 'OPA1678IDR'),
    'U11': ('C192421', 'OPA1678IDR'),
    'U13': ('C192421', 'OPA1678IDR'),
    'U9': ('C142533', 'DG409DY-T1-E3'),
    'U12': ('C39851', 'MCP4922-E/SL'),
    'U5': ('C544535', 'REF5025IDR'),
    'U14': ('C10429', 'SN74LVC2G17DBVR'),
    'U15': ('C123302', 'SN74LVC1G123DCTR'),
    'U16': ('C7666', 'SN74LVC1G08DBVR'),
    'U17': ('C402161', 'SN74LVC1G86DBVR'),
    'U10': ('C2876998', 'DAC8812IBPWR'),
    'J1': ('', 'JST B5B-XH-A (LCSC C157991)'),
    'J2': ('', '2x10 box header 2.54 (LCSC C160781)'),
    'J6': ('', '2x5 box header 2.54 (LCSC C5665)'),
    'J3': ('', 'Amphenol B6252HB-NPP3G-50 (LCSC C22457552)'),
    'J4': ('', 'Amphenol B6252HB-NPP3G-50 (LCSC C22457552)'),
    'J5': ('', 'Amphenol B6252HB-NPP3G-50 (LCSC C22457552)'),
    'RV1': ('', 'Bourns 3296W-1-203LF (LCSC C34845)'),
    'RV2': ('', 'Bourns 3296W-1-203LF (LCSC C34845)'),
    'JP1': ('', '1x3 pin header 2.54 + jumper'),
}
finish(jlc=JLC, by_ref=BY_REF)

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (2, "IDC socket 2×5, 2.54 mm, for 1.27 mm ribbon", "", "Ribbon J6 to the tube board's J2"),
    ("~15 cm", "Flat ribbon cable, 10-way, 1.27 mm", "", "Ribbon J6 to the tube board's J2"),
    (3, "BNC–BNC cable", "only with an oscilloscope as the display", "X, Y, Z to the scope"),
]
