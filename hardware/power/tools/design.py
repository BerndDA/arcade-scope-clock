"""The arcade scope clock power board as data: every part, its pin -> net map and its place on
the A3 sheet. hardware/tools/gen_schematic.py turns this into power.kicad_sch.

USB-C in (5 V from any charger, power bank or laptop port: no Power Delivery; 5.1k on
CC1/CC2 asks for plain 5 V) -> polyfuse -> TVS -> J3 -> +5 V, which goes on to the circle
generator (and from there to the controller) unchanged.

J3 (2-pin, 2.54 mm) is the power switch, in series with the whole board's current (up to
about 1 A): a jumper for use without the case; in the case, two wires to one pole of the
front panel's 2-pole switch (the other pole switches the tube board's J5). D4 shows +5 V,
so it is off when the switch is.

TPS65131 (TI, SLVS493E, Figure 8-1) makes +-14.5 V from that 5 V:
- boost: L1 4.7 uH, D2 Schottky, VPOS = 1.213 V x (1 + R3 / R4) = 1.213 x (1 + 330k / 30k)
  = 14.56 V; C4 = 6.8 us / R3 ~ 20 pF across R3 (feedforward).
- inverting: L2 4.7 uH, D3 Schottky, VNEG = -1.213 V x R6 / R7 = -1.213 x 470k / 39k
  = -14.62 V (R7 goes to VREF, not GND); C9 = 7.5 us / R6 ~ 15 pF across R6.
- Divider and compensation values are JLC basic parts (no extended-part fee).
  CN: X7R is fine at 1-2 V.
- PSP and PSN low: power-save mode off, so both converters switch continuously at their
  fixed ~1.25 MHz (no light-load bursts at audio / orbit frequencies).
- ENP, ENN high (from the filtered VIN), BSW unused (no output-disconnect FET).
- VIN through 100 R / 100 nF (datasheet 8.2.3.1), VREF 220 nF, CP 10 nF, CN 4.7 nF.
- Schottkys: B5819W, 40 V / 1 A. The inverting stage's diode sees VIN + |VNEG| = 19.5 V,
  too close to the 20 V MBRM120 of the datasheet example.
- Peak inductor currents at 50 mA per rail (eq. 3, 4): ~0.23 A boost, ~0.3 A inverting.
Each output then gets an LC filter (10 uH, 22 uF ceramic, 47 uF electrolytic whose ESR
damps the LC resonance at ~10 kHz): the switching ripple at 1.25 MHz drops by ~70 dB
before the cable. The circle generator regulates to +-12 V with L78L12 / L79L12.

J2 to the circle generator's J1: 1 +5V, 2 GND, 3 +15V, 4 GND, 5 -15V (JST XH 5).
"""
from parts import *

TITLE = "Arcade scope clock power board"
REV = "0.1"
PAPER = "A3"
COMMENTS = ["USB-C 5 V in, +-14.5 V out", "Values and decisions: hardware/power/tools/design.py"]

POWER_NETS = {"GND", "+5V", "+15V", "-15V"}

FP_USBC = "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12"
FP_QFN24 = "Package_DFN_QFN:VQFN-24-1EP_4x4mm_P0.5mm_EP2.45x2.45mm"   # thermal vias: placement.py
FP_SOD123 = "Diode_SMD:D_SOD-123"
FP_SOD123F = "Diode_SMD:D_SOD-123F"
FP_L_POWER = "Inductor_SMD:L_Bourns-SRN4018"
FP_L_FILTER = "Inductor_SMD:L_1210_3225Metric"
FP_CP_47 = "Capacitor_SMD:CP_Elec_6.3x5.4"
FP_FUSE = "Fuse:Fuse_1206_3216Metric"
FP_JST5 = "Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical"
FP_HDR2 = "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical"

GROUPS = [
    ("USB-C 5 V in", 4, 6, 40, 76),
    ("TPS65131: +14.5 V boost, -14.5 V inverting, power save off", 42, 6, 92, 76),
    ("LC filters, output", 94, 6, 114, 76),
]
NOTES = [("No PD: 5.1k on CC1/CC2 asks any USB-C source for 5 V", 6, 74),
         ("J3: power switch (jumper = on)", 6, 56)]

# ---------------------------------------------------------------- USB-C in
part("J1", "Connector:USB_C_Receptacle_USB2.0_16P", "USB-C", FP_USBC, 14, 30, {
    "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS",
    "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "SH": "GND",
    "A5": "CC1", "B5": "CC2",
    "A6": None, "B6": None, "A7": None, "B7": None, "A8": None, "B8": None,
}, lcsc="C165948", mpn="HRO TYPE-C-31-M-12")
R("R1", "5.1k", 30, 46, "CC1", "GND")
R("R2", "5.1k", 34, 46, "CC2", "GND")
part("F1", "Device:Polyfuse", "1.1A hold", FP_FUSE, 30, 16, {"1": "VBUS", "2": "VFUSE"}, rot=90)
part("D1", "Device:D_Zener", "SMF5.0A", FP_SOD123F, 36, 22, {"1": "VFUSE", "2": "GND"}, mpn="SMF5.0A (TVS)")
# power switch: a jumper, or two wires to one pole of the case's switch
part("J3", "Connector_Generic:Conn_01x02", "Power switch", FP_HDR2, 24, 64, {"1": "VFUSE", "2": "+5V"})
C("C1", "22uF", 30, 58, "+5V", fp=FP_C1206)
C("C2", "100nF", 34, 58, "+5V")
part("D4", "Device:LED", "green", FP_LED, 14, 62, {"1": "LED_K", "2": "+5V"})
R("R8", "2.2k", 14, 70, "LED_K", "GND")

# ---------------------------------------------------------------- TPS65131
part("U1", "Regulator_Switching:TPS65131RGE", "TPS65131", FP_QFN24, 66, 42, {
    "1": "SWP", "24": "SWP",                 # INP: boost switch node
    "2": "GND", "3": "GND", "19": "GND", "25": "GND",
    "4": "VIN_F",                            # control supply, filtered
    "5": "+5V", "6": "+5V",                  # INN: inverting converter input
    "7": None,                               # BSW: no output-disconnect FET
    "8": "VIN_F", "10": "VIN_F",             # ENP, ENN: on
    "9": "GND", "11": "GND",                 # PSP, PSN: power save off
    "12": None, "20": None,
    "13": "SWN", "14": "SWN",                # OUTN: inverting switch node
    "15": "VNEG", "16": "FBN", "17": "VREF", "18": "CN",
    "21": "CP", "22": "FBP", "23": "VPOS",
}, mpn="TPS65131RGER")
R("R5", "100R", 48, 54, "+5V", "VIN_F", rot=90)
C("C8", "100nF", 54, 58, "VIN_F")
C("C10", "220nF", 80, 60, "VREF")
C("C11", "4.7nF", 84, 60, "CN")
C("C12", "10nF", 88, 60, "CP")
# boost: +5V -> L1 -> SWP -> D2 -> VPOS
C("C3", "4.7uF 10V", 46, 16, "+5V", fp=FP_C0805)
part("L1", "Device:L", "4.7uH 1.5A", FP_L_POWER, 52, 12, {"1": "+5V", "2": "SWP"}, rot=90)
part("D2", "Device:D_Schottky", "B5819W", FP_SOD123, 62, 12, {"1": "VPOS", "2": "SWP"},
     lcsc="C8598", mpn="B5819W")
C("C5", "10uF 50V", 70, 16, "VPOS", fp=FP_C1206)
C("C6", "10uF 50V", 74, 16, "VPOS", fp=FP_C1206)
R("R3", "330k", 82, 14, "VPOS", "FBP")
R("R4", "30k", 82, 24, "FBP", "GND")
C("C4", "20pF C0G", 86, 14, "VPOS", "FBP")
# inverting: +5V (INN) -> switch -> SWN; L2 SWN -> GND; D3 from VNEG (anode) to SWN
C("C7", "4.7uF 10V", 46, 30, "+5V", fp=FP_C0805)
part("L2", "Device:L", "4.7uH 1.5A", FP_L_POWER, 52, 70, {"1": "SWN", "2": "GND"}, rot=90)
part("D3", "Device:D_Schottky", "B5819W", FP_SOD123, 62, 70, {"1": "SWN", "2": "VNEG"},
     lcsc="C8598", mpn="B5819W")
C("C13", "10uF 50V", 70, 68, "GND", "VNEG", fp=FP_C1206)
C("C14", "10uF 50V", 74, 68, "GND", "VNEG", fp=FP_C1206)
R("R6", "470k", 82, 48, "VNEG", "FBN")
R("R7", "39k", 82, 38, "FBN", "VREF")
C("C9", "15pF C0G", 86, 48, "VNEG", "FBN")

# ---------------------------------------------------------------- LC filters, output
part("L3", "Device:L", "10uH", FP_L_FILTER, 98, 12, {"1": "VPOS", "2": "+15V"}, rot=90)
C("C15", "22uF 25V", 104, 16, "+15V", fp=FP_C1206)
part("C17", "Device:C_Polarized", "47uF 25V", FP_CP_47, 108, 16, {"1": "+15V", "2": "GND"})
part("L4", "Device:L", "10uH", FP_L_FILTER, 98, 70, {"1": "VNEG", "2": "-15V"}, rot=90)
C("C16", "22uF 25V", 104, 68, "GND", "-15V", fp=FP_C1206)
part("C18", "Device:C_Polarized", "47uF 25V", FP_CP_47, 108, 68, {"1": "GND", "2": "-15V"})
part("J2", "Connector_Generic:Conn_01x05", "To circle generator", FP_JST5, 104, 42,
     {"1": "+5V", "2": "GND", "3": "+15V", "4": "GND", "5": "-15V"}, mpn="JST B5B-XH-A")

for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         6 + 4 * i, 78, {})

PWR_FLAGS = {
    "VBUS": (24 * G, 12 * G),
    "GND": (20 * G, 50 * G),
    "+5V": (40 * G, 12 * G),
    "VFUSE": (34 * G, 12 * G),     # through the polyfuse
    "VIN_F": (52 * G, 50 * G),     # through R5 (RC filter)
    "VPOS": (66 * G, 8 * G),       # diode outputs: passive pins
    "VNEG": (66 * G, 76 * G),
    "+15V": (102 * G, 8 * G),      # after the filter inductors
    "-15V": (102 * G, 76 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com and lcsc.com on 2026-12-01. JLC basic parts
# where there are any; the 0.1 % resistors and C0G caps are extended parts. THT parts
# are hand-fitted (cheaper than JLC's THT assembly): their order numbers are in the MPN.
JLC = {
    ('100R', 'Resistor_SMD:R_0603_1608Metric'): ('C22775', '0603WAF1000T5E'),
    ('100nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C14663', 'CC0603KRX7R9BB104'),
    ('10nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C57112', '0603B103K500NT'),
    ('10uF 50V', 'Capacitor_SMD:C_1206_3216Metric'): ('C13585', 'CL31A106KBHNNNE'),
    ('2.2k', 'Resistor_SMD:R_0603_1608Metric'): ('C4190', '0603WAF2201T5E'),
    ('220nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C21120', 'CL10B224KA8NNNC'),
    ('22uF 25V', 'Capacitor_SMD:C_1206_3216Metric'): ('C12891', 'CL31A226KAHNNNE'),
    ('22uF', 'Capacitor_SMD:C_1206_3216Metric'): ('C12891', 'CL31A226KAHNNNE'),
    ('4.7nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C53987', '0603B472K500NT'),
    ('4.7uF 10V', 'Capacitor_SMD:C_0805_2012Metric'): ('C1779', 'CL21A475KAQNNNE'),
    ('5.1k', 'Resistor_SMD:R_0603_1608Metric'): ('C23186', '0603WAF5101T5E'),
    ('15pF C0G', 'Capacitor_SMD:C_0603_1608Metric'): ('C1644', 'CL10C150JB8NNNC'),
    ('20pF C0G', 'Capacitor_SMD:C_0603_1608Metric'): ('C1648', 'CL10C200JB8NNNC'),
    ('30k', 'Resistor_SMD:R_0603_1608Metric'): ('C22984', '0603WAF3002T5E'),
    ('39k', 'Resistor_SMD:R_0603_1608Metric'): ('C23153', '0603WAF3902T5E'),
    ('330k', 'Resistor_SMD:R_0603_1608Metric'): ('C23137', '0603WAF3303T5E'),
    ('470k', 'Resistor_SMD:R_0603_1608Metric'): ('C23178', '0603WAF4703T5E'),
}
BY_REF = {
    'J1': ('C165948', 'TYPE-C-31-M-12'),
    'F1': ('C71465', 'nSMD110'),
    'D1': ('C2688145', 'SMF5.0A'),
    'D4': ('C2986011', '19-21SYGC/S530-E2/4T'),
    'U1': ('C87663', 'TPS65131RGER'),
    'L1': ('C18222028', 'MNR4030T4R7MT'),
    'L2': ('C18222028', 'MNR4030T4R7MT'),
    'D2': ('C8598', 'B5819W'),
    'D3': ('C8598', 'B5819W'),
    'L3': ('C304184', 'CMI322513X100KT'),
    'L4': ('C304184', 'CMI322513X100KT'),
    'C17': ('C7469965', 'FVH025ADA470M0654'),
    'C18': ('C7469965', 'FVH025ADA470M0654'),
    'J2': ('', 'JST B5B-XH-A (LCSC C157991)'),
    'J3': ('', '2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch)'),
}
finish(jlc=JLC, by_ref=BY_REF)

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (2, "JST XH housing, 5-pin", "JST XHP-5", "Power cable J2 to the circle generator's J1"),
    (10, "JST XH crimp contact", "JST SXH-001T-P0.6 (needs a crimp tool; or buy a ready-made 5-pin XH cable)",
     "Power cable, with 5 stranded wires, 0.2–0.3 mm²"),
    (1, "USB-C cable", "", "5 V in"),
    (1, "USB-C PD charger, 2 ports", "one port 5 V for this board, one 15 V for the tube board (≥ 30 W per port)",
     "Supply for both boards"),
]
