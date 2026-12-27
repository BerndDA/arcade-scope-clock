"""The arcade scope clock tube board as data: every part, its pin -> net map and its place on
the A3 sheet. hardware/tools/gen_schematic.py turns this into tube-board.kicad_sch.

It drives a Philips/Valvo DG7-32 (7 cm, electrostatic, 500 V typical final anode) from the
circle generator's 2x5 display header (X, Y, BLANK, SYNC: the same signals the scope gets).
The plan is in scope-clock-design.md, "Later: the raw tube board". Values follow the tube's
datasheet and Oscilloscope Clock II's DG7-32 voltages; the circuits are worked out below.

THIS BOARD CARRIES UP TO ABOUT 750 V. Treat every net below as lethal until measured.

Power: own USB-C socket, CH224D asks a PD charger for 15 V (Rset 56k at DRV + CFG1,
datasheet 6.1; CFG2 and CFG3 stay open: tied to DRV as well, their pull-downs hold it at 0 V and
the chip asks for 9 V, measured on two tube-board-74a v0.2, 2026-12-28). 5.1k on CC1/CC2 as in WCH's reference. Polyfuse 1.1 A / 33 V, TVS SMF15A (the SMF16A had no stock at JLC, 2026-12-18; 15 V standoff, 16.7 V breakdown min, clamps at 24.4 V).
L78L12 makes +12 V for the deflection op-amps.
J5 (2-pin, 2.54 mm) is the power switch, after the fuse (VPD -> VIN15): a jumper for use
without the case; in the case, two wires to one pole of the front panel's 2-pole switch (the
other pole switches the power board's J3). The CH224D stays on VPD, so the charger keeps
its 15 V while the board is off; D2 shows VIN15.

HT, +251 V (deflection amplifiers), MC34063 boost with an external 600 V MOSFET (the Clock II
low-cost supply's approach): VSENSE = VIN15 through Rsc = 3 x 1R (Ipk limit ~1 A) feeds the
inductor and the chip's switch collector, so the current limit sees the inductor current.
SwE drives the gate through 22R, 1k pull-down, MMBT3906 for fast turn-off.
- L 220 uH, Ct 220 pF (~70 kHz). Discontinuous mode: per cycle 1/2 L Ipk^2; the on-time
  (up to 6/7 of the period, ~12 us) reaches Ipk ~0.8 A, ~5 W capacity for the ~3.4 W load.
- Vout = 1.25 V x (1 + 2M / 10k) = 251 V. 2 x 1M in 1206 (200 V each).
- Final anode (g2, g4) and the plates' centre: HT / 2 = 125.5 V (2 x 100k, also the bleeder).
Negative pumps from the MOSFET drain (a 0 -> ~255 V square wave): three stages give about
-255 (N1), -505 (N2) and -760 V (N3). 100 nF / 1 kV caps, RS1M diodes (1 kV); the holding
caps are stacked (N1-GND, N2-N1, N3-N2), so each sees ~255 V.
- Cathode K = N2 through 4.7k / 100 nF: about -490 V, so anode to cathode ~615 V (DG7-32:
  500 V typical, 800 V max; a little brighter and ~20 % less deflection than at 500 V).
- Grid rail G_NEG = K - 120 V: 120 V zener D10 from K, fed from N3 through 2 x 100k
  (R19, R67; ~75 V each): N3 - G_NEG ~150 V, so ~0.75 mA. The blanking divider draws up
  to ~0.57 mA from it while the beam is on (see Blanking), so the zener keeps ~0.2 mA and
  G_NEG stays at K - 120 V. (The first draft fed it through 1M, ~150 uA, against 2 x 100k
  in parallel to DRV, ~2.4 mA with the beam on: G_NEG sat only ~15 V below K and "beam
  off" didn't reach cut-off.) Cost: ~0.6 mA more from N3, ~0.45 W more from HT.
- Focus g3: divider GND - 2 x 1M - 1M trimmer - K: 0 to ~160 V above the cathode
  (datasheet: 0-120 V).

Cathode side (everything referenced to K, about -490 V): EVISUN B1509S-3WR2 isolated module
(LCSC C22388247: 15 V in, 9 V / 333 mA out, 3 W unregulated, 1500 V DC isolation for 1 min,
SIP pins 1 / 2 | 4 / 6, hand-fitted) makes V9K.
- Heater 6.1 V / 0.3 A: TPS54202H buck from V9K, 15 uH, FB 47k / 5.1k (0.596 V x 10.2).
  Heater at cathode potential (heater-cathode max 125 V).
- +5 V (V5K): HT7550 LDO for the opto and the grid driver.
- Blanking: BLANK (high = beam on, from the circle generator through its spot killer) lights
  the 6N137's LED; its output (at K) goes low and turns on Q (MMBTA92), which pulls the
  driver node DRV up through R26 18k + the brightness trimmer RV1 (200k) against
  R27 + R28 = 2 x 100k in series (200k, DRV - DRV_M - G_NEG, ~62 V each) to G_NEG:
  DRV = 4.9 V - 124.9 V x (R26 + RV1) / (R26 + RV1 + 200k) above K, so
  beam on = -5.4 to -60 V (brightness), beam off = -120 V (cut-off is -50 to -100 V).
  The pull-down is high (it is all the grid rail's feed can carry, see above): the
  emitter follower's base falls to cut-off in ~1.3 us (rises in well under 1 us).
  A complementary emitter follower (MMBTA42 / MMBTA92) drives the grid's capacitance, so
  only DRV's own few pF see the 200k. No BLANK signal (cable unplugged, controller off):
  LED off, beam off.

Deflection amplifiers (X and Y the same, gain set by one resistor): long-tailed pair of
300 V NPNs (PZTA42) with a current sink under each emitter (MMBT3904, 2.5 mA from a 3.24 V
base bias and 1k) and the gain resistor REE between the emitters. Loads 2 x 100k in
parallel (50k) from HT, so the collectors sit at 251 - 2.54 mA x 50k = 124 V, right at the
final anode: no astigmatism from a plate offset.
- Differential gain 2 x 50k / REE: X 50 (REE 2k), Y 33 (REE 3k). +-2.5 V in gives
  +-125 V on the X plates, +-83 V on the Y plates, about 60 x 55 mm at 615 V. Size and
  centre are calibrated in the firmware, so there are no trimmers.
- One OPA1678 per axis: unit A makes VB + X (sum, gain 2) for one base, unit B buffers VB
  (8 V) for the other. Collectors -> 1k -> plates (limits an arc).
- Bandwidth: 50k with ~15 pF of plates and wiring is a ~200 kHz pole, the same on both
  axes; the remaining phase difference is trimmed with the filters on the circle generator.
- PZTA42 at ~120 V x 2.5-3.8 mA = 0.3-0.45 W (SOT-223, 1.5 W). HT total ~12 mA, ~3 W.

Tube connections (the socket sits on the tube, its wires come down through the case's
grommet): J3 cathode group, J4 deflection group, kept apart (their potentials differ by
~600 V). DG7-32 Duodecal pins (verify on the socket): 1 h, 2 g1, 3 k, 4 g3, 6 D1, 7 D1',
8 a/g2/g4, 9 D2, 10 D2', 12 h. D1 (pins 6/7) is the Y pair, D2 (9/10) the X pair;
swap a pair's wires to mirror that axis.
"""
from parts import *

TITLE = "Arcade scope clock tube board"
REV = "0.2"
PAPER = "A3"
COMMENTS = ["DG7-32 CRT: HV supplies, deflection amplifiers, blanking. UP TO 750 V",
            "Values and decisions: hardware/tube-board/tools/design.py"]

POWER_NETS = {"GND", "+12V"}

FP_R1206 = "Resistor_SMD:R_1206_3216Metric"
FP_USBC = "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12"
FP_FUSE = "Fuse:Fuse_1812_4532Metric"
FP_SOD123F = "Diode_SMD:D_SOD-123F"
FP_SMA = "Diode_SMD:D_SMA"
FP_SOT23 = "Package_TO_SOT_SMD:SOT-23"
FP_SOT89 = "Package_TO_SOT_SMD:SOT-89-3"
FP_SOT223 = "Package_TO_SOT_SMD:SOT-223-3_TabPin2"
FP_DPAK = "Package_TO_SOT_SMD:TO-252-2"
FP_TSOT6 = "Package_TO_SOT_SMD:TSOT-23-6"
FP_L220 = "Inductor_SMD:L_10.4x10.4_H4.8"
FP_L15 = "Inductor_SMD:L_APV_ANR4020"
FP_C1KV = "Capacitor_THT:C_Disc_D7.5mm_W5.0mm_P5.00mm"
FP_CP400 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
FP_OPTO = "Package_DIP:SMDIP-8_W9.53mm"
FP_IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
FP_HDR2 = "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical"
FP_JST5 = "Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical"
FP_QFN20 = "Package_DFN_QFN:QFN-20-1EP_3x3mm_P0.4mm_EP1.65x1.65mm"

GROUPS = [
    ("15 V in: USB-C PD (CH224D asks for 15 V), +12 V", 4, 6, 46, 58),
    ("From the circle generator (2x5), to the tube (socket wires)", 4, 60, 46, 112),
    ("HT boost +251 V, final anode +125 V; negative pumps: cathode -490 V, grid rail -610 V", 48, 6, 120, 58),
    ("Cathode side (isolated, at -490 V): heater, +5 V, blanking and grid driver, focus, brightness", 48, 60, 120, 112),
    ("Deflection amplifiers (long-tailed pairs)", 122, 6, 163, 112),
]
NOTES = [("UP TO 750 V: power off and discharge before touching", 50, 58),
         ("Plates: +-125 V (X), +-83 V (Y) around the +125 V anode", 124, 110),
         ("Beam on = BLANK high; no signal = dark", 50, 110)]

# ================================================================ 15 V in
part("J1", "Connector:USB_C_Receptacle_USB2.0_16P", "USB-C (15 V PD)", FP_USBC, 12, 26, {
    "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS",
    "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "SH": "GND",
    "A5": "CC1", "B5": "CC2", "A6": None, "B6": None, "A7": None, "B7": None,   # no data: power only
    "A8": None, "B8": None,
})
R("R1", "5.1k", 22, 44, "CC1", "GND")
R("R2", "5.1k", 26, 44, "CC2", "GND")
part("F1", "Device:Polyfuse", "1.1A 33V", FP_FUSE, 24, 10, {"1": "VBUS", "2": "VPD"}, rot=90)
part("D1", "Device:D_Zener", "SMF15A", FP_SOD123F, 30, 16, {"1": "VPD", "2": "GND"})
# power switch: a jumper, or two wires to one pole of the case's switch
part("J5", "Connector_Generic:Conn_01x02", "Power switch", FP_HDR2, 42, 10, {"1": "VPD", "2": "VIN15"})
C("C1", "22uF 25V", 34, 16, "VIN15", fp=FP_C1206)
C("C2", "100nF", 38, 16, "VIN15")
part("U1", "ScopeClock:CH224D", "CH224D", FP_QFN20, 34, 34, {
    "2": "VPD", "11": "CC1", "10": "CC2", "8": None, "9": None,
    "1": "PD_CFG", "19": "PD_CFG", "13": None, "12": None,      # CFG2, CFG3 stay open: tied to DRV, they pull it to 0 V = 9 V
    "7": "PD_VDD", "5": None, "6": "GND", "14": "GND", "15": "GND", "21": "GND",
    "3": None, "4": None, "16": None, "17": None, "18": None, "20": None,
})
C("C3", "1uF 50V", 20, 32, "VPD")
C("C4", "1uF 50V", 44, 26, "PD_VDD")
R("R3", "56k", 44, 40, "PD_CFG", "GND")                     # 15 V
part("D2", "Device:LED", "green", FP_LED, 8, 50, {"1": "LED_K", "2": "VIN15"})
R("R4", "6.8k", 14, 50, "LED_K", "GND")
part("U2", "Regulator_Linear:L78L12_SOT89", "L78L12", FP_SOT89, 26, 52,
     {"3": "VIN15", "2": "GND", "1": "+12V"})
C("C5", "1uF 50V", 20, 54, "VIN15")
C("C6", "1uF 50V", 32, 54, "+12V")

# ================================================================ interface, tube connectors
part("J2", "Connector_Generic:Conn_02x05_Odd_Even", "From circle generator J6", FP_IDC10, 14, 72, {
    "1": "X_IN", "3": "Y_IN", "5": "BLANK_IN", "7": "SYNC_IN",
    "2": "GND", "4": "GND", "6": "GND", "8": "GND", "9": "GND", "10": None})
TP("TP1", "SYNC_IN", 26, 76)
# cathode group (all within ~130 V of each other, ~-490 V to ground)
part("J3", "Connector_Generic:Conn_01x05", "Tube: h, h/k, k, g1, g3", FP_JST5, 14, 92,
     {"1": "HTR", "2": "K", "3": "K", "4": "G1_OUT", "5": "G3_OUT"})
# deflection group (+60 to +190 V)
part("J4", "Connector_Generic:Conn_01x05", "Tube: D1, D1', a, D2, D2'", FP_JST5, 34, 92,
     {"1": "PLATE_Y1", "2": "PLATE_Y2", "3": "ANODE", "4": "PLATE_X1", "5": "PLATE_X2"})
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         8 + 5 * i, 106, {})

# ================================================================ HT boost
part("U3", "Regulator_Switching:MC34063AD", "MC34063", FP_SOIC8, 62, 20, {
    "1": "VSENSE", "2": "SWE", "3": "TC", "4": "GND", "5": "FB_HT", "6": "VIN15", "7": "VSENSE",
    "8": "DRVC"})
R("R5", "150R", 52, 12, "DRVC", "VSENSE")
for i in range(3):                                          # Rsc = 0.33 R: Ipk limit ~1 A
    R(f"R{6 + i}", "1R", 52 + 4 * i, 30, "VIN15", "VSENSE", fp=FP_R1206)
C("C7", "220pF", 58, 34, "TC")
C("C8", "100nF", 66, 34, "VIN15")
C("C9", "10uF 50V", 70, 34, "VIN15", fp=FP_C1206)
L("L1", "220uH", 76, 12, "VSENSE", "SW_HT", fp=FP_L220)
R("R9", "1k", 70, 24, "SWE", "GND")
R("R10", "22R", 74, 24, "SWE", "GATE")
part("Q1", "Transistor_BJT:MMBT3906", "MMBT3906", FP_SOT23, 76, 30, {"1": "SWE", "2": "GATE", "3": "GND"})
part("Q2", "Transistor_FET:Q_NMOS_GDS", "FQD2N60C", FP_DPAK, 84, 22, {"1": "GATE", "2": "SW_HT", "3": "GND"})
part("D3", "Device:D", "US1M", FP_SMA, 90, 12, {"1": "HT", "2": "SW_HT"})
part("C10", "Device:C_Polarized", "4.7uF 400V", FP_CP400, 98, 16, {"1": "HT", "2": "GND"})
C("C11", "100nF 1kV", 102, 16, "HT", fp=FP_C1KV)
R("R11", "1M", 108, 10, "HT", "FB_M", fp=FP_R1206)
R("R12", "1M", 108, 16, "FB_M", "FB_HT", fp=FP_R1206)
R("R13", "10k", 108, 22, "FB_HT", "GND")
R("R14", "100k", 114, 10, "HT", "ANODE", fp=FP_R1206)
R("R15", "100k", 114, 16, "ANODE", "GND", fp=FP_R1206)
C("C12", "100nF 1kV", 116, 24, "ANODE", fp=FP_C1KV)

# ---------------------------------------------------------------- negative pumps
# stage n: Cp from the switch node to Pn; Da clamps Pn to the previous rail when the switch
# is high; Db hands the negative peak to Nn, held by Cn to ground
# The holding caps are stacked (Cockcroft-Walton): each sits between Nn and N(n-1), so it
# sees only ~255 V and only the first one touches ground.
prev = "GND"
for n in (1, 2, 3):
    x = 54 + 20 * (n - 1)
    C(f"C{12 + 2 * n - 1}", "100nF 1kV", x, 40, "SW_HT", f"P{n}", fp=FP_C1KV)
    part(f"D{3 + 2 * n - 1}", "Device:D", "RS1M", FP_SMA, x + 6, 44, {"1": prev, "2": f"P{n}"})
    part(f"D{3 + 2 * n}", "Device:D", "RS1M", FP_SMA, x + 6, 50, {"1": f"P{n}", "2": f"N{n}"})
    C(f"C{12 + 2 * n}", "100nF 1kV", x + 12, 50, prev, f"N{n}", fp=FP_C1KV)
    prev = f"N{n}"
R("R16", "1M", 112, 40, "N1", "N1_BL", fp=FP_R1206)          # bleeders for N1
R("R17", "1M", 112, 46, "N1_BL", "GND", fp=FP_R1206)
R("R18", "4.7k", 112, 52, "N2", "K", fp=FP_R1206)             # cathode filter
C("C19", "100nF 1kV", 116, 56, "K", fp=FP_C1KV)
part("D10", "Device:D_Zener", "BZD27C120P", FP_SOD123F, 104, 52, {"1": "K", "2": "G_NEG"})
R("R19", "100k", 95, 52, "G_NEG", "GN_M", fp=FP_R1206)       # grid rail feed, ~0.75 mA
R("R67", "100k", 91, 52, "GN_M", "N3", fp=FP_R1206)
C("C20", "100nF 1kV", 104, 46, "K", "G_NEG", fp=FP_C1KV)

# ================================================================ cathode side (at K)
part("PS1", "ScopeClock:ISO_DCDC_SIP6", "B1509S-3WR2", "ScopeClock:Converter_DCDC_EVISUN_B_S-3WR2_SIP",
     58, 68, {"1": "VIN15", "2": "GND", "6": "V9K", "4": "K"})
C("C21", "1uF 50V", 50, 74, "VIN15")
C("C22", "10uF 50V", 66, 74, "V9K", "K", fp=FP_C1206)
# heater buck, 9 V -> 6.1 V
part("U4", "Regulator_Switching:TPS54202DDC", "TPS54202H", FP_TSOT6, 80, 68,
     {"3": "V9K", "1": "K", "2": "HSW", "6": "HBST", "4": "HFB", "5": "HEN"})
R("R20", "510k", 72, 66, "V9K", "HEN")
C("C23", "100nF", 88, 64, "HBST", "HSW")
L("L2", "15uH", 92, 68, "HSW", "HTR", fp=FP_L15)
C("C24", "22uF 25V", 96, 72, "HTR", "K", fp=FP_C1206)
R("R21", "47k", 88, 74, "HTR", "HFB")
R("R22", "5.1k", 88, 78, "HFB", "K")
# +5 V at K for the opto and the grid driver
part("U5", "Regulator_Linear:XC6206PxxxMR", "HT7550", FP_SOT23, 108, 68,
     {"3": "V9K", "1": "K", "2": "V5K"})
C("C25", "1uF 50V", 102, 72, "V9K", "K")
C("C26", "1uF 50V", 114, 72, "V5K", "K")
# blanking: opto, PNP switch, brightness divider, push-pull to the grid
R("R23", "150R", 52, 86, "BLANK_IN", "BLK_A")
part("U6", "Isolator:6N137", "6N137", FP_OPTO, 62, 92, {
    "2": "BLK_A", "3": "GND", "5": "K", "6": "BLK_O", "7": "V5K", "8": "V5K", "1": None, "4": None})
C("C27", "100nF", 70, 100, "V5K", "K")
R("R24", "1k", 72, 86, "V5K", "BLK_O")
R("R25", "2.2k", 76, 92, "BLK_O", "Q3B")
part("Q3", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 82, 92, {"1": "Q3B", "2": "V5K", "3": "Q3C"})
R("R26", "18k", 88, 86, "Q3C", "BRT")
part("RV1", "Device:R_Potentiometer_Trim", "200k brightness", FP_TRIM, 92, 92,
     {"1": "BRT", "2": "DRV", "3": "DRV"}, mpn="Bourns 3296W-1-204LF")
R("R27", "100k", 96, 98, "DRV", "DRV_M", fp=FP_R1206)     # in series: 200k to the grid rail
R("R28", "100k", 100, 98, "DRV_M", "G_NEG", fp=FP_R1206)
part("Q4", "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 106, 88, {"1": "DRV", "2": "GRID", "3": "K"})
part("Q5", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 106, 98, {"1": "DRV", "2": "GRID", "3": "G_NEG"})
R("R29", "1k", 112, 92, "GRID", "G1_OUT")
# focus: GND - 2 x 1M - 1M trimmer - K, wiper to g3
R("R30", "1M", 52, 104, "GND", "F_M", fp=FP_R1206)
R("R31", "1M", 58, 104, "F_M", "F_TOP", fp=FP_R1206)
part("RV2", "Device:R_Potentiometer_Trim", "1M focus", FP_TRIM, 66, 106,
     {"1": "F_TOP", "2": "F_WIP", "3": "K"}, mpn="Bourns 3296W-1-105LF")
R("R32", "100k", 74, 106, "F_WIP", "G3_OUT")
for i, net in enumerate(("HT", "K", "G_NEG")):
    TP(f"TP{2 + i}", net, 84 + 5 * i, 106)

# ================================================================ deflection amplifiers
R("R33", "5.1k", 126, 10, "+12V", "VB")                      # VB = 7.95 V
R("R34", "10k", 126, 16, "VB", "GND")
C("C28", "1uF 50V", 130, 16, "VB")
R("R35", "2.7k", 136, 10, "+12V", "VBIAS")                   # sink base bias 3.24 V
R("R36", "1k", 136, 16, "VBIAS", "GND")
C("C29", "1uF 50V", 140, 16, "VBIAS")

_r = [37]


def nr():
    _r[0] += 1
    return f"R{_r[0] - 1}"


def deflection(ax, u, qa, y, ree):
    """One axis: summer + buffer (OPA1678), PZTA42 pair, two current sinks, REE, loads."""
    part(u, "Amplifier_Operational:OPA1678", "OPA1678", FP_SOIC8, 128, y + 6, {
        "1": f"{ax}_S", "2": f"{ax}_FB", "3": f"{ax}_SP", "7": f"{ax}_R", "6": f"{ax}_R", "5": "VB",
        "8": "+12V", "4": "GND"}, units={2: (128, y + 16, 0), 3: (124, y + 26, 0)}, mpn="OPA1678IDR")
    C(f"C{u[1:]}0", "100nF", 128, y + 28, "+12V")
    R(nr(), "10k", 122, y + 4, f"{ax}_IN", f"{ax}_SP")       # (IN + VB) / 2, gain 2
    R(nr(), "10k", 122, y + 8, "VB", f"{ax}_SP")
    R(nr(), "10k", 134, y + 2, f"{ax}_S", f"{ax}_FB")
    R(nr(), "10k", 134, y + 10, f"{ax}_FB", "GND")
    R(nr(), "100R", 140, y + 6, f"{ax}_S", f"{ax}_B1")
    R(nr(), "100R", 140, y + 16, f"{ax}_R", f"{ax}_B2")
    q1, q2, s1, s2 = qa
    part(q1, "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 146, y + 6, {"1": f"{ax}_B1", "2": f"{ax}_C1", "3": f"{ax}_E1"})
    part(q2, "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 146, y + 16, {"1": f"{ax}_B2", "2": f"{ax}_C2", "3": f"{ax}_E2"})
    R(nr(), ree, 150, y + 11, f"{ax}_E1", f"{ax}_E2")          # gain resistor
    part(s1, "Transistor_BJT:MMBT3904", "MMBT3904", FP_SOT23, 144, y + 26, {"1": "VBIAS", "2": f"{ax}_SE1", "3": f"{ax}_E1"})
    part(s2, "Transistor_BJT:MMBT3904", "MMBT3904", FP_SOT23, 154, y + 26, {"1": "VBIAS", "2": f"{ax}_SE2", "3": f"{ax}_E2"})
    R(nr(), "1k", 146, y + 32, f"{ax}_SE1", "GND")
    R(nr(), "1k", 156, y + 32, f"{ax}_SE2", "GND")
    for side in (1, 2):                                       # 2 x 100k in parallel = 50k
        for k in range(2):
            R(nr(), "100k", 156 + 4 * k, y + 1 + 10 * (side - 1), "HT", f"{ax}_C{side}", fp=FP_R1206)
        R(nr(), "1k", 160, y + 6 + 10 * (side - 1), f"{ax}_C{side}", f"PLATE_{ax}{side}", fp=FP_R1206)


deflection("X", "U7", ("Q6", "Q7", "Q8", "Q9"), 20, "2k")
deflection("Y", "U8", ("Q10", "Q11", "Q12", "Q13"), 64, "3k")

PWR_FLAGS = {
    "GND": (10 * G, 58 * G),
    "VIN15": (40 * G, 8 * G),
    "VPD": (30 * G, 8 * G),       # through the polyfuse
    "VBUS": (18 * G, 8 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com on 2026-12-02 (stock and basic/extended change:
# check at upload). MC34063ADR2G (C32078) and the TWGMC HT7550 (C5279053, SOT-23: 1 GND,
# 2 VOUT, 3 VIN, as the XC6206 symbol) checked on LCSC. THT parts are hand-fitted: order
# numbers in the MPN.
JLC = {
    ('5.1k', FP_R0603): ('C23186', '0603WAF5101T5E'),
    ('56k', FP_R0603): ('C23206', '0603WAF5602T5E'),
    ('6.8k', FP_R0603): ('C23212', '0603WAF6801T5E'),
    ('150R', FP_R0603): ('C22808', '0603WAF1500T5E'),
    ('1k', FP_R0603): ('C21190', '0603WAF1001T5E'),
    ('22R', FP_R0603): ('C23345', '0603WAF220JT5E'),
    ('10k', FP_R0603): ('C25804', '0603WAF1002T5E'),
    ('510k', FP_R0603): ('C23192', '0603WAF5103T5E'),
    ('47k', FP_R0603): ('C25819', '0603WAF4702T5E'),
    ('2.2k', FP_R0603): ('C4190', '0603WAF2201T5E'),
    ('18k', FP_R0603): ('C25810', '0603WAF1802T5E'),
    ('100k', FP_R0603): ('C25803', '0603WAF1003T5E'),
    ('2.7k', FP_R0603): ('C13167', '0603WAF2701T5E'),
    ('100R', FP_R0603): ('C22775', '0603WAF1000T5E'),
    ('2k', FP_R0603): ('C22975', '0603WAF2001T5E'),
    ('3k', FP_R0603): ('C4211', '0603WAF3001T5E'),
    ('1R', FP_R1206): ('C17928', '1206W4F100KT5E'),
    ('1M', FP_R1206): ('C17927', '1206W4F1004T5E'),
    ('100k', FP_R1206): ('C17900', '1206W4F1003T5E'),
    ('4.7k', FP_R1206): ('C17936', '1206W4F4701T5E'),
    ('1k', FP_R1206): ('C4410', '1206W4F1001T5E'),
    ('100nF', FP_C0603): ('C14663', 'CC0603KRX7R9BB104'),
    ('1uF 50V', FP_C0603): ('C15849', 'CL10A105KB8NNNC'),
    ('220pF', FP_C0603): ('C1603', '0603B221K500NT'),
    ('22uF 25V', FP_C1206): ('C12891', 'CL31A226KAHNNNE'),
    ('10uF 50V', FP_C1206): ('C13585', 'CL31A106KBHNNNE'),
}
BY_REF = {
    'J1': ('C165948', 'TYPE-C-31-M-12'),
    'F1': ('C21000', 'SMD1812P110TF/33'),
    'D1': ('C707471', 'SMF15A'),
    'U1': ('C3975094', 'CH224D'),
    'D2': ('C2986011', '19-21SYGC/S530-E2/4T'),
    'U2': ('C69601', 'L78L12ACUTR'),
    'U3': ('C32078', 'MC34063ADR2G'),
    'Q1': ('C7420354', 'MMBT3906'),
    'Q2': ('C5386', 'FQD2N60CTM'),
    'L1': ('C10145', 'SMDRH104R-221MT'),
    'D3': ('C412437', 'US1M'),
    'D10': ('C362293', 'BZD27C120P'),
    'PS1': ('', 'EVISUN B1509S-3WR2, 15 V -> 9 V 3 W isolated, SIP (LCSC C22388247)'),
    'U4': ('C527684', 'TPS54202HDDCR'),
    'L2': ('C6364795', 'ANR4020T150M'),
    'U5': ('C5279053', 'HT7550'),
    'U6': ('C92651', '6N137S-TA1-L'),
    'Q3': ('C20069146', 'MMBTA92'),
    'Q4': ('C20069138', 'MMBTA42'),
    'Q5': ('C20069146', 'MMBTA92'),
    'C10': ('', 'EGS2GM4R7F12OT, 4.7 uF 400 V radial (LCSC C112470)'),
    'J2': ('', '2x5 box header 2.54 (LCSC C5665)'),
    'J3': ('', 'JST B5B-XH-A (LCSC C157991)'),
    'J4': ('', 'JST B5B-XH-A (LCSC C157991)'),
    'J5': ('', '2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch)'),
}
for n in range(3, 10):
    BY_REF[f"D{n}"] = BY_REF.get(f"D{n}") or ('C7420358', 'RS1M')
BY_REF["D3"] = ('C412437', 'US1M')
for ref in ("C11", "C12", "C13", "C14", "C15", "C16", "C17", "C18", "C19", "C20"):
    BY_REF[ref] = ('', 'RDER73A104K5E1H03A, 100 nF 1 kV X7R, 5 mm (LCSC C1620052)')
for ref in ("Q6", "Q7", "Q10", "Q11"):
    BY_REF[ref] = ('C82085', 'PZTA42T1G')
for ref in ("Q8", "Q9", "Q12", "Q13"):
    BY_REF[ref] = ('C20526', 'MMBT3904')
for ref in ("U7", "U8"):
    BY_REF[ref] = ('C192421', 'OPA1678IDR')
finish(jlc=JLC, by_ref=BY_REF)

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (1, "CRT Philips/Valvo DG7-32", "new old stock", "The display"),
    (1, "Duodecal (B12A) 12-pin tube socket with solder lugs", "", "On the tube's base"),
    (2, "JST XH housing, 5-pin", "JST XHP-5", "Socket wires to J3 and J4"),
    (10, "JST XH crimp contact", "JST SXH-001T-P0.6", "Socket wires to J3 and J4"),
    ("10 × ~25 cm", "HV wire, stranded, silicone or PTFE, rated ≥ 1 kV, several colours", "",
     "Socket to J3/J4: up to ~600 V between the groups"),
    (1, "USB-C cable", "", "15 V in, from the charger's second port"),
]
