"""The arcade scope clock tube board for the RCA 7VP1 (7 inch, electrostatic), as data: every part, its pin -> net
map and its place on the sheet. hardware/tools/gen_schematic.py turns this into tube-board-7vp1.kicad_sch.

The circuit only: no placement, no PCB yet. It starts from hardware/tube-board-74a/ (power in, boost controller, grid
driver, brightness, deflection pairs: explained in that board's design.py and its first version's README). Why and what
changed, with the simulations: ../README.md. Here the numbers.

THIS BOARD CARRIES UP TO ABOUT 1650 V, 1750 V AT START-UP, AT CURRENTS THAT CAN KILL.

7VP1 (RCA data sheet, Nov. 1952, frank.pocnet.net/sheets/049/7/7VP1.pdf), at 1500 V from cathode to ultor (g2, g4 and
collector, one pin): focus g3 400-600 V, its current -15 to +10 uA; cut-off g1 at most -42 V; DJ1-DJ2 (nearer the screen) 47-62
V/inch, DJ3-DJ4 38-51 V/inch; useful screen 6 inch; undeflected spot within 10 mm of the centre; heater 6.3 V, 0.6 A.
Limits: ultor 4000 V, g3 2000 V, g1 -200 to 0 V (+2 V peak), ultor to any plate 750 V, heater to cathode 125 V, g1 circuit
1.5 Mohm, plate circuits 5 Mohm. This board: 1500 V (1585 V at most), 380-630 V, g1 -118 to -6 V, ~240 V, 0 V.

HT 252 V: the 74a board's boost, with R6-R8 3 x 1.8R (limit 1.7 A, 1.9 A worst case; L1 is 2.7 A at -10 %).

HV ladder. Its foot is the ULTOR node, not GND, so K = ultor - 6 x HT (less the losses): six stages land on 1500 V. The
beam goes cathode -> ultor -> foot of the ladder -> cathode, a closed loop, so the ultor needs only a divider (HT / 2 +-50 V
through RV3), moving the ultor for astigmatism doesn't change the accelerating voltage, and C12 carries the ladder's ripple.
Seven stages in series (Cockcroft-Walton): each cap, diode and pair of bleeders sees 252 V. The seventh feeds the grid rail.
- K = N6 through 4.7k, filtered against the ultor with C19 + C47 in series, their middle at N3 through 1M.
- G_NEG = K - 118 V (D10), 0.65 mA from N7 through 200k. That current circulates in stage 7 only.
- Focus from N3 and N5, 750 and 250 V above K: 510k + 1M trimmer + 510k: 380-630 V.

Cathode side at -1375 V (to -1480 V while the ultor's 4.7 uF charges, ~1 s; with tolerances to ~-1560 V). What crosses to it:
PS1 Murata MGJ6 (3000 V DC continuous, as functional isolation), U6 ISO7710DW and U9 ISO1640DW (2121 V DC
continuous). The 74a board's 6N137 and 3 W module aren't rated for this voltage.
- PS1's three outputs in series, 15 + 5 + 5 V, give V25K, 25 V 0.24 A. Below 10 % load they rise to 17 + 6 + 6 = 29 V: U4
  is an AP63200 (32 V). V5K comes from the 10 V tap (12 V at most). R20 / R109 start U4 at ~16 V and stop it at ~13 V.
- Heater 6.1 V / 0.6 A = 3.7 W, ~4.5 W from PS1's 6 W. Cold it would pull ~27 W: Q23 starts the buck slowly.

Fail-dark: the beam is on only while U11 holds ISO_IN low: BLANK high and DEFL_OK, which U13 pulls down when +12 V is below ~9.8 V or HT
below ~205 V, so while the deflection still works. With tolerances: 9.3-10.8 V (the L78L12 gives 11.5 V at least) and 195-227 V (HT is
247 V at least). HT matters because the ladder keeps more than 1 kV on the tube for ~0.3 s after it. No cable: R23. No +5 V, no side 1: U6's output goes high, beam off. V5K gone: Q17 has no current, DRV falls to G_NEG.

Brightness: as on the 74a board; R84 620k takes the dimmest level to -42 V, the tube's highest cut-off. DAC 0 V: g1 -6 V, 4.5 V: -41 V.

Deflection: gain 2 x 49.8k / (REE + ~55 ohm): X 80 (1.2k), Y 64 (1.5k). +-2.5 V in gives +-200 V and +-161 V between the plates: 80 mm from
the centre on the least sensitive tube, ~92 mm on a middling one. The firmware shrinks the picture. The followers sit on 0.95 mA
current sinks (Q24-Q27) in place of 480k: these plates swing 3 x as far. Each load is two strings of 4 x
24.9k, 1206: a plate held low puts up to ~230 V and 1.1 W on it (254 V, 1.3 W with the pair overdriven and HT at 264 V), 64 V and
0.16 W per resistor at most, of 200 V and 0.25 W. The 74a board's 2 x 100k would see the whole voltage and ~0.5 W each. RV4, RV5: centring, +-0.37 V at the second base, +-11 mm.

Tube wiring (B12-37 base): 1 h, 2 k, 3 g1, 5 g3, 7 DJ3, 8 DJ4, 9 ultor, 10 DJ2, 11 DJ1, 14 h; 4 and 12 stay free. DJ1 positive moves
the spot toward pin 5, DJ3 toward pin 2. X = DJ1/DJ2, Y = DJ3/DJ4; swap a pair's wires to mirror that axis.
"""
from parts import *

TITLE = "Arcade scope clock tube board"
REV = "0.1"
PAPER = "A2"
COMMENTS = ["RCA 7VP1: cathode -1375 V, ultor +126 V, deflection amplifiers, blanking. UP TO 1650 V",
            "Values and decisions: hardware/tube-board-7vp1/tools/design.py and README.md"]

POWER_NETS = {"GND", "+12V", "+5V"}

FP_R1206 = "Resistor_SMD:R_1206_3216Metric"
FP_USBC = "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12"
FP_FUSE = "Fuse:Fuse_1812_4532Metric"
FP_SOD123F = "Diode_SMD:D_SOD-123F"
FP_SOD123 = "Diode_SMD:D_SOD-123"
FP_SMA = "Diode_SMD:D_SMA"
FP_SOD523 = "Diode_SMD:D_SOD-523"
FP_SOT23 = "Package_TO_SOT_SMD:SOT-23"
FP_SOT89 = "Package_TO_SOT_SMD:SOT-89-3"
FP_SOT223 = "Package_TO_SOT_SMD:SOT-223-3_TabPin2"
FP_DPAK = "Package_TO_SOT_SMD:TO-252-2"
FP_TSOT6 = "Package_TO_SOT_SMD:TSOT-23-6"
FP_L1 = "ScopeClock:L_Radial_D10.5mm_P5.00mm_Wuerth_WE-TI-HV_1014"
FP_L15 = "Inductor_SMD:L_APV_ANR4020"
FP_C1KV = "Capacitor_THT:C_Disc_D7.5mm_W5.0mm_P5.00mm"
FP_CP400 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
FP_SOT23_5 = "Package_TO_SOT_SMD:SOT-23-5"
FP_IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
FP_HDR2 = "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical"
FP_JST5 = "Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical"
FP_VH4 = "Connector_JST:JST_VH_B4P-VH_1x04_P3.96mm_Vertical"     # J3 only: keyed apart from J4
FP_MGJ6 = "ScopeClock:Converter_DCDC_Murata_MGJ6DxxxxxxSC_THT"         # to be drawn with the PCB
FP_QFN20 = "Package_DFN_QFN:QFN-20-1EP_3x3mm_P0.4mm_EP1.65x1.65mm"
FP_C1812 = "Capacitor_SMD:C_1812_4532Metric"                  # 100 nF 1 kV for the ladder
FP_HDR4 = "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"
FP_SOIC16W = "Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm"         # the I2C isolator, across the slot
FP_SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"
FP_HVWIRE = "Connector_Wire:SolderWire-1sqmm_1x01_D1.4mm_OD3.9mm"   # 3 mm HV wire, soldered in (held at the case grommet)

GROUPS = [
    ("15 V in: USB-C PD, +12 V, +5 V", 4, 6, 46, 64),
    ("From the circle generator, to the tube", 4, 66, 46, 112),
    ("Fail-dark gate: BLANK, +12 V, HT", 4, 116, 46, 160),
    ("HT boost +252 V, ultor +126 V (astigmatism)", 48, 6, 120, 36),
    ("Cathode filter, grid rail, focus", 48, 38, 120, 58),
    ("Cathode side (isolated, at -1375 V): heater with slow start, +5 V, blanking and grid driver", 48, 60, 120, 112),
    ("Deflection amplifiers (long-tailed pairs, emitter followers on current sinks), centring", 122, 6, 186, 112),
    ("Plate loads: per plate two strings of 4 x 24.9k", 188, 6, 228, 112),
    ("Brightness over I2C: isolator, DAC and current source at the cathode (-1375 V)", 48, 116, 120, 160),
    ("HV ladder: seven stages of 252 V hung from the ultor; N6 -> cathode, N7 -> grid rail", 122, 116, 228, 160),
]
NOTES = [("UP TO 1650 V: power off and discharge before touching", 50, 57),
         ("U9, U10, Q14 at the cathode (-1375 V); only J7 and U9's side 1 at ground", 50, 158),
         ("Plates: +-100 V (X), +-80 V (Y) around the +126 V ultor", 124, 110),
         ("Every ladder cap and diode sees ~252 V; the nodes sit up to 1650 V from ground", 124, 158),
         ("Beam on = BLANK high AND +12 V AND HT good; no signal = dark", 50, 110)]

# ================================================================ 15 V in
part("J1", "Connector:USB_C_Receptacle_USB2.0_16P", "USB-C (15 V PD)", FP_USBC, 12, 26, {
    "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS",
    "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "SH": "GND",
    "A5": "CC1", "B5": "CC2", "A6": None, "B6": None, "A7": None, "B7": None,   # no data: power only
    "A8": None, "B8": None,
})
R("R1", "5.1k", 22, 44, "CC1", "GND")
R("R2", "5.1k", 26, 44, "CC2", "GND")
part("F1", "Device:Polyfuse", "1.5A 24V", FP_FUSE, 24, 10, {"1": "VBUS", "2": "VPD"}, rot=90)   # ~0.85 A flows; holds 1.08 A at 50 C, 0.95 A at 60 C
part("D1", "Device:D_Zener", "SMF15A", FP_SOD123F, 30, 16, {"1": "VPD", "2": "GND"})
# power switch: a jumper, or two wires to one pole of the case's switch
part("J5", "Connector_Generic:Conn_01x02", "Power switch", FP_HDR2, 42, 10, {"1": "VPD", "2": "VIN15"})
C("C1", "22uF 25V", 34, 16, "VIN15", fp=FP_C1206)
C("C2", "100nF", 38, 16, "VIN15")
part("U1", "ScopeClock:CH224D", "CH224D", FP_QFN20, 34, 34, {
    "2": "VPD", "11": "CC1", "10": "CC2", "8": None, "9": None,
    "1": "PD_CFG", "19": "PD_CFG", "13": "PD_CFG", "12": "PD_CFG",
    "7": "PD_VDD", "5": None, "6": "GND", "14": "GND", "15": "GND", "21": "GND",
    "3": None, "4": None, "16": None, "17": None, "18": None, "20": None,
})
C("C3", "1uF 50V", 20, 32, "VPD")
C("C4", "1uF 50V", 44, 26, "PD_VDD")
R("R3", "56k", 44, 40, "PD_CFG", "GND")                     # 15 V
part("D2", "Device:LED", "red", FP_LED, 8, 50, {"1": "LED_K", "2": "VIN15"})
R("R4", "33k", 14, 50, "LED_K", "GND")                      # ~0.4 mA: the red KT-0603R is bright
part("U2", "Regulator_Linear:L78L12_SOT89", "L78L12", FP_SOT89, 26, 52,
     {"3": "VIN15", "2": "GND", "1": "+12V"})
C("C5", "1uF 50V", 20, 54, "VIN15")
C("C6", "1uF 50V", 32, 54, "+12V")
part("U12", "Regulator_Linear:XC6206PxxxMR", "HT7550", FP_SOT23, 26, 60,
     {"3": "+12V", "1": "GND", "2": "+5V"})                  # the isolator's side 1 and the gate, ~5 mA
C("C44", "1uF 50V", 34, 61, "+5V")

# ================================================================ interface, tube connectors
part("J2", "Connector_Generic:Conn_02x05_Odd_Even", "From circle generator J6", FP_IDC10, 14, 72, {
    "1": "X_IN", "3": "Y_IN", "5": "BLANK_IN", "7": "SYNC_IN",
    "2": "GND", "4": "GND", "6": "GND", "8": "GND", "9": "GND", "10": None})
TP("TP1", "SYNC_IN", 21, 79)
# cathode group: ~-1375 V to ground, g1 down to -1500 V; within the plug at most ~120 V. JST VH
# (3.96 mm), not XH like J4: the two plugs can't be swapped. g3 is up to 630 V above K: its own wire (J6)
part("J3", "Connector_Generic:Conn_01x04", "Tube: g1, k, h, h", FP_VH4, 14, 86,
     {"1": "G1_OUT", "2": "K", "3": "HTR", "4": "K"})
part("J6", "Connector_Generic:Conn_01x01", "Tube: g3 (HV wire)", FP_HVWIRE, 26, 86, {"1": "G3_OUT"})
# deflection group (+15 to +240 V)
part("J4", "Connector_Generic:Conn_01x05", "Tube: DJ3, DJ4, ultor, DJ1, DJ2", FP_JST5, 14, 98,
     {"1": "PLATE_Y1", "2": "PLATE_Y2", "3": "ULTOR", "4": "PLATE_X1", "5": "PLATE_X2"})
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         8 + 5 * i, 106, {})
# ---------------------------------------------------------------- fail-dark gate
# ISO_IN low = beam on, only with BLANK high AND +12 V (the sinks and op-amps) AND HT (the plates) good. The ladder
# holds the tube's voltage ~0.3 s longer than HT: without this a dead boost leaves a still spot (tools/faildark_sim.py)
R("R23", "100k", 10, 124, "BLANK_IN", "GND")
R("R153", "10k", 16, 122, "+5V", "REF_G")                    # 2.5 V
R("R154", "10k", 16, 129, "REF_G", "GND")
C("C75", "1nF C0G", 21, 129, "REF_G")
R("R103", "30k", 27, 122, "+12V", "P12_S")                   # trips at ~9.8 V, back at ~10.3 V
R("R104", "10k", 27, 129, "P12_S", "GND")
C("C76", "1nF C0G", 32, 129, "P12_S")
R("R151", "330k", 38, 122, "DEFL_OK", "P12_S")
R("R148", "1M", 10, 137, "HT", "HT_SM", fp=FP_R1206)          # trips at ~205 V, back at ~216 V
R("R149", "1M", 10, 144, "HT_SM", "HT_S", fp=FP_R1206)
R("R150", "24k", 10, 151, "HT_S", "GND")
C("C77", "1nF C0G", 15, 151, "HT_S")
R("R152", "1M", 16, 144, "DEFL_OK", "HT_S", fp=FP_R1206)
part("U13", "Comparator:LM393", "LM393", FP_SOIC8, 24, 138, {
    "3": "P12_S", "2": "REF_G", "1": "DEFL_OK", "5": "HT_S", "6": "REF_G", "7": "DEFL_OK", "8": "+5V", "4": "GND"},
     units={2: (24, 147, 0), 3: (22, 155, 0)})               # open collectors, tied together
C("C78", "100nF", 28, 155, "+5V")
R("R155", "10k", 34, 138, "+5V", "DEFL_OK")
part("U11", "74xGxx:74AHCT1G00", "74AHCT1G00", FP_SOT23_5, 40, 146,
     {"1": "BLANK_IN", "2": "DEFL_OK", "3": "GND", "4": "ISO_IN", "5": "+5V"})
C("C45", "100nF", 42, 156, "+5V")

# ================================================================ HT boost
part("U3", "Regulator_Controller:UC3843_SOIC8", "UCC28C53", FP_SOIC8, 62, 20, {
    "1": "COMP", "2": "FB_HT", "3": "CS", "4": "RTCT", "5": "GND", "6": "OUT", "7": "VIN15", "8": "VREF"})
R("R10", "18k", 52, 30, "VREF", "RTCT")                    # ~96 kHz with C7
C("C7", "1nF C0G", 58, 34, "RTCT")
C("C72", "100nF", 62, 34, "VREF")
C("C8", "100nF", 66, 34, "VIN15")
C("C9", "10uF 50V", 70, 34, "VIN15", fp=FP_C1206)
R("R97", "510k", 48, 12, "COMP", "COMP_Z")                 # loop: type 2
C("C73", "10nF", 52, 12, "COMP_Z", "FB_HT")
C("C74", "220pF", 56, 12, "COMP", "FB_HT")
L("L1", "120uH 400V", 76, 12, "VIN15", "SW_HT", fp=FP_L1)
# a hole for the wire of a shield over L1, if it needs one (and a scope's ground clip)
TP("TP5", "GND", 86, 12, fp="TestPoint:TestPoint_THTPad_D2.5mm_Drill1.2mm", value="GND / shield")
R("R5", "22R", 70, 20, "OUT", "GATE")
R("R9", "10k", 74, 24, "GATE", "GND")
for i in range(3):                                          # 0.6 R: Ipk limit 1.7 A +-10 %
    R(f"R{6 + i}", "1.8R", 78 + 4 * i, 32, "SRC", "GND", fp=FP_R1206)
R("R96", "1k", 74, 30, "SRC", "CS")                        # 220 ns: hides the pumps' charging pulse at turn-on
C("C71", "220pF", 70, 28, "CS")
part("Q2", "Transistor_FET:Q_NMOS_GDS", "STD7N60M2", FP_DPAK, 84, 22, {"1": "GATE", "2": "SW_HT", "3": "SRC"})
part("D3", "Device:D", "US1M", FP_SMA, 90, 12, {"1": "HT", "2": "SW_HT"})
part("C10", "Device:C_Polarized", "4.7uF 400V", FP_CP400, 98, 16, {"1": "HT", "2": "GND"})
C("C11", "100nF 1kV", 102, 16, "HT", fp=FP_C1KV)
R("R11", "1M", 108, 10, "HT", "FB_M", fp=FP_R1206)
R("R12", "1M", 108, 16, "FB_M", "FB_HT", fp=FP_R1206)
R("R13", "20k", 108, 22, "FB_HT", "GND")
# the ultor: HT / 2 +-50 V (astigmatism). Almost no DC flows in it: the beam's current returns through the ladder
R("R14", "68k", 114, 8, "HT", "AST_T", fp=FP_R1206)
part("RV3", "Device:R_Potentiometer_Trim", "100k astigmatism", FP_TRIM, 114, 14,
     {"1": "AST_T", "2": "ULTOR", "3": "AST_B"}, mpn="Bourns 3296W-1-104LF")
R("R15", "68k", 114, 20, "AST_B", "GND", fp=FP_R1206)
R("R99", "1M", 119, 10, "HT", "ULTOR", fp=FP_R1206)         # hold the ultor if RV3's wiper opens
R("R100", "1M", 119, 18, "ULTOR", "GND", fp=FP_R1206)
part("C12", "Device:C_Polarized", "4.7uF 400V", FP_CP400, 108, 30, {"1": "ULTOR", "2": "GND"})
C("C46", "100nF 1kV", 114, 30, "ULTOR", fp=FP_C1812)

# ---------------------------------------------------------------- the HV ladder (Cockcroft-Walton)
# hung from the ULTOR, not from GND: stage n ends n x 252 V below the ultor, and the beam's current closes its
# loop in here. Pump caps in series (the first to the switch node through R98), holding caps stacked: every
# cap, diode and bleeder pair sees one HT. Da clamps Pn to the rail above, Db hands the negative peak to Nn
R("R98", "10R", 126, 122, "SW_HT", "SW_L", fp=FP_R1206)
prev, pp = "ULTOR", "SW_L"
for n in range(1, 8):
    x = 118 + 14 * n
    C(f"C{48 + 2 * n}", "100nF 1kV", x, 122, pp, f"P{n}", fp=FP_C1812)
    part(f"D{20 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 5, 127, {"1": prev, "2": f"P{n}"})
    part(f"D{21 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 5, 132, {"1": f"P{n}", "2": f"N{n}"})
    C(f"C{49 + 2 * n}", "100nF 1kV", x, 139, prev, f"N{n}", fp=FP_C1812)
    R(f"R{108 + 2 * n}", "1M", x + 5, 138, prev, f"BL{n}", fp=FP_R1206)       # bleeders, 126 V each
    R(f"R{109 + 2 * n}", "1M", x + 5, 144, f"BL{n}", f"N{n}", fp=FP_R1206)
    prev, pp = f"N{n}", f"P{n}"
# cathode filter: to the ultor, because the ultor-cathode voltage is what sets the picture's size. Two caps in
# series (750 V each), their middle held at N3, half way down
R("R18", "4.7k", 54, 42, "N6", "K", fp=FP_R1206)
C("C19", "100nF 1kV", 60, 42, "ULTOR", "KF_M", fp=FP_C1812)
C("C47", "100nF 1kV", 60, 50, "KF_M", "K", fp=FP_C1812)
R("R101", "1M", 66, 46, "KF_M", "N3", fp=FP_R1206)
# grid rail: K - 118 V, fed from N7 through 2 x 100k (~0.65 mA)
part("D10", "Device:D_Zener", "BZD27C120P", FP_SOD123F, 76, 42, {"1": "K", "2": "G_NEG"})
C("C20", "100nF 1kV", 82, 42, "K", "G_NEG", fp=FP_C1812)
R("R19", "100k", 76, 49, "G_NEG", "GN_M", fp=FP_R1206)
R("R78", "100k", 82, 50, "GN_M", "N7", fp=FP_R1206)
# focus: between N3 and N5 (756 and 252 V above the cathode), g3 380-630 V above K. Lower impedance than a
# divider down from GND: g3's -15 .. +10 uA moves it by ~7 V at most
R("R30", "510k", 92, 42, "N3", "F_TOP", fp=FP_R1206)
part("RV2", "Device:R_Potentiometer_Trim", "1M focus", FP_TRIM, 92, 49,
     {"1": "F_TOP", "2": "F_WIP", "3": "F_BOT"}, mpn="Bourns 3296W-1-105LF")
R("R31", "510k", 92, 56, "F_BOT", "N5", fp=FP_R1206)
R("R32", "100k", 100, 46, "F_WIP", "G3_F", fp=FP_R1206)
C("C48", "100nF 1kV", 106, 48, "G3_F", "K", fp=FP_C1812)
R("R102", "10k", 110, 44, "G3_F", "G3_OUT", fp=FP_R1206)
for i, net in enumerate(("HT", "K", "G_NEG", "ULTOR")):
    TP(f"TP{(2, 3, 4, 6)[i]}", net, 104 + 4 * i, 55)

# ================================================================ cathode side (at K)
part("PS1", "ScopeClock:ISO_DCDC_MGJ6_SIP", "MGJ6D121510SC", FP_MGJ6,
     58, 68, {"2": "VIN15", "1": "VIN15", "7": "GND", "8": "GND", "3": "V25K", "6": "V10K", "5": None, "4": "K"})
C("C21", "10uF 50V", 50, 74, "VIN15", fp=FP_C1206)
C("C22", "10uF 50V", 62, 76, "V25K", "K", fp=FP_C1206)
C("C79", "10uF 50V", 66, 76, "V25K", "K", fp=FP_C1206)     # two: at 25 V each has about half its value
# heater buck, 25 V -> 6.1 V / 0.6 A
part("U4", "Regulator_Switching:AP63200WU", "AP63200WU", FP_TSOT6, 80, 68,
     {"3": "V25K", "4": "K", "5": "HSW", "6": "HBST", "1": "HFB", "2": "HEN"})
R("R20", "510k", 72, 66, "V25K", "HEN")
R("R109", "39k", 72, 74, "HEN", "K")                        # on at ~16 V, off at ~13 V
C("C23", "100nF", 88, 64, "HBST", "HSW")
L("L2", "15uH", 92, 68, "HSW", "HTR", fp=FP_L15)
C("C24", "22uF 25V", 96, 72, "HTR", "K", fp=FP_C1206)
C("C82", "22uF 25V", 100, 76, "HTR", "K", fp=FP_C1206)
R("R21", "100k", 88, 74, "HTR", "HFB")
C("C83", "220pF", 92, 76, "HTR", "HFB")
R("R22", "15k", 88, 78, "HFB", "K")
# slow start: C49 pulls Q23's base up to V5K at power-on and lets go with R107 (10 s). Q23's current into the
# feedback pin holds the output at 0 for ~2 s, then the heater ramps up over ~11 s. D20 resets C49 at switch-off
C("C49", "10uF 50V", 58, 106, "V5K", "SS", fp=FP_C1206)
R("R107", "1M", 64, 106, "SS", "K")
part("D20", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 71, 106, {"1": "SS", "2": "K"})
part("Q23", "Transistor_BJT:MMBT3904", "MMBT3904", FP_SOT23, 79, 106, {"1": "SS", "2": "SS_E", "3": "V5K"})
R("R108", "47k", 86, 107, "SS_E", "HFB")
# +5 V at K for the isolators and the grid driver
part("U5", "Regulator_Linear:XC6206PxxxMR", "HT7550", FP_SOT23, 108, 68,
     {"3": "V10K", "1": "K", "2": "V5K"})
C("C25", "1uF 50V", 102, 72, "V10K", "K")
C("C26", "1uF 50V", 114, 72, "V5K", "K")
# blanking: opto, PNP switch, push-pull driver for DRV (current source up, clamp, pulse down),
# emitter followers to the grid
# U6's output is high by default: side 1 without power, or no signal = beam off
part("U6", "ScopeClock:ISO7710DW", "ISO7710DWR", FP_SOIC16W, 60, 94, {
    "3": "+5V", "4": "ISO_IN", "1": "GND", "7": "GND", "14": "V5K", "13": "BLK_O", "16": "K", "9": "K",
    "2": "GND", "5": "GND", "6": "GND", "8": "GND", "10": "K", "11": "K", "12": "K", "15": "K"})   # NC: to their side's ground
C("C28", "100nF", 50, 86, "+5V", "GND")
C("C27", "100nF", 70, 100, "V5K", "K")
R("R24", "10k", 72, 86, "V5K", "BLK_O")
R("R25", "2.2k", 76, 92, "BLK_O", "Q3B")
part("Q3", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 82, 92, {"1": "Q3B", "2": "V5K", "3": "Q3C"})
R("R26", "4.7k", 88, 86, "Q3C", "K")                      # Q3C to K with the beam off
# pull-up: Q17, common base, a current source from Q3C into DRV (steady through R83, the edge
# through C40 + C41); D17 recharges the caps when Q3C falls
R("R83", "33k", 92, 82, "Q3C", "PU_E")
C("C40", "220pF", 96, 82, "Q3C", "PU_E")
C("C41", "220pF", 100, 82, "Q3C", "PU_E")
part("D17", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 104, 80, {"1": "PU_E", "2": "K"})
part("Q17", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 98, 90, {"1": "K", "2": "PU_E", "3": "DRV"})
R("R27", "1M", 96, 98, "DRV", "DRV_M", fp=FP_R1206)        # 2 x 1M in series: holds DRV down
R("R28", "1M", 100, 98, "DRV_M", "G_NEG", fp=FP_R1206)
# pull-down: a pulse from BLK_O's rising edge (beam off) through C42 and Q18 (common base)
# into Q16's base; R87 keeps Q16 off while DRV rises
C("C42", "220pF", 80, 98, "BLK_O", "PD_E")
part("D19", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 84, 96, {"1": "PD_E", "2": "K"})
part("Q18", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 88, 98, {"1": "K", "2": "PD_E", "3": "PD_B"})
R("R87", "1k", 92, 102, "PD_B", "G_NEG")
part("Q16", "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 112, 104, {"1": "PD_B", "2": "G_NEG", "3": "DRV"})
part("Q4", "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 106, 88, {"1": "DRV", "2": "GRID", "3": "K"})
part("Q5", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 106, 98, {"1": "DRV", "2": "GRID", "3": "G_NEG"})
R("R29", "1k", 112, 92, "GRID", "G1_OUT")
# ---------------------------------------------------------------- brightness over I2C
# J7 (like the controller's J3) -> isolator across the slot -> DAC at K -> current source into REF
part("J7", "Connector_Generic:Conn_01x04", "I2C from controller J3", FP_HDR4, 52, 124,
     {"1": "GND", "2": "VI2C", "3": "SDA", "4": "SCL"})
C("C39", "100nF", 58, 120, "VI2C", "GND")
part("U9", "ScopeClock:ISO1640DW", "ISO1640DWR", FP_SOIC16W, 70, 128, {
    "3": "VI2C", "5": "SDA", "6": "SCL", "1": "GND", "7": "GND",
    "14": "V5K", "12": "SDA_K", "11": "SCL_K", "16": "K", "9": "K",
    "2": "GND", "4": "GND", "8": "GND", "10": "K", "13": "K", "15": "K"})   # NC pins: to their side's ground
C("C38", "100nF", 82, 120, "V5K", "K")
R("R81", "4.7k", 86, 124, "V5K", "SDA_K")
R("R82", "4.7k", 90, 124, "V5K", "SCL_K")
part("U10", "Analog_DAC:MCP4725xxx-xCH", "MCP4725A0", FP_SOT23_6, 70, 146, {
    "1": "BRT_DAC", "2": "K", "3": "V5K", "4": "SDA_K", "5": "SCL_K", "6": "K"})
C("C36", "100nF", 58, 142, "V5K", "K")
C("C37", "1uF 50V", 62, 142, "V5K", "K")
R("R80", "1k", 82, 146, "BRT_DAC", "BRT_B")
C("C35", "100nF", 86, 150, "BRT_B", "K")
part("RV1", "Device:R_Potentiometer_Trim", "50k max brightness", FP_TRIM, 102, 132,
     {"1": "V5K", "2": "QS_R", "3": "QS_R"}, mpn="Bourns 3296W-1-503LF")
R("R79", "47k", 102, 138, "QS_R", "QS_E")
part("Q14", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 100, 146, {"1": "BRT_B", "2": "QS_E", "3": "REF"})
# REF: the beam-on level (the clamp's base), a DC level from V5K, G_NEG and Q14's current
R("R84", "620k", 108, 124, "V5K", "REF")
R("R85", "1M", 108, 132, "REF", "G_NEG", fp=FP_R1206)
C("C43", "100nF", 112, 128, "REF", "K")
# the clamp: DRV stops at REF + ~1.2 V, the rest of Q17's current goes into the grid rail
part("D18", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 116, 136, {"1": "CL_E", "2": "DRV"})
part("Q15", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 112, 140, {"1": "REF", "2": "CL_E", "3": "G_NEG"})
R("R86", "1M", 116, 146, "CL_E", "REF", fp=FP_R1206)       # holds CL_E at REF while DRV is low

# ================================================================ deflection amplifiers
R("R33", "5.1k", 126, 10, "+12V", "VB")                      # VB = 7.95 V
R("R34", "10k", 126, 16, "VB", "GND")
C("C68", "1uF 50V", 130, 16, "VB")
R("R35", "2.7k", 136, 10, "+12V", "VBIAS")                   # sink base bias 3.24 V
R("R36", "1k", 136, 16, "VBIAS", "GND")
C("C29", "1uF 50V", 140, 16, "VBIAS")

_r = [37]
_load = iter(range(124, 148))         # the loads' other resistors: R124-R147


def nr():
    _r[0] += 1
    return f"R{_r[0] - 1}"


def deflection(ax, u, qa, y, ree, fol, cen):
    """One axis: summer + buffer (OPA1678), PZTA42 pair, two current sinks, REE, loads, and an
    emitter follower per collector on a constant-current sink (fol: followers, sinks, their resistors),
    and centring (cen: trimmer, its foot, the two mixing resistors, the filter)."""
    part(u, "Amplifier_Operational:OPA1678", "OPA1678", FP_SOIC8, 128, y + 6, {
        "1": f"{ax}_S", "2": f"{ax}_FB", "3": f"{ax}_SP", "7": f"{ax}_R", "6": f"{ax}_R", "5": f"{ax}_VC",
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
    for side in (1, 2):                                       # load: two strings of 4 x 24.9k = 49.8k
        yl = y - 8 + 22 * (side - 1)
        for k in range(2):
            nodes = ["HT"] + [f"{ax}_L{side}{'AB'[k]}{i}" for i in (1, 2, 3)] + [f"{ax}_C{side}"]
            for i in range(4):
                R(nr() if i == 0 else f"R{next(_load)}", "24.9k", 194 + 9 * i, yl + 9 * k, nodes[i], nodes[i + 1], fp=FP_R1206)
        R(nr(), "1k", 160, y + 6 + 10 * (side - 1), f"{ax}_F{side}", f"PLATE_{ax}{side}", fp=FP_R1206)
    qf, qs, rf = fol
    for side in (1, 2):                                       # follower on a 0.95 mA sink
        ys = y + 2 + 10 * (side - 1)
        part(qf[side - 1], "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 166, ys,
             {"1": f"{ax}_C{side}", "2": f"{ax}_F{side}", "3": "HT"})
        part(qs[side - 1], "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 174, ys + 3,
             {"1": "VBIAS", "2": f"{ax}_FE{side}", "3": f"{ax}_F{side}"})
        R(rf[side - 1], "2.7k", 180, ys + 5, f"{ax}_FE{side}", "GND")
    rv, r1, r2, r3, cf = cen                                  # centring: +-0.37 V at the second base
    part(rv, "Device:R_Potentiometer_Trim", f"10k {ax} centre", FP_TRIM, 164, y + 26,
         {"1": "+12V", "2": f"{ax}_CW", "3": f"{ax}_CB"}, mpn="Bourns 3296W-1-103LF")
    R(r1, "4.7k", 164, y + 33, f"{ax}_CB", "GND")
    R(r2, "47k", 170, y + 26, f"{ax}_CW", f"{ax}_VC")
    R(r3, "4.7k", 176, y + 26, "VB", f"{ax}_VC")
    C(cf, "100nF", 182, y + 26, f"{ax}_VC")


deflection("X", "U7", ("Q6", "Q7", "Q8", "Q9"), 20, "1.2k",
           (("Q19", "Q20"), ("Q24", "Q25"), ("R88", "R89")), ("RV4", "R90", "R91", "R92", "C66"))
deflection("Y", "U8", ("Q10", "Q11", "Q12", "Q13"), 64, "1.5k",
           (("Q21", "Q22"), ("Q26", "Q27"), ("R93", "R94")), ("RV5", "R95", "R105", "R106", "C67"))

PWR_FLAGS = {
    "GND": (10 * G, 58 * G),
    "VIN15": (40 * G, 8 * G),
    "VPD": (30 * G, 8 * G),       # through the polyfuse
    "VBUS": (18 * G, 8 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com on 2026-12-02 (stock and basic/extended change:
# check at upload). UCC28C53DR: 1,572 at LCSC on 2026-12-22. The TWGMC HT7550 (C5279053, SOT-23: 1 GND,
# 2 VOUT, 3 VIN, as the XC6206 symbol) checked on LCSC. The brightness parts (ISO1640DWR,
# MCP4725A0, BAS21, 4.7k, 8.2k, 91k) added on 2026-12-18: the ISO1640DWR had only 90 in stock.
# The push-pull grid driver's parts (220p, 33k, 47k, 510k, 1M, MMBTA42/92, BAS21) checked on
# 2026-12-21: all basic, or 178k+ in stock.
# THT parts are hand-fitted: order numbers in the MPN.
JLC = {
    ('5.1k', FP_R0603): ('C23186', '0603WAF5101T5E'),
    ('56k', FP_R0603): ('C23206', '0603WAF5602T5E'),
    ('33k', FP_R0603): ('C4216', '0603WAF3302T5E'),
    ('1k', FP_R0603): ('C21190', '0603WAF1001T5E'),
    ('10k', FP_R0603): ('C25804', '0603WAF1002T5E'),
    ('510k', FP_R0603): ('C23192', '0603WAF5103T5E'),
    ('1M', FP_R0603): ('C22935', '0603WAF1004T5E'),
    ('15k', FP_R0603): ('C22809', '0603WAF1502T5E'),
    ('39k', FP_R0603): ('C23153', '0603WAF3902T5E'),
    ('47k', FP_R0603): ('C25819', '0603WAF4702T5E'),
    ('2.2k', FP_R0603): ('C4190', '0603WAF2201T5E'),
    ('100k', FP_R0603): ('C25803', '0603WAF1003T5E'),
    ('2.7k', FP_R0603): ('C13167', '0603WAF2701T5E'),
    ('100R', FP_R0603): ('C22775', '0603WAF1000T5E'),
    ('1.8R', FP_R1206): ('C137356', 'RC1206FR-071R8L'),
    ('10R', FP_R1206): ('C17903', '1206W4F100JT5E'),
    ('10k', FP_R1206): ('C17902', '1206W4F1002T5E'),
    ('68k', FP_R1206): ('C25834', '1206W4F6802T5E'),
    ('510k', FP_R1206): ('C17990', '1206W4F5103T5E'),
    ('620k', FP_R0603): ('C23219', '0603WAF6203T5E'),
    ('1.2k', FP_R0603): ('C22765', '0603WAF1201T5E'),
    ('1.5k', FP_R0603): ('C22843', '0603WAF1501T5E'),
    ('22k', FP_R0603): ('C31850', '0603WAF2202T5E'),
    ('100nF 1kV', FP_C1812): ('C106147', 'C1812X104K102T'),
    ('18k', FP_R0603): ('C25810', '0603WAF1802T5E'),
    ('20k', FP_R0603): ('C4184', '0603WAF2002T5E'),
    ('24k', FP_R0603): ('C23352', '0603WAF2402T5E'),
    ('30k', FP_R0603): ('C22984', '0603WAF3002T5E'),
    ('330k', FP_R0603): ('C23137', '0603WAF3303T5E'),
    ('22R', FP_R0603): ('C23345', '0603WAF220JT5E'),
    ('1M', FP_R1206): ('C17927', '1206W4F1004T5E'),
    ('24.9k', FP_R1206): ('C18000', '1206W4F2492T5E'),
    ('100k', FP_R1206): ('C17900', '1206W4F1003T5E'),
    ('4.7k', FP_R1206): ('C17936', '1206W4F4701T5E'),
    ('1k', FP_R1206): ('C4410', '1206W4F1001T5E'),
    ('100nF', FP_C0603): ('C14663', 'CC0603KRX7R9BB104'),
    ('1uF 50V', FP_C0603): ('C15849', 'CL10A105KB8NNNC'),
    ('220pF', FP_C0603): ('C1603', 'CL10B221KB8NNNC'),
    ('1nF C0G', FP_C0603): ('C1864316', 'C0603C102J5GAC7411'),   # the oscillator's CT, the gate's filters
    ('10nF', FP_C0603): ('C57112', '0603B103K500NT'),
    ('22uF 25V', FP_C1206): ('C12891', 'CL31A226KAHNNNE'),
    ('10uF 50V', FP_C1206): ('C13585', 'CL31A106KBHNNNE'),
    ('4.7k', FP_R0603): ('C23162', '0603WAF4701T5E'),
}
BY_REF = {
    'J1': ('C165948', 'TYPE-C-31-M-12'),
    'F1': ('C142805', '1812L150/24MR'),
    'D1': ('C707471', 'SMF15A'),
    'U1': ('C3975094', 'CH224D'),
    'D2': ('C2286', 'KT-0603R'),     # red: JLC's basic 0603 LED (the green C2986011 is extended)
    'U2': ('C69601', 'L78L12ACUTR'),
    'U3': ('C20346032', 'UCC28C53DR'),
    'Q2': ('C222089', 'STD7N60M2'),   # 2,398 at LCSC on 2026-12-22
    'L1': ('', 'Würth 7687480121, WE-TI HV, 120 uH 2.7 A 400 V radial (DigiKey 732-7687480121-ND)'),
    'D3': ('C412437', 'US1M'),
    'D10': ('C362293', 'BZD27C120P'),
    'PS1': ('', 'Murata MGJ6D121510SC, 9-18 V -> 15 + 5 + 5 V 0.24 A, 3 kVDC continuous isolation'),
    'U6': ('C2859830', 'ISO7710DWR'),       # only 88 at LCSC on 2026-12-24
    'U11': ('C473380', 'SN74AHCT1G00DBVR'),
    'U12': ('C5279053', 'HT7550'),
    'U13': ('C7955', 'LM393DR2G'),
    'D20': ('C12742', 'LBAS21HT1G'),
    'Q23': ('C20526', 'MMBT3904'),
    'C12': ('', 'EGS2GM4R7F12OT, 4.7 uF 400 V radial (LCSC C112470)'),
    'U4': ('C2071868', 'AP63200WU-7'),
    'L2': ('C6364795', 'ANR4020T150M'),
    'U5': ('C5279053', 'HT7550'),
    'Q3': ('C20069146', 'MMBTA92'),
    'Q4': ('C20069138', 'MMBTA42'),
    **{q: ('C20069138', 'MMBTA42') for q in ('Q19', 'Q20', 'Q21', 'Q22', 'Q24', 'Q25', 'Q26', 'Q27')},   # followers and their sinks
    'Q5': ('C20069146', 'MMBTA92'),
    'C10': ('', 'EGS2GM4R7F12OT, 4.7 uF 400 V radial (LCSC C112470)'),
    'J2': ('', '2x5 box header 2.54 (LCSC C5665)'),
    'J3': ('', 'JST B4P-VH (3.96 mm, 4-pin)'),
    'J4': ('', 'JST B5B-XH-A (LCSC C157991)'),
    'J5': ('', '2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch)'),
    'J6': ('', 'Solder pad for the g3 HV wire (the wire is on the order list)'),
    'J7': ('', '2.54 mm pin header 1x04 (a 4-wire Dupont cable from the controller\'s J3)'),
    'U9': ('C5216237', 'ISO1640DWR'),
    'U10': ('C144198', 'MCP4725A0T-E/CH'),
    'D17': ('C12742', 'LBAS21HT1G'),
    'D18': ('C12742', 'LBAS21HT1G'),
    'D19': ('C12742', 'LBAS21HT1G'),
    'Q14': ('C20069146', 'MMBTA92'),
    'Q15': ('C20069146', 'MMBTA92'),
    'Q16': ('C20069138', 'MMBTA42'),
    'Q17': ('C20069146', 'MMBTA92'),
    'Q18': ('C20069146', 'MMBTA92'),
}
for n in range(22, 36):
    BY_REF[f"D{n}"] = ('C412437', 'US1M')
BY_REF["C11"] = ('', 'RDER73A104K5E1H03A, 100 nF 1 kV X7R, 5 mm (LCSC C1620052)')
for ref in ("Q6", "Q7", "Q10", "Q11"):
    BY_REF[ref] = ('C82085', 'PZTA42T1G')
for ref in ("Q8", "Q9", "Q12", "Q13"):
    BY_REF[ref] = ('C20526', 'MMBT3904')
for ref in ("U7", "U8"):
    BY_REF[ref] = ('C192421', 'OPA1678IDR')
finish(jlc=JLC, by_ref=BY_REF)

# order list only (not in the schematic). L1: the 74a board's alternative (Fastron 07HVP-121K-51, 1.45 A) saturates
# below this board's 1.9 A worst-case peak: not approved here
# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (1, "CRT RCA 7VP1 (or 7VP31)", "", "The display"),
    (1, "Diheptal (B12-37) tube socket with solder lugs", "", "On the tube's base"),
    (1, "JST XH housing, 5-pin", "JST XHP-5", "Socket wires to J4 (deflection, ultor)"),
    (5, "JST XH crimp contact", "JST SXH-001T-P0.6", "Socket wires to J4"),
    (1, "JST VH housing, 4-pin", "JST VHR-4N", "Socket wires to J3 (cathode group)"),
    (4, "JST VH crimp contact", "JST SVH-21T-P1.1", "Socket wires to J3"),
    ("5 x ~25 cm", "HV wire, silicone, rated >= 3 kV DC, heater pair >= 0.35 mm2", "", "g1, k, h, h and g3 (J3, J6): up to 1.75 kV from the deflection wires"),
    ("5 x ~25 cm", "HV wire, silicone or PTFE, rated >= 1 kV", "", "Socket to J4"),
    (1, "Insulated (ceramic or plastic) trimming tool", "", "RV1 and RV2 sit at up to -1.4 kV"),
    (1, "USB-C cable", "", "15 V in, from the charger's second port"),
    (1, "Dupont cable, 4 wires, female-female, ~30 cm", "", "I2C: controller J3 to J7 (brightness)"),
]
