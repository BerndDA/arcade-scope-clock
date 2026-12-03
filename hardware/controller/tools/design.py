"""The arcade scope clock controller as data: every part, its pin -> net map and its place on
the A3 sheet. hardware/tools/gen_schematic.py turns this into controller.kicad_sch,
check_netlist.py compares KiCad's netlist against it.

What's on the board (see scope-clock-design.md, "Controller board"):
- Raspberry Pi Pico 2 W on its pin headers, soldered flat to the board (no sockets: the
  case's USB hole is at that height). Flashing goes through its own micro-USB.
- Two 74HCT541 buffers: 3.3 V GPIO in, 5 V logic out to the circle generator. The
  generator's DACs run from 5 V (MCP4922: V_IH = 0.7 VDD = 3.5 V), so 3.3 V logic isn't
  enough. Timing-critical signals (square waves, SYNC, BLANK, LDAC) share one package so
  their delays match; 33 ohm series resistors damp ringing on the ribbon.
- J1, 2x10 IDC to the circle generator: 11 signals, a GND wire between the fast ones,
  and +5 V from the generator's supply, which also powers the Pico (via D1 into VSYS).
- J2: rotary encoder with push switch on a cable (it sits in the case's front panel),
  with RC debouncing.
- J3: I2C header for an optional DS3231 RTC module or a light sensor. No RTC on the
  board: NTP over Wi-Fi sets the time.
- J4: 2x8 expansion header with every free GPIO, for controls not decided yet (more
  encoders, buttons; GP26-28 also take analog inputs such as a pot or an LDR). No pull-ups
  or debouncing on the board: use the Pico's internal pull-ups and debounce in firmware.

Pin assignment (firmware/controller must match):
  GP2 SIN_SQ, GP3 COS_SQ, GP4 SYNC, GP5 LDAC   PIO orbit program, consecutive pins
  GP6 BLANK                                    PIO blanking program
  GP7 MUX_A0, GP8 MUX_A1                       shape mux select, consecutive
  GP16 CS_POS, GP17 CS_SIZE, GP18 SCK, GP19 MOSI   SPI0 to the DACs (CS by software/PIO)
  GP10 ENC_A, GP11 ENC_B, GP12 ENC_SW          encoder, active low
  GP14 SDA, GP15 SCL                           I2C1
  GP0, GP1, GP9, GP13, GP20-22, GP26-28    J4 expansion (GP0/GP1 also a debug UART)
  GP23-25, GP29 are used inside the Pico W module.

J4 (2x8, 2.54 mm): 1 +3V3, 2 GND, 3 GP0, 4 GP1, 5 GP9, 6 GP13, 7 GP20, 8 GP21,
  9 GP22, 10 GND, 11 GP26, 12 GP27, 13 GP28, 14 GND, 15 +3V3, 16 GND.

BLANK has a pull-down before the buffer, so the beam stays dark while the Pico boots or
is held in reset. The circle generator's spot killer is the real protection.
"""
from parts import *

TITLE = "Arcade scope clock controller"
REV = "0.1"
COMMENTS = ["Pin assignment and decisions: hardware/controller/tools/design.py"]

# Nets drawn with KiCad power symbols (power:<name>); all others get net labels.
POWER_NETS = {"GND", "+5V", "+3V3"}

FP_BUF = "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm"   # SN74HCT541PWR: the SOIC-20 74HCT541D is out of stock at LCSC
FP_SOD123 = "Diode_SMD:D_SOD-123"
FP_IDC20 = "Connector_IDC:IDC-Header_2x10_P2.54mm_Vertical"
FP_HDR4 = "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"
FP_HDR2x8 = "Connector_PinHeader_2.54mm:PinHeader_2x08_P2.54mm_Vertical"

# ---------------------------------------------------------------- Pico 2 W
PICO = {
    "3": "GND", "8": "GND", "13": "GND", "18": "GND", "23": "GND", "28": "GND", "38": "GND",
    "33": "GND",                   # AGND: no analog inputs used
    "39": "VSYS", "36": "+3V3",
    "4": "SIN_SQ_3V3", "5": "COS_SQ_3V3", "6": "SYNC_3V3", "7": "LDAC_3V3",   # GP2..GP5
    "9": "BLANK_3V3",                                                       # GP6
    "10": "MUX_A0_3V3", "11": "MUX_A1_3V3",                                 # GP7, GP8
    "14": "ENC_A", "15": "ENC_B", "16": "ENC_SW",                           # GP10..GP12
    "19": "SDA", "20": "SCL",                                               # GP14, GP15
    "21": "CS_POS_3V3", "22": "CS_SIZE_3V3", "24": "SCK_3V3", "25": "MOSI_3V3",  # GP16..GP19
    # expansion header J4: every free GPIO
    "1": "GP0", "2": "GP1", "12": "GP9", "17": "GP13", "26": "GP20", "27": "GP21",
    "29": "GP22", "31": "GP26", "32": "GP27", "34": "GP28",
    # RUN, 3V3_EN (internal pull-up), ADC_VREF and VBUS unused
    "30": None, "35": None, "37": None, "40": None,
}
part("U1", "MCU_Module:RaspberryPi_Pico_W", "Pico 2 W", "Module:RaspberryPi_Pico_Common_THT",
     32, 46, PICO, mpn="SC1634")
R("R1", "10k", 12, 20, "BLANK_3V3", "GND")       # beam dark while the Pico boots

# ---------------------------------------------------------------- power
# +5 V from the circle generator through D1 into VSYS. On USB alone the Pico runs from
# VBUS through its own diode; D1 keeps USB from feeding the generator's 5 V rail.
part("D1", "Device:D_Schottky", "B5819W", FP_SOD123, 22, 90, {"1": "VSYS", "2": "+5V"},
     lcsc="C8598", mpn="B5819W", rot=180)
C("C1", "10uF", 12, 96, "+5V", fp=FP_C0805)
C("C2", "10uF", 34, 96, "VSYS", fp=FP_C0805)

# ---------------------------------------------------------------- buffers
# 74HCT541: Y_n = A_n, outputs enabled with G1 = G2 = low. Powered from the generator's
# +5 V, so the logic levels match its supply. Unused inputs to GND.
# Channel order follows J1's top-to-bottom pin order (pin 1 at the top, same orientation as
# the circle generator's J2, so the ribbon needs no twist).
BUF_FAST = ["SIN_SQ", "COS_SQ", "SYNC", "BLANK", "LDAC"]
BUF_SLOW = ["SCK", "MOSI", "CS_SIZE", "CS_POS", "MUX_A0", "MUX_A1"]


def buffer(ref, x, y, signals):
    nets = {"1": "GND", "19": "GND", "10": "GND", "20": "+5V"}
    for i in range(8):
        a, yo = str(2 + i), str(18 - i)              # A_i on pins 2..9, Y_i on pins 18..11
        if i < len(signals):
            nets[a] = signals[i] + "_3V3"
            nets[yo] = signals[i] + "_B"
        else:
            nets[a] = "GND"
            nets[yo] = None
    part(ref, "74xx:74HCT541", "74HCT541", FP_BUF, x, y, nets)


U2_XY, U3_XY = (78, 26), (78, 72)
buffer("U2", *U2_XY, BUF_FAST)
buffer("U3", *U3_XY, BUF_SLOW)
C("C3", "100nF", 66, 12, "+5V")
C("C4", "100nF", 66, 58, "+5V")

# 33 ohm series resistors, buffer side -> connector side
for i, sig in enumerate(BUF_FAST + BUF_SLOW):
    y = 16 + 4 * i if i < len(BUF_FAST) else 60 + 4 * (i - len(BUF_FAST))
    R(f"R{10 + i}", "33", 100, y, sig + "_B", sig, rot=90)

# ---------------------------------------------------------------- interface
# Wire order in the ribbon = pin order: every fast signal has a GND wire beside it.
J1_PINS = {
    "1": "GND", "2": "SIN_SQ", "3": "GND", "4": "COS_SQ", "5": "GND", "6": "SYNC",
    "7": "GND", "8": "BLANK", "9": "GND", "10": "LDAC", "11": "GND", "12": "SCK",
    "13": "MOSI", "14": "GND", "15": "CS_SIZE", "16": "CS_POS", "17": "MUX_A0",
    "18": "MUX_A1", "19": "+5V", "20": "+5V",
}
part("J1", "Connector_Generic:Conn_02x10_Odd_Even", "To circle generator", FP_IDC20, 138, 30, J1_PINS)

# ---------------------------------------------------------------- encoder, I2C
# Encoder on a 4-wire cable: A, B, switch, common (encoder C and switch S2 both to GND).
part("J2", "Connector_Generic:Conn_01x04", "Encoder", FP_HDR4, 154, 72,
     {"1": "ENC_A", "2": "ENC_B", "3": "ENC_SW", "4": "GND"})
for i, sig in enumerate(("ENC_A", "ENC_B", "ENC_SW")):
    R(f"R{2 + i}", "10k", 120 + 8 * i, 68, "+3V3", sig)        # pull-up
    C(f"C{5 + i}", "10nF", 120 + 8 * i, 78, sig)                # 100 us debounce
# I2C for an optional DS3231 module or a light sensor (pin order of common DS3231 modules)
part("J3", "Connector_Generic:Conn_01x04", "I2C (optional RTC)", FP_HDR4, 154, 90,
     {"1": "GND", "2": "+3V3", "3": "SDA", "4": "SCL"})
R("R5", "4.7k", 128, 88, "+3V3", "SDA")
R("R6", "4.7k", 136, 88, "+3V3", "SCL")
# expansion: every free GPIO, with 3V3 and a GND for every few wires
part("J4", "Connector_Generic:Conn_02x08_Odd_Even", "Expansion (free GPIO)", FP_HDR2x8, 140, 106, {
    "1": "+3V3", "2": "GND", "3": "GP0", "4": "GP1", "5": "GP9", "6": "GP13",
    "7": "GP20", "8": "GP21", "9": "GP22", "10": "GND", "11": "GP26", "12": "GP27",
    "13": "GP28", "14": "GND", "15": "+3V3", "16": "GND"})

# ---------------------------------------------------------------- mounting
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         38 + 4 * i, 104, {})

PWR_FLAGS = {
    "+5V": (12 * G, 88 * G),     # from J1 (passive pins)
    "VSYS": (44 * G, 88 * G),    # D1 into the Pico's VSYS input
}
GROUPS = [
    ("Pico 2 W (soldered)", 4, 8, 58, 80),
    ("Power: +5 V from the generator", 4, 82, 58, 112),
    ("74HCT541 buffers, 3.3 V -> 5 V", 60, 8, 112, 112),
    ("To the circle generator (2x10 IDC)", 114, 8, 160, 58),
    ("Encoder, I2C (optional RTC), expansion", 114, 60, 160, 114),
]
NOTES = [
    ("BLANK pull-down: beam dark while the Pico boots", 6, 26),
    ("GP2-GP5: one PIO program (consecutive pins)", 6, 76),
    ("Ribbon wire order = pin order: GND beside every fast signal", 116, 44),
]

# Wires: polylines of pin ends ("REF.PIN") and sheet points (grid units). Only the GND
# pins that would otherwise stack power symbols are wired; everything else uses labels.
WIRES, TAGS = [], []


def gnd_bus(points, x, tag_xy):
    """Each (pin, y) horizontally to a vertical bus at x, one GND symbol at tag_xy."""
    ys = [y for _, y in points]
    WIRES.append([(x, min(ys)), (x, max(ys))])
    for pin, y in points:
        WIRES.append([pin, (x, y)])
    WIRES.append([(x, tag_xy[1]), tag_xy] if tag_xy[0] != x else [(x, max(ys)), tag_xy])
    TAGS.append(("GND", tag_xy, 270))


# J1: odd pins on the left at x 136, pin 1 at y 26
gnd_bus([(f"J1.{n}", 26 + (n - 1) // 2) for n in (1, 3, 5, 7, 9, 11)], 134, (132, 26))
# buffers: unused inputs and both enables (pins 2+i at y-5+i, G1 at y+4, G2 at y+5)
for ref, (x, y), used in (("U2", U2_XY, len(BUF_FAST)), ("U3", U3_XY, len(BUF_SLOW))):
    pts = [(f"{ref}.{2 + i}", y - 5 + i) for i in range(used, 8)]
    pts += [(f"{ref}.1", y + 4), (f"{ref}.19", y + 5)]
    gnd_bus(pts, x - 7, (x - 7, y + 7))

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com and lcsc.com on 2026-12-01. JLC basic parts
# where there are any; the 0.1 % resistors and C0G caps are extended parts. THT parts
# are hand-fitted (cheaper than JLC's THT assembly): their order numbers are in the MPN.
JLC = {
    ('100nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C14663', 'CC0603KRX7R9BB104'),
    ('10k', 'Resistor_SMD:R_0603_1608Metric'): ('C25804', '0603WAF1002T5E'),
    ('10nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C57112', '0603B103K500NT'),
    ('10uF', 'Capacitor_SMD:C_0805_2012Metric'): ('C15850', 'CL21A106KAYNNNE'),
    ('33', 'Resistor_SMD:R_0603_1608Metric'): ('C23140', '0603WAF330JT5E'),
    ('4.7k', 'Resistor_SMD:R_0603_1608Metric'): ('C23162', '0603WAF4701T5E'),
}
BY_REF = {
    'U2': ('C436096', 'SN74HCT541PWR'),
    'U3': ('C436096', 'SN74HCT541PWR'),
    'D1': ('C8598', 'B5819W'),
}
finish(jlc=JLC, by_ref=BY_REF)

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_NOTES = {
    "J1": "2x10 box header 2.54 (LCSC C160781)",     # the same as the circle generator's J2
}
ORDER_EXTRAS = [
    (2, "Pin header 1×20, 2.54 mm, male", "only if the Pico comes without headers fitted",
     "Pico 2 W, soldered flat onto the board"),
    (2, "IDC socket 2×10, 2.54 mm, for 1.27 mm ribbon", "", "Ribbon to the circle generator's J2"),
    ("~15 cm", "Flat ribbon cable, 20-way, 1.27 mm", "", "Ribbon to the circle generator's J2"),
    (1, "Rotary encoder with push switch", "not chosen yet (the case has an M7 hole)", "Settings, front panel"),
    (1, "Knob for the encoder", "", "Front panel"),
    (1, "Dupont housing 1×4, 2.54 mm, + 4 crimp contacts, 4 stranded wires", "", "Encoder to J2"),
]
