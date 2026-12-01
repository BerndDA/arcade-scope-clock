"""The scope clock circle generator as data: every part, its pin -> net map and its place
on the A3 sheet. hardware/tools/gen_schematic.py turns this into circle-generator.kicad_sch.

Signal chain (see scope-clock-design.md, "Circle generator board"):

  SIN_SQ/COS_SQ (5 V logic from the controller)
    -> 74LVC2G04 powered from the 2.5 V reference: clean 2.5 V p-p squares
    -> MFB bandpass per channel, f0 = 31.25 kHz, Q ~ 20, gain ~ -3.8: SIN_A, COS_A ~ +-6 V
    -> unity inverter: NSIN_A
    -> DG409: X always gets SIN_A (through section a, so X and Y see the same switch);
       Y gets COS_A / SIN_A / NSIN_A / 0 V by MUX_A1..A0 = 00 / 01 / 10 / 11
    -> AD5415 (12-bit multiplying DAC, unipolar): X_SHAPE = -X_REF * Dx / 4096, same for Y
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
- Clock II uses one AD7304 (quad 8-bit, voltage output) for size and position. Here: AD5415
  (2x 12-bit, current output, VREF +-10 V) for size, MCP4922 (2x 12-bit) for position;
  both load on SPI and update together on LDAC (low = update).

AD5415 notes (datasheet Rev. F, docs/datasheets/AD5415.pdf):
- Unipolar wiring per Figure 34: R1x and RFBx to the op-amp output, R2x, R2_3x, R3x to
  AGND, IOUT2x to AGND; 1-2 pF across RFB for fast op-amps (here 2.2 pF C0G).
- 16-bit words, C3..C0 + 12 data bits, falling SCLK edge by default.
  0011 = load input register A, 0110 = load input register B (then LDAC low updates both),
  1101 = control word (disable SDO / daisy-chain at start-up: SDO isn't connected).

Power: 15 VAC wall transformer (no mains on the board) -> half-wave rectifiers -> RAW_P
~ +20 V, RAW_N ~ -20 V. L7812 / L7912 for the analog rails. AP63205 buck (3.8-32 V in,
1.1 MHz) makes +5 V for the controller (Pico 2 W, up to ~300 mA in Wi-Fi bursts) and the
logic, behind a ferrite on its input. +5VA (DAC supplies, mux enable) is +5 V behind a
second ferrite. REF5025 (from +12 V) makes +2V5 for the square-wave gate and the position
DACs; an op-amp inverts it to -2V5 for centring. +3V3 (XC6206) for the interface logic.
Use 15 VAC, not 12: the 7812 needs ~14.5 V at the bottom of the ripple. An unloaded
15 VAC transformer can reach ~28 V on RAW_P: below the AP63205's 32 V and the caps' 35 V.

Blanking and beam protection (3.3 V logic, 74LVC: 5 V tolerant inputs):
- SYNC and BLANK from the controller through a 74LVC2G17, 100k pull-downs: an unplugged
  controller means BLANK low (dark) and no SYNC.
- Spot killer: 74LVC1G123 retriggered by SYNC, ~100 us (3 orbits). ALIVE = Q.
- BLANK_OK = BLANK AND ALIVE (74LVC1G08), then a 74LVC1G86 with jumper JP1 for the Z input
  polarity (no jumper / 1-2: high = beam on; 2-3: inverted).
- BLANK_OUT and SYNC_OUT through 100 ohm to the Z BNC and the 2x5 display header.
"""
from parts import *

TITLE = "Scope clock circle generator"
REV = "0.1"
PAPER = "A2"
COMMENTS = ["Values and decisions: hardware/circle-generator/tools/design.py"]

POWER_NETS = {"GND", "+12V", "-12V", "+5V", "+5VA", "+3V3", "+2V5"}   # -2V5 is a label: an op-amp drives it

FP_SOIC8 = "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm"
FP_SOT23_3 = "Package_TO_SOT_SMD:SOT-23-3"
FP_SOT23_5 = "Package_TO_SOT_SMD:SOT-23-5"
FP_SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"
FP_TSOT23_6 = "Package_TO_SOT_SMD:TSOT-23-6"
FP_SSOP8 = "Package_SO:SSOP-8_2.95x2.8mm_P0.65mm"
FP_TSSOP24 = "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm"
FP_TO220 = "Package_TO_SOT_THT:TO-220-3_Vertical"
FP_SMA = "Diode_SMD:D_SMA"
FP_CP_4700 = "Capacitor_THT:CP_Radial_D16.0mm_P7.50mm"
FP_CP_2200 = "Capacitor_THT:CP_Radial_D12.5mm_P5.00mm"
FP_CP_47 = "Capacitor_SMD:CP_Elec_6.3x5.4"
FP_FB = "Inductor_SMD:L_0805_2012Metric"
FP_L_BUCK = "Inductor_SMD:L_Bourns-SRN4018"
FP_FUSE = "Fuse:Fuse_1812_4532Metric"
FP_BNC = "Connector_Coaxial:BNC_Amphenol_B6252HB-NPP3G-50_Horizontal"
FP_IDC20 = "Connector_IDC:IDC-Header_2x10_P2.54mm_Vertical"
FP_IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
FP_HDR3 = "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical"
FP_TERM2 = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal"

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


def cp(value, fp, x, y, plus, minus):
    part(nref("C"), "Device:C_Polarized", value, fp, x, y, {"1": plus, "2": minus})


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
group("Power: 15 VAC in, +-12 V linear, 5 V buck, 3.3 V", 4, 6, 74, 62)
part("J1", "Connector:Screw_Terminal_01x02", "15 VAC", FP_TERM2, 8, 16, {"1": "AC_RAW", "2": "GND"})
part("F1", "Device:Polyfuse", "0.5A hold", FP_FUSE, 16, 12, {"1": "AC_RAW", "2": "AC_IN"}, rot=90)
part("D1", "Device:D", "M7", FP_SMA, 26, 12, {"1": "RAW_P", "2": "AC_IN"}, mpn="M7 (1N4007, SMA)")
part("D2", "Device:D", "M7", FP_SMA, 26, 22, {"1": "AC_IN", "2": "RAW_N"}, mpn="M7 (1N4007, SMA)")
cp("4700uF 35V", FP_CP_4700, 34, 14, "RAW_P", "GND")
cp("2200uF 35V", FP_CP_2200, 34, 24, "GND", "RAW_N")
c("330nF", 40, 14, "RAW_P", fp=FP_C0805)
c("330nF", 40, 24, "GND", "RAW_N", fp=FP_C0805)
part("U1", "Regulator_Linear:L7812", "L7812", FP_TO220, 52, 12, {"1": "RAW_P", "2": "GND", "3": "+12V"})
part("U2", "Regulator_Linear:L7912", "L7912", FP_TO220, 52, 24, {"1": "GND", "2": "RAW_N", "3": "-12V"})
cp("47uF 25V", FP_CP_47, 64, 14, "+12V", "GND")
cp("47uF 25V", FP_CP_47, 64, 24, "GND", "-12V")
# buck: RAW_P -> FB1 -> BUCK_IN -> AP63205 (fixed 5 V) -> L1 -> +5 V
part("FB1", "Device:FerriteBead", "600R@100MHz 2A", FP_FB, 12, 38, {"1": "RAW_P", "2": "BUCK_IN"})
c("10uF 50V", 18, 40, "BUCK_IN", fp=FP_C1206)
c("100nF 50V", 22, 40, "BUCK_IN")
part("U3", "Regulator_Switching:AP63205WU", "AP63205WU", FP_TSOT23_6, 34, 40,
     {"3": "BUCK_IN", "2": "BUCK_IN", "4": "GND", "5": "BUCK_SW", "6": "BUCK_BST", "1": "+5V"},
     mpn="AP63205WU-7")
c("100nF", 46, 36, "BUCK_BST", "BUCK_SW")
part("L1", "Device:L", "6.8uH", FP_L_BUCK, 52, 40, {"1": "BUCK_SW", "2": "+5V"}, rot=90)
c("22uF", 62, 42, "+5V", fp=FP_C1206)
c("22uF", 66, 42, "+5V", fp=FP_C1206)
# +5VA: +5 V behind a ferrite, for the DACs and the mux enable
part("FB2", "Device:FerriteBead", "600R@100MHz", FP_FB, 12, 54, {"1": "+5V", "2": "+5VA"})
c("10uF", 18, 56, "+5VA", fp=FP_C0805)
c("100nF", 22, 56, "+5VA")
# +3V3 for the interface logic
part("U4", "Regulator_Linear:XC6206PxxxMR", "XC6206P332MR", FP_SOT23_3, 46, 54,
     {"3": "+5V", "1": "GND", "2": "+3V3"}, lcsc="C5446", mpn="XC6206P332MR")
c("1uF", 38, 56, "+5V")
c("1uF", 54, 56, "+3V3")
NOTES += [("15 VAC, not 12: L7812 needs ~14.5 V at the ripple's bottom", 6, 31),
          ("AP63205: 3.8-32 V in, 1.1 MHz; keep it in a board corner", 6, 33)]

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
group("Shape mux, size DACs (AD5415, unipolar)", 164, 6, 229, 96)
part("U9", "ScopeClock:DG409", "DG409", FP_SOIC16, 186, 26,
     {"4": "SIN_A", "5": "SIN_A", "6": "SIN_A", "7": "SIN_A", "8": "X_REF",
      "13": "COS_A", "12": "SIN_A", "11": "NSIN_A", "10": "GND", "9": "Y_REF",
      "1": "MUX_A0", "16": "MUX_A1", "2": "+5VA", "14": "+12V", "3": "-12V", "15": "GND"},
     mpn="DG409DY-E3")
c("100nF", 204, 14, "+12V")
c("100nF", 208, 14, "GND", "-12V")
NOTES += [("Y: A1 A0 = 00 cos (circle), 01 sin (/), 10 -sin (\\), 11 0 V", 168, 44),
          ("X: always sin, through section a for equal delay", 168, 46)]
part("U10", "ScopeClock:AD5415", "AD5415", FP_TSSOP24, 186, 72,
     {"14": "CS_SIZE", "11": "SCK", "12": "MOSI", "13": None, "10": "LDAC", "15": "+5VA",
      "16": "+5VA", "9": "GND",
      "8": "X_REF", "1": "X_IOUT", "2": "GND", "3": "X_SHAPE", "4": "X_SHAPE",
      "5": "GND", "6": "GND", "7": "GND",
      "17": "Y_REF", "24": "Y_IOUT", "23": "GND", "22": "Y_SHAPE", "21": "Y_SHAPE",
      "20": "GND", "19": "GND", "18": "GND"},
     mpn="AD5415YRUZ")
c("100nF", 172, 88, "+5VA")
c("10uF", 176, 88, "+5VA", fp=FP_C0805)
# U11: current-to-voltage for the AD5415 (A = X, B = Y), 2.2 pF across RFB
opamp("U11", (220, 58), (220, 76), (212, 88), ("X_SHAPE", "X_IOUT", "GND"), ("Y_SHAPE", "Y_IOUT", "GND"))
c("2.2pF C0G", 220, 52, "X_IOUT", "X_SHAPE", rot=90)
c("2.2pF C0G", 220, 70, "Y_IOUT", "Y_SHAPE", rot=90)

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
    "GND": (8 * G, 22 * G),
    "RAW_P": (30 * G, 8 * G),
    "RAW_N": (30 * G, 28 * G),
    "BUCK_IN": (16 * G, 34 * G),
    "+5V": (58 * G, 36 * G),
    "+5VA": (16 * G, 50 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# (value, footprint) -> (LCSC, MPN). From memory, NOT checked: verify before ordering.
JLC = {
    ("100nF", FP_C0603): ("C14663", "CC0603KRX7R9BB104"),
    ("10k", FP_R0603): ("C25804", "0603WAF1002T5E"),
    ("100k", FP_R0603): ("C25803", "0603WAF1003T5E"),
}
finish(jlc=JLC)
