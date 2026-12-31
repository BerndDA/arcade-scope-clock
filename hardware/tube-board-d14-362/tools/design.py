"""The arcade scope clock tube board for the Philips D14-362 (14 cm diagonal, rectangular flat face, electrostatic), as data:
every part, its pin -> net map and its place on the sheet. hardware/tools/gen_schematic.py turns this into tube-board-d14-362.kicad_sch.

The layout is in placement.py. The circuit is hardware/tube-board-d13-621gh/'s, changed only where this tube needs it (that board's
and the 7VP1 board's design.py and README explain the rest). What changed and why, with the simulations: ../README.md. Here the numbers.

THIS BOARD CARRIES UP TO ABOUT 1650 V, 1750 V AT START-UP, AT CURRENTS THAT CAN KILL.

D14-362 (Philips data sheet, October 1983, frank.pocnet.net/other/CRT_Heerlen/D14-362xx_D14362xx-93.pdf), at 2000 V from the
cathode to g2,g4: focus 220-370 V; cut-off g1 -22 to -65 V; 10 uA of screen current at about 10 V above the cut-off; X 19 V/cm (21 at
most), Y 11.5 V/cm (12 at most); useful scan 100 x 80 mm; undeflected spot within 4 mm (X), 2 mm (Y) of the centre; heater 6.3 V,
0.24 A. g2,g4 = mean Y potential, +-4 V has no visible effect, from less than 10 kohm. g5, with the screen on it, = mean X potential,
+-50 V to correct the geometry. Limits: g2,g4 and g5 2200 V, g1 -200 to 0 V, drive above the cut-off 20 V averaged over 1 ms, heater 6.0 to
6.6 V, heater to cathode 125 V, g1 circuit 1 Mohm, screen 3 mW/cm2. Cathode current up to 0.5 mA.

This board runs it at 1500 V (1585 V at most), so every voltage above times 0.75: focus 165-278 V, cut-off -16.5 to -49 V,
X 14.25 V/cm (15.75), Y 8.6 V/cm (9.0). The sheet has no data at 1500 V.

HT 252 V, the HV ladder, the grid rail, blanking and the monitor (Q28) are the D13-621GH board's.
- The ladder's foot is ACC (g2,g4). ACC: 101-151 V from RV6 through the follower Q30: some 3 kohm in place of the divider's 50k.
  RV6 is the astigmatism. R160 takes the heat of charging C12, D37 keeps C12 from breaking down Q30's base at switch-off,
  R162 takes back what the ladder brings and g2,g4 doesn't use: the screen's share of the beam, 0.1 mA at most.
- G5, the shield and the screen: 76-176 V from RV3 through the follower Q29, the D13-621GH board's astigmatism output. The follower
  supplies the screen current.
- Focus from N4 (504 V above K) and K: 820k + 1M trimmer + 2 x 330k: 133-335 V.
- Brightness: the dimmest level -61 V, past the highest cut-off. The ceiling, DAC 0 V: R79 (README, "Brightness").
- Dark: g1 -118 V.
- Heater 6.24 V / 0.24 A: R22 14.7k; with 15k the lowest output would be below the sheet's 6.0 V.
- Trace rotation: the coil on the tube (185 ohm, 5 mA per degree, up to 35 mA) between VIN15 and the current sink Q31, set by RV7. The
  plug turned round turns the trace the other way.

Deflection: gain 2 x 49.8k / (REE + ~55 ohm): X 34 (2.87k), Y 20.7 (4.75k). +-2.5 V in gives +-85 V and +-52 V between the plates,
60 mm from the centre on a typical tube, the same in X and Y. Only 50 and 40 mm are on the screen: the firmware sets the picture's size.
RV4, RV5: centring, +-0.37 V at the second base, about +-9 mm.

Tube wiring (B12-246, seen from below): 1 f, 14 f, 2 k, 3 g1, 4 g3 (focus), 5 internal connection: leave free, 6 g5, 7 y2, 9 y1, 11 x2,
12 g2,g4, 13 x1; 8 and 10 don't exist. A positive input pulls PLATE_X1, PLATE_Y1 down, so the spot goes to PLATE_X2, PLATE_Y2:
right is x2, top is y1. So PLATE_X1 to x1, PLATE_X2 to x2, but PLATE_Y1 to y2 and PLATE_Y2 to y1.
"""
from parts import *

TITLE = "Arcade scope clock tube board"
REV = "0.1"
PAPER = "A1"
COMMENTS = ["Philips D14-362: cathode -1375 V, ACC +126 V, deflection amplifiers, blanking. UP TO 1650 V",
            "Values and decisions: hardware/tube-board-d14-362/tools/design.py and README.md"]

POWER_NETS = {"GND", "+12V", "+5V"}

FP_R1206 = "Resistor_SMD:R_1206_3216Metric"
FP_R2010 = "Resistor_SMD:R_2010_5025Metric"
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
FP_VH2 = "Connector_JST:JST_VH_B2P-VH_1x02_P3.96mm_Vertical"
FP_VH4 = "Connector_JST:JST_VH_B4P-VH_1x04_P3.96mm_Vertical"
FP_VH6 = "Connector_JST:JST_VH_B6P-VH_1x06_P3.96mm_Vertical"
FP_MGJ6 = "ScopeClock:Converter_DCDC_Murata_MGJ6DxxxxxxSC_THT" 
FP_QFN20 = "Package_DFN_QFN:QFN-20-1EP_3x3mm_P0.4mm_EP1.65x1.65mm"
FP_C1812 = "Capacitor_SMD:C_1812_4532Metric"                  # 100 nF 1 kV for the ladder
FP_HDR4 = "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"
FP_SOIC16W = "ScopeClock:SOIC-16W_HV_7.5x10.3mm_P1.27mm_Clearance8.1mm"   # both isolators: TI's HV pads, 8.1 mm apart (KiCad's leave 7.3)
FP_SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"

GROUPS = [
    ("ACC (g2, g4): astigmatism", 44, 162, 76, 186),
    ("Trace rotation: 0 to ~35 mA through the tube's coil", 80, 162, 120, 186),
    ("15 V in: USB-C PD, +12 V, +5 V", 4, 6, 46, 64),
    ("From the circle generator, to the tube", 4, 66, 46, 112),
    ("Blanking input, deflection monitor", 4, 116, 46, 150),
    ("HT boost +252 V, ACC +126 V, shield g5", 48, 6, 120, 36),
    ("Cathode filter, grid rail, focus", 48, 38, 120, 58),
    ("Cathode side (isolated, at -1375 V): heater with slow start, +5 V, blanking and grid driver", 48, 60, 120, 112),
    ("Deflection amplifiers (long-tailed pairs, emitter followers on current sinks), centring", 122, 6, 186, 112),
    ("Plate loads: per plate two strings of 4 x 24.9k", 188, 6, 228, 112),
    ("Brightness over I2C: isolator, DAC and current source at the cathode (-1375 V)", 48, 116, 120, 160),
    ("HV ladder: seven stages of 252 V hung from ACC; N6 -> cathode, N7 -> grid rail", 122, 116, 228, 160),
]
NOTES = [("UP TO 1650 V: power off and discharge before touching", 50, 57),
         ("U9, U10, Q14 at the cathode (-1375 V); only J7 and U9's side 1 at ground", 50, 158),
         ("Plates: +-43 V (X), +-26 V (Y) around ACC, +126 V", 124, 110),
         ("Every ladder cap and diode sees ~252 V; the nodes sit up to 1650 V from ground", 124, 158),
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
part("F1", "Device:Polyfuse", "1.5A 24V", FP_FUSE, 24, 10, {"1": "VBUS", "2": "VPD"}, rot=90)   # the 7VP1 board's; ~0.7 A flows here; holds 1.08 A at 50 C, 0.95 A at 60 C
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
part("D2", "Device:LED", "red", FP_LED, 8, 50, {"1": "LED_K", "2": "VIN15"})
R("R4", "33k", 14, 50, "LED_K", "GND")                      # ~0.4 mA: the red KT-0603R is bright
part("U2", "Regulator_Linear:L78L12_SOT89", "L78L12", FP_SOT89, 26, 52,
     {"3": "VIN15", "2": "GND", "1": "+12V"})
C("C5", "1uF 50V", 20, 54, "VIN15")
C("C6", "1uF 50V", 32, 54, "+12V")
part("U12", "Regulator_Linear:XC6206PxxxMR", "HT7550", FP_SOT23, 26, 60,
     {"3": "+12V", "1": "GND", "2": "+5V"})                  # the isolator's side 1 and U11, ~5 mA
C("C44", "1uF 50V", 34, 61, "+5V")

# ================================================================ interface, tube connectors
part("J2", "Connector_Generic:Conn_02x05_Odd_Even", "From circle generator J6", FP_IDC10, 14, 72, {
    "1": "X_IN", "3": "Y_IN", "5": "BLANK_IN", "7": "SYNC_IN",
    "2": "GND", "4": "GND", "6": "GND", "8": "GND", "9": "GND", "10": None})
TP("TP1", "SYNC_IN", 21, 79)
# All three are JST VH (3.96 mm), for one kind of wire to the whole tube: 3 kV or more, up to 3.0 mm over the insulation (an XH
# contact takes 1.9 mm at most). 4, 2 and 6 pins tell the plugs apart.
# cathode group: ~-1375 V to ground, g1 down to -1500 V; within the plug at most ~120 V. The focus is up to 335 V above K,
# more than neighbouring VH pins may have (250 V): its own plug, J6
part("J3", "Connector_Generic:Conn_01x04", "Tube: g1, k, h, h", FP_VH4, 14, 86,
     {"1": "G1_OUT", "2": "K", "3": "HTR", "4": "K"})
# one wire, in either place: both pins carry the focus, so the header has two solder joints and no loose metal beside them
part("J6", "Connector_Generic:Conn_01x02", "Tube: focus", FP_VH2, 26, 86, {"1": "G3_OUT", "2": "G3_OUT"})
# deflection group (+15 to +240 V)
part("J4", "Connector_Generic:Conn_01x06", "Tube: y2, y1, g2+g4, g5, x1, x2", FP_VH6, 14, 98,
     {"1": "PLATE_Y1", "2": "PLATE_Y2", "3": "ACC", "4": "G5", "5": "PLATE_X1", "6": "PLATE_X2"})
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         8 + 5 * i, 106, {})
# ---------------------------------------------------------------- blanking input
# U11: ISO_IN low = beam on, only while BLANK and DEFL_OK are high
R("R23", "100k", 10, 124, "BLANK_IN", "GND")                 # no cable: dark
part("U11", "74xGxx:74AHCT1G00", "74AHCT1G00", FP_SOT23_5, 24, 128,
     {"1": "BLANK_IN", "2": "DEFL_OK", "3": "GND", "4": "ISO_IN", "5": "+5V"})
C("C45", "100nF", 36, 128, "+5V")
# the monitor (faildark_sim.py): does the deflection work? All its current, a constant 13.5 mA, comes from HT through R149,
# and flows only while +12 V holds the sinks' bias. Then Q28 conducts and hands HT on; D36 takes 120 V off it, so
# DEFL_OK is above U11's 1.5 V only from ~196 V of HT (155-228 V with tolerances). C78 against pick-up on the way to U11
R("R149", "62R", 8, 136, "HT", "HT_D", fp=FP_R1206)
R("R150", "10k", 14, 142, "HT_D", "SEN_B")
part("Q28", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 22, 137, {"1": "SEN_B", "2": "HT", "3": "MON_C"})
part("D36", "Device:D_Zener", "BZD27C120P", FP_SOD123F, 30, 137, {"1": "MON_C", "2": "MON_Z"})
R("R151", "1M", 37, 137, "MON_Z", "DEFL_OK", fp=FP_R1206)
R("R152", "20k", 37, 144, "DEFL_OK", "GND")
C("C78", "1nF C0G", 43, 144, "DEFL_OK")

# ================================================================ trace rotation
# the coil on the tube: 1000 turns, 185 ohm +-25 (+0.4 %/K), 5 mA per degree. The sheet's worst case is 5 degrees of the tube and 2 of the
# earth's field: 35 mA. A current, because the coil's resistance climbs as it warms up. From VIN15: 12.3 V are left for coil and Q31
R("R163", "4.7k", 84, 168, "+12V", "ROT_T")
part("RV7", "Device:R_Potentiometer_Trim", "2k rotation", FP_TRIM, 84, 176,
     {"1": "ROT_T", "2": "ROT_W", "3": "GND"}, mpn="Bourns 3296W-1-202LF")
part("Q31", "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 100, 176, {"1": "ROT_W", "2": "COIL", "3": "ROT_E"})
R("R164", "62R", 104, 182, "ROT_E", "GND", fp=FP_R1206)
part("J8", "Connector_Generic:Conn_01x02", "Tube: rotation coil", FP_HDR2, 112, 168, {"1": "VIN15", "2": "COIL"})
# when Q31 stops the current (RV7's wiper lifts, +12 V goes first) the coil keeps it flowing through here, not through Q31's breakdown
part("D38", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 106, 168, {"1": "VIN15", "2": "COIL"})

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
# ACC (g2,g4): the sheet wants less than 10k and the mean Y potential within 4 V. The divider (Z 62k + 10k) through Q30: ~3k.
# At start-up Q30 charges C12 with up to 22 mA: 2.3 W in R160 for some 15 ms, so a pulse-proof 1206, no plain one; Q30 up to 0.8 W. D37: C12 empties through the divider, not Q30's base
R("R99", "100k", 48, 166, "HT", "ACC_T", fp=FP_R1206)
part("RV6", "Device:R_Potentiometer_Trim", "50k astigmatism", FP_TRIM, 48, 173,
     {"1": "ACC_T", "2": "ACC_W", "3": "ACC_B"}, mpn="Bourns 3296W-1-503LF")
R("R100", "100k", 48, 180, "ACC_B", "GND", fp=FP_R1206)
R("R161", "10k", 56, 173, "ACC_W", "ACC_Q")
part("Q30", "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 64, 173, {"1": "ACC_Q", "2": "ACC_C", "3": "ACC"})
R("R160", "4.7k HP", 66, 166, "HT", "ACC_C", fp=FP_R1206)
part("D37", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 60, 180, {"1": "ACC_Q", "2": "ACC"})
R("R162", "510k", 68, 180, "ACC", "GND", fp=FP_R1206)
# g5, the shield, with the screen on it: HT / 2 +-50 V through a follower, which supplies the screen current
R("R14", "68k", 114, 8, "HT", "G5_T", fp=FP_R1206)
part("RV3", "Device:R_Potentiometer_Trim", "100k geometry", FP_TRIM, 114, 14,
     {"1": "G5_T", "2": "G5_W", "3": "G5_B"}, mpn="Bourns 3296W-1-104LF")
R("R15", "68k", 114, 20, "G5_B", "GND", fp=FP_R1206)
R("R157", "10k", 94, 27, "G5_W", "G5_Q")
part("Q29", "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 98, 26, {"1": "G5_Q", "2": "G5_E", "3": "HT"})
R("R158", "510k", 98, 33, "G5_E", "GND", fp=FP_R1206)
R("R159", "1k", 103, 27, "G5_E", "G5", fp=FP_R1206)
C("C81", "100nF 1kV", 104, 33, "G5", fp=FP_C1812)
part("C12", "Device:C_Polarized", "4.7uF 400V", FP_CP400, 108, 30, {"1": "ACC", "2": "GND"})
C("C46", "100nF 1kV", 114, 30, "ACC", fp=FP_C1812)

# ---------------------------------------------------------------- the HV ladder (Cockcroft-Walton)
# hung from ACC, not from GND: stage n ends n x 252 V below it, and the beam's current closes its
# loop in here. Pump caps in series (the first to the switch node through R98), holding caps stacked: every
# cap, diode and bleeder pair sees one HT. Da clamps Pn to the rail above, Db hands the negative peak to Nn
R("R98", "10R", 126, 122, "SW_HT", "SW_L", fp=FP_R1206)
prev, pp = "ACC", "SW_L"
for n in range(1, 8):
    x = 118 + 14 * n
    C(f"C{48 + 2 * n}", "100nF 1kV", x, 122, pp, f"P{n}", fp=FP_C1812)
    part(f"D{20 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 5, 127, {"1": prev, "2": f"P{n}"})
    part(f"D{21 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 5, 132, {"1": f"P{n}", "2": f"N{n}"})
    C(f"C{49 + 2 * n}", "100nF 1kV", x, 139, prev, f"N{n}", fp=FP_C1812)
    R(f"R{108 + 2 * n}", "1M", x + 5, 138, prev, f"BL{n}", fp=FP_R1206)       # bleeders, 126 V each
    R(f"R{109 + 2 * n}", "1M", x + 5, 144, f"BL{n}", f"N{n}", fp=FP_R1206)
    prev, pp = f"N{n}", f"P{n}"
# cathode filter: to ACC, because the ACC-cathode voltage is what sets the picture's size. Two caps in
# series (750 V each), their middle held at N3, half way down
R("R18", "4.7k", 54, 42, "N6", "K", fp=FP_R1206)
C("C19", "100nF 1kV", 60, 42, "ACC", "KF_M", fp=FP_C1812)
C("C47", "100nF 1kV", 60, 50, "KF_M", "K", fp=FP_C1812)
R("R101", "100k", 66, 46, "KF_M", "N3", fp=FP_R1206)       # 1M is too slow: up to 905 V on C19 at a hot restart
# grid rail: K - 118 V, fed from N7 through 2 x 100k (~0.65 mA)
part("D10", "Device:D_Zener", "BZD27C120P", FP_SOD123F, 76, 42, {"1": "K", "2": "G_NEG"})
C("C20", "100nF 1kV", 82, 42, "K", "G_NEG", fp=FP_C1812)
R("R19", "100k", 76, 49, "G_NEG", "GN_M", fp=FP_R1206)
R("R78", "100k", 82, 50, "GN_M", "N7", fp=FP_R1206)
# focus: between N4 (504 V above the cathode) and K, 133-335 V above K
R("R30", "820k", 92, 42, "N4", "F_TOP", fp=FP_R1206)
part("RV2", "Device:R_Potentiometer_Trim", "1M focus", FP_TRIM, 92, 49,
     {"1": "F_TOP", "2": "F_WIP", "3": "F_BOT"}, mpn="Bourns 3296W-1-105LF")
R("R31", "330k", 88, 56, "F_BOT", "F_MID", fp=FP_R1206)
R("R155", "330k", 94, 56, "F_MID", "K", fp=FP_R1206)
R("R32", "100k", 100, 46, "F_WIP", "G3_F", fp=FP_R1206)
C("C48", "100nF 1kV", 106, 48, "G3_F", "K", fp=FP_C1812)
R("R102", "10k", 110, 44, "G3_F", "G3_OUT", fp=FP_R1206)
# measuring points. High voltage: holes, for a wire end with a clip on it (flat pads let it slip). G1 with K beside it, and G5, because
# their plugs cover the pins as soon as the tube is connected: its cut-off and the screen's current are measured then
FP_TPH = "TestPoint:TestPoint_THTPad_D2.5mm_Drill1.2mm"
for i, (n, net) in enumerate(((2, "HT"), (3, "K"), (4, "G_NEG"), (6, "ACC"), (7, "G1_OUT"), (8, "G5"))):
    TP(f"TP{n}", net, 96 + 4 * i, 55, fp=FP_TPH)
# the monitor's test (../OPEN.md), 0 to 5 V
TP("TP9", "DEFL_OK", 43, 130)
TP("TP10", "ISO_IN", 43, 122)

# ================================================================ cathode side (at K)
part("PS1", "ScopeClock:ISO_DCDC_MGJ6_SIP", "MGJ6D121505SC", FP_MGJ6,
     58, 68, {"2": "VIN15", "1": "VIN15", "7": "GND", "8": "GND", "3": "V20K", "6": None, "5": "K", "4": None})   # pin 4: NC on the 1505
C("C21", "10uF 50V", 50, 74, "VIN15", fp=FP_C1206)
C("C22", "10uF 50V", 62, 76, "V20K", "K", fp=FP_C1206)
C("C79", "10uF 50V", 66, 76, "V20K", "K", fp=FP_C1206)     # two: at 20 V each has about half its value
# heater buck, 20 V -> 6.24 V / 0.24 A
part("U4", "Regulator_Switching:AP63200WU", "AP63200WU", FP_TSOT6, 80, 68,
     {"3": "V20K", "4": "K", "5": "HSW", "6": "HBST", "1": "HFB", "2": "HEN"})
R("R20", "510k", 72, 66, "V20K", "HEN")
R("R109", "47k", 72, 74, "HEN", "K")                        # on at ~13 V, off at ~10 V
C("C23", "100nF", 88, 64, "HBST", "HSW")
L("L2", "15uH", 92, 68, "HSW", "HTR", fp=FP_L15)
C("C24", "22uF 25V", 96, 72, "HTR", "K", fp=FP_C1206)
C("C82", "22uF 25V", 100, 76, "HTR", "K", fp=FP_C1206)
R("R21", "100k", 88, 74, "HTR", "HFB")
C("C83", "220pF", 92, 76, "HTR", "HFB")
R("R22", "14.7k", 88, 78, "HFB", "K")
# slow start: C49 pulls Q23's base up to V5K at power-on and lets go with R107 (10 s). Q23's current into the
# feedback pin holds the output at 0 for ~2 s, then the heater ramps up over ~11 s. D20 resets C49 at switch-off
C("C49", "10uF 50V", 58, 106, "V5K", "SS", fp=FP_C1206)
R("R107", "1M", 64, 106, "SS", "K")
part("D20", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 71, 106, {"1": "SS", "2": "K"})
part("Q23", "Transistor_BJT:MMBT3904", "MMBT3904", FP_SOT23, 79, 106, {"1": "SS", "2": "SS_E", "3": "V5K"})
R("R108", "47k", 86, 107, "SS_E", "HFB")
# +5 V at K for the isolators and the grid driver
part("U5", "Regulator_Linear:XC6206PxxxMR", "HT7550", FP_SOT23, 108, 68,
     {"3": "V5K_IN", "1": "K", "2": "V5K"})
R("R148", "510R", 117, 66, "V20K", "V5K_IN", fp=FP_R1206)       # ~12 mA: 6 V, 0.07 W here, ~0.1 W in U5
C("C25", "1uF 50V", 102, 73, "V5K_IN", "K")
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
R("R79", "100k", 102, 138, "QS_R", "QS_E")                    # the brightness ceiling: README, "Brightness"
part("Q14", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 100, 146, {"1": "BRT_B", "2": "QS_E", "3": "REF"})
# REF: the beam-on level (the clamp's base), a DC level from V5K, G_NEG and Q14's current
R("R156", "620k", 108, 118, "V5K", "REF_M")                  # two: 0603, 34 V each
R("R84", "620k", 108, 124, "REF_M", "REF")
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
            nodes = ["HT_D"] + [f"{ax}_L{side}{'AB'[k]}{i}" for i in (1, 2, 3)] + [f"{ax}_C{side}"]
            for i in range(4):
                R(nr() if i == 0 else f"R{next(_load)}", "24.9k", 194 + 9 * i, yl + 9 * k, nodes[i], nodes[i + 1], fp=FP_R1206)
        R(nr(), "1k", 160, y + 6 + 10 * (side - 1), f"{ax}_F{side}", f"PLATE_{ax}{side}", fp=FP_R1206)
    qf, qs, rf = fol
    for side in (1, 2):                                       # follower on a 0.95 mA sink
        ys = y + 2 + 10 * (side - 1)
        part(qf[side - 1], "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 166, ys,        # SOT-223 for the heat: 0.17 W
             {"1": f"{ax}_C{side}", "2": "HT_D", "3": f"{ax}_F{side}"})
        part(qs[side - 1], "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 174, ys + 3,
             {"1": "VBIAS", "2": f"{ax}_F{side}", "3": f"{ax}_FE{side}"})
        R(rf[side - 1], "2.7k", 180, ys + 5, f"{ax}_FE{side}", "GND")
    rv, r1, r2, r3, cf = cen                                  # centring: +-0.37 V at the second base
    part(rv, "Device:R_Potentiometer_Trim", f"10k {ax} centre", FP_TRIM, 164, y + 26,
         {"1": "+12V", "2": f"{ax}_CW", "3": f"{ax}_CB"}, mpn="Bourns 3296W-1-103LF")
    R(r1, "4.7k", 164, y + 33, f"{ax}_CB", "GND")
    R(r2, "47k", 170, y + 26, f"{ax}_CW", f"{ax}_VC")
    R(r3, "4.7k", 176, y + 26, "VB", f"{ax}_VC")
    C(cf, "100nF", 182, y + 26, f"{ax}_VC")


deflection("X", "U7", ("Q6", "Q7", "Q8", "Q9"), 20, "2.87k",
           (("Q19", "Q20"), ("Q24", "Q25"), ("R88", "R89")), ("RV4", "R90", "R91", "R92", "C66"))
deflection("Y", "U8", ("Q10", "Q11", "Q12", "Q13"), 64, "4.75k",
           (("Q21", "Q22"), ("Q26", "Q27"), ("R93", "R94")), ("RV5", "R95", "R105", "R106", "C67"))

PWR_FLAGS = {
    "GND": (10 * G, 58 * G),
    "V5K_IN": (100 * G, 65 * G),  # through R148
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
    ('14.7k', FP_R0603): ('C2933148', 'FRC0603F1472TS'),    # this and the next four: stock checked on 2026-12-27
    ('330k', FP_R1206): ('C2933677', 'FRC1206F3303TS'),
    ('820k', FP_R1206): ('C2960782', 'FRC1206F8203TS'),
    ('47k', FP_R0603): ('C25819', '0603WAF4702T5E'),
    ('2.2k', FP_R0603): ('C4190', '0603WAF2201T5E'),
    ('100k', FP_R0603): ('C25803', '0603WAF1003T5E'),
    ('2.7k', FP_R0603): ('C13167', '0603WAF2701T5E'),
    ('100R', FP_R0603): ('C22775', '0603WAF1000T5E'),
    ('1.8R', FP_R1206): ('C137356', 'RC1206FR-071R8L'),
    ('62R', FP_R1206): ('C17971', '1206W4F620JT5E'),      # the monitor's sense resistor
    ('10R', FP_R1206): ('C17903', '1206W4F100JT5E'),
    ('10k', FP_R1206): ('C17902', '1206W4F1002T5E'),
    ('68k', FP_R1206): ('C25834', '1206W4F6802T5E'),
    ('510k', FP_R1206): ('C17990', '1206W4F5103T5E'),
    ('620k', FP_R0603): ('C23219', '0603WAF6203T5E'),
    ('2.87k', FP_R0603): ('C2933189', 'FRC0603F2871TS'),
    ('4.75k', FP_R0603): ('C2930009', 'FRC0603F4751TS'),
    ('22k', FP_R0603): ('C31850', '0603WAF2202T5E'),
    ('100nF 1kV', FP_C1812): ('C106147', 'C1812X104K102T'),
    ('18k', FP_R0603): ('C25810', '0603WAF1802T5E'),
    ('20k', FP_R0603): ('C4184', '0603WAF2002T5E'),
    ('22R', FP_R0603): ('C23345', '0603WAF220JT5E'),
    ('1M', FP_R1206): ('C17927', '1206W4F1004T5E'),
    ('24.9k', FP_R1206): ('C18000', '1206W4F2492T5E'),
    ('100k', FP_R1206): ('C17900', '1206W4F1003T5E'),
    ('4.7k', FP_R1206): ('C17936', '1206W4F4701T5E'),
    ('4.7k HP', FP_R1206): ('C4273930', 'CRCW12064K70FKEAHP'),    # R160: pulse-proof, 0.75 W; 772 at JLCPCB on 2026-12-27
    ('510R', FP_R1206): ('C17991', '1206W4F5100T5E'),
    ('1k', FP_R1206): ('C4410', '1206W4F1001T5E'),
    ('100nF', FP_C0603): ('C14663', 'CC0603KRX7R9BB104'),
    ('1uF 50V', FP_C0603): ('C15849', 'CL10A105KB8NNNC'),
    ('220pF', FP_C0603): ('C1603', 'CL10B221KB8NNNC'),
    ('1nF C0G', FP_C0603): ('C1864316', 'C0603C102J5GAC7411'),   # the oscillator's CT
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
    'PS1': ('', 'Murata MGJ6D121505SC, 9-18 V -> 15 + 5 V 0.3 A, 3 kVDC continuous isolation'),
    'U6': ('C2859830', 'ISO7710DWR'),       # only 88 at LCSC on 2026-12-24
    'U11': ('C473380', 'SN74AHCT1G00DBVR'),
    'U12': ('C5279053', 'HT7550'),
    'D20': ('C12742', 'LBAS21HT1G'),
    'D37': ('C12742', 'LBAS21HT1G'),
    'D38': ('C12742', 'LBAS21HT1G'),
    'Q23': ('C20526', 'MMBT3904'),
    'C12': ('', 'EGS2GM4R7F12OT, 4.7 uF 400 V radial (LCSC C112470)'),
    'U4': ('C2071868', 'AP63200WU-7'),
    'L2': ('C6364795', 'ANR4020T150M'),
    'U5': ('C5279053', 'HT7550'),
    'Q3': ('C20069146', 'MMBTA92'),
    'Q28': ('C20069146', 'MMBTA92'),
    'D36': ('C362293', 'BZD27C120P'),
    'Q4': ('C20069138', 'MMBTA42'),
    'Q29': ('C20069138', 'MMBTA42'),
    'Q5': ('C20069146', 'MMBTA92'),
    'C10': ('', 'EGS2GM4R7F12OT, 4.7 uF 400 V radial (LCSC C112470)'),
    'J2': ('', '2x5 box header 2.54 (LCSC C5665)'),
    'J3': ('', 'JST B4P-VH (3.96 mm, 4-pin; LCSC C160317)'),
    'J4': ('', 'JST B6P-VH (3.96 mm, 6-pin; LCSC C160314)'),
    'J5': ('', '2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch)'),
    'J6': ('', 'JST B2P-VH (3.96 mm, 2-pin; LCSC C160315)'),
    'J8': ('', '2.54 mm pin header 1x02'),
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
for ref in ("Q6", "Q7", "Q10", "Q11", "Q19", "Q20", "Q21", "Q22", "Q24", "Q25", "Q26", "Q27", "Q30", "Q31"):   # pairs, followers, sinks, ACC, rotation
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
    (1, "CRT Philips D14-362GH (or GY; /93: with a graticule inside)", "", "The display. Its rotation coil and mu-metal shield: keep the donor's"),
    (1, "Socket for the base B12-246, Philips 55594 (solder tags)", "", "On the tube's base; or the donor's"),
    (1, "JST VH housing, 6-pin", "JST VHR-6N (LCSC C157896)", "Socket wires to J4 (deflection, g2+g4, g5)"),
    (1, "JST VH housing, 4-pin", "JST VHR-4N", "Socket wires to J3 (cathode group)"),
    (1, "JST VH housing, 2-pin", "JST VHR-2N", "The focus wire to J6, in either place; the other stays empty"),
    (11, "JST VH crimp contact, and some spare", "JST SVH-21T-P1.1 (LCSC C160349)", "Socket wires to J3, J4, J6: AWG 22-18, 1.7-3.0 mm over the insulation"),
    ("11 x ~25 cm", "HV wire, silicone, AWG 22 (0.35 mm2), rated >= 3 kV DC, 1.7-3.0 mm outside, several colours", "e.g. Letronic UL 3239, 10 kV, 2.79 mm, 778310 + colour", "Socket to J3, J4 and J6: up to 1.75 kV between the wires"),
    (1, "Insulated (ceramic or plastic) trimming tool", "", "RV1 and RV2 sit at up to -1.4 kV"),
    (1, "HV probe for a multimeter with a 10 MOhm input, 1000:1, at least 2 kV DC", "e.g. Fluke 80K-6 (6 kV)", "First tests and the tube's cut-off (README, Measuring points); a way to fix its tip to a wire end, too"),
    (1, "2.54 mm Dupont housing, 2-pin, with contacts", "", "The rotation coil's wires to J8; turned round, the trace turns the other way"),
    (1, "USB-C cable", "", "15 V in, from the charger's second port"),
    (1, "Dupont cable, 4 wires, female-female, ~30 cm", "", "I2C: controller J3 to J7 (brightness)"),
]
