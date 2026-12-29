"""The SID sound board, version 0.2, with a microSD card, as data. The built board is hardware/sid
(0.1); this one is the same but for the card (J7, C25, C26, D3, R17-R24), U3's spare output, and J5, three
pins instead of six. Overview: hardware/sid-sd/README.md.

The SID sound board as data: every part, its pin -> net map and its place on the A3
sheet. hardware/tools/gen_schematic.py turns this into sid.kicad_sch, check_netlist.py
compares KiCad's netlist against it. Overview and wiring of the rest: hardware/sid/README.md.

A C64 SID (MOS 6581 or 8580, or a replacement like ARMSID / SwinSID / FPGASID) on its own
board, driven by the controller through its J4 expansion header. The controller is
already built, so nothing on it changes: a 16-way ribbon plugs onto J4.

Logic: write-only, all at 3.3 V.
- The SID's inputs are TTL level (6581 datasheet: VIH min 2.0 V; the NMOS 6510 only
  guarantees 2.4 V for a high), so 3.3 V CMOS drives them directly. R/W is tied low:
  the SID never drives its data bus, so no 5 V can reach the Pico.
- Two 74HC595 (powered from the Pico's 3.3 V on J4) hold the address and data:
  SPI1 on GP26 (SCK) and GP27 (TX), GP28 latches. U2 (data) is first in the chain.
  Shift 16 bits MSB first: bit 15 SD_CS#, 14 AMP_EN, 13 RES#, 12-8 A4-A0, 7-0 D7-D0.
- GP22 is the 595s' OE#, pulled high: while the Pico boots, the outputs float, the
  pull-downs hold RES# low (SID silent) and AMP_EN low (amplifier off, no pop).
- GP20 is PHI2, 1 MHz from a PWM slice (150 MHz / 150; a PAL C64 runs at 985 kHz, an
  NTSC one at 1.023 MHz: the firmware scales its pitch tables). The SID needs the clock
  running during reset too (RES# low for at least ten cycles).
- GP21 is CS#. A write: shift and latch address + data, then CS# low for about 2 us.
  That always spans a full PHI2 cycle; the SID stores on PHI2's falling edge while CS#
  is low. Writing the same value twice is harmless.
- GP1, the SIDKick's wire back, comes out again on J5: 1 +3V3, 2 GP1, 3 GND.

microSD card (J7, Molex 104031-0811, push-pull), on the three GPIOs of the ribbon nothing used:
- GP0 SD_CLK, GP13 SD_CMD (MOSI), GP9 SD_DAT0 (MISO): SPI by PIO, as SPI1 is the SID bus' and
  SPI0 has no clock pin here. GP0 for the clock: it has a GND wire beside it in the ribbon.
- Chip select (DAT3) is U3's spare output, bit 15 of the 595s' word: it changes with a shift and a
  latch, in turn with the SID's writes. R17 pulls it up: no card selected while the 595s are off
  (OE# high). So the firmware has to keep OE# low to use the card.
- R17-R20 and R23, 10k pull-ups on all lines but the clock, as the SD specification asks; with DAT3 high
  the same wires do the card's own 1-bit mode, too.
- R21 33 ohm at the card's output. The clock's and CMD's source is the Pico, 11 cm of ribbon
  away, on a controller without resistors for them: use the pins' low drive strength and slow
  edges. R22 100k holds the clock low while the Pico boots.
- D3, yellow, with R24 to chip select: lit while the card is selected, by the hardware alone, ~0.4 mA
  into U3's output. Dark while the 595s are off.
- +3V3 from the Pico over the ribbon, C25 and C26 at the socket: a card takes 100-200 mA for moments.

Power: +5 V from one of two inputs, chosen with JP4 (never both: that would tie the USB
charger's 5 V to the power board's):
- JP4 1-2: J2, straight from the power board (two wires soldered to the underside of its
  J2, pins 1 +5V and 2 GND).
- JP4 2-3: J6, its own USB-C (5.1k on CC1/CC2 asks for plain 5 V, no PD), behind a
  1.1 A polyfuse and a TVS, as on the power board. Takes the SID's load off the power
  board's fuse.
No diode OR: its 0.3-0.4 V drop would put the 6581's VCC below its 4.75 V minimum.
The ribbon's GND ties the board to the controller either way.
Not from the controller or the Pico: that current would
flow through the circle generator, whose DACs run from the same +5 V behind only a ferrite,
and back through its star ground. The Pico's VBUS only has power from its own USB, and
VSYS sits behind the controller's D1 at about 4.7 V, below the 6581's 4.75 V minimum.
- +5VA (FB1): the SID's VCC, 70 mA typ / 100 mA max.
- VDD: MT3608 boost from +5 V to 14.7 V, LC filter, then L78L12 (6581) or 78L09 (8580),
  chosen with JP1. VDD current 25 mA typ / 40 mA max. Neither jumper fitted: no VDD, the
  safe state for an unknown chip (12 V destroys an 8580).
- PAM8302 class-D amplifier on +5 V directly, beside J2, so its current doesn't pass
  through FB1.

Audio: AUDIO OUT (open source follower at ~6 V DC) -> R10 1k to GND (datasheet) -> C20
10 uF -> line out J3 (mono on tip and ring) and, through RV1 (sets the maximum level;
the SID's own 4-bit volume register does the rest), to the PAM8302 (gain
150k / (10k + 47k) = 2.6) -> speaker on J4.
Filter: 470 pF C0G across CAP1A/B and CAP2A/B, plus 22 nF each through JP2 / JP3
(fit both for an 8580). EXT IN is AC-grounded with 1 uF (datasheet: AC-couple, 1-10 uF;
the pin biases itself to ~6 V). POTX / POTY are unused.

J1 (2x8, the controller's J4 pinout; a 16-way ribbon, pin 1 to pin 1):
  1 +3V3, 2 GND, 3 SD_CLK (GP0), 4 GP1, 5 SD_DAT0 (GP9), 6 SD_CMD (GP13), 7 PHI2 (GP20), 8 CS# (GP21), 9 OE# (GP22),
  10 GND, 11 SCK (GP26), 12 SER (GP27), 13 RCLK (GP28), 14 GND, 15 +3V3, 16 GND.
"""
from parts import *

TITLE = "Arcade scope clock SID sound board with SD card"
REV = "0.2"
PAPER = "A2"
COMMENTS = ["MOS 6581 / 8580 in a ZIF socket, on the controller's J4", "Values and decisions: hardware/sid-sd/tools/design.py"]

# Nets drawn with KiCad power symbols (power:<name>); all others get net labels.
POWER_NETS = {"GND", "+5V", "+5VA", "+3V3", "+12V", "+9V", "+15V"}

FP_IDC16 = "Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical"
FP_HDR3 = "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical"
FP_HDR2 = "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical"
FP_SD = "Connector_Card:microSD_HC_Molex_104031-0811"
FP_JST2 = "Connector_JST:JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical"
FP_JACK = "Connector_Audio:Jack_3.5mm_PJ320D_Horizontal"
FP_SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"
FP_SOT89 = "Package_TO_SOT_SMD:SOT-89-3"
FP_MSOP8 = "Package_SO:MSOP-8_3x3mm_P0.65mm"
FP_SOD123 = "Diode_SMD:D_SOD-123"
FP_L_POWER = "Inductor_SMD:L_Sunlord_SWPA4030S"
FP_L_FILTER = "Inductor_SMD:L_1210_3225Metric"
FP_FB = "Inductor_SMD:L_0805_2012Metric"
FP_USBC = "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12"
FP_FUSE = "Fuse:Fuse_1206_3216Metric"
FP_SOD123F = "Diode_SMD:D_SOD-123F"
FP_ZIF28 = "Socket:DIP_Socket-28_W11.9mm_W12.7mm_W15.24mm_W17.78mm_W18.5mm_3M_228-1277-00-0602J"

GROUPS = [
    ("From the controller's J4 (ribbon), GP1 out", 4, 6, 40, 66),
    ("74HC595: address, data, RES#, AMP_EN (3.3 V)", 42, 6, 92, 66),
    ("SID 6581 / 8580 (socket)", 94, 6, 160, 66),
    ("+5 V in, VDD: boost, 12 V / 9 V", 4, 68, 92, 112),
    ("Audio: line out, PAM8302, speaker", 94, 68, 160, 97),
    ("microSD card", 164, 6, 212, 66),
]
NOTES = [
    ("Shift 16 bits MSB first: SD_CS# AMP_EN RES# A4..A0 D7..D0", 44, 64),
    ("JP1: 1-2 = 12 V (6581), 2-3 = 9 V (8580). No jumper = no VDD", 6, 110),
    ("JP2 + JP3 fitted: 22 nF filter caps for an 8580", 100, 64.5),
    ("+5 V: JP4 1-2 = J2 (power board), 2-3 = J6 (USB-C). Never from the controller", 6, 72),
]

# ---------------------------------------------------------------- from the controller
part("J1", "Connector_Generic:Conn_02x08_Odd_Even", "From controller J4", FP_IDC16, 18, 24, {
    "1": "+3V3", "2": "GND", "3": "SD_CLK", "4": "GP1", "5": "SD_MISO", "6": "SD_CMD",
    "7": "PHI2_IN", "8": "CS_IN", "9": "OE#", "10": "GND", "11": "SCK", "12": "SER",
    "13": "RCLK", "14": "GND", "15": "+3V3", "16": "GND"})
C("C1", "10uF", 10, 40, "+3V3", fp=FP_C0805)
# GP1, for the SIDKick's wire back (its A8/IO); the card has the other three of 0.1's J5
part("J5", "Connector_Generic:Conn_01x03", "GP1 (SIDKick's wire back)", FP_HDR3, 18, 54, {
    "1": "+3V3", "2": "GP1", "3": "GND"})
# 33 ohm at the source end of the two fast lines; CS# pulled high (no write while the Pico boots)
R("R1", "33", 32, 20, "PHI2_IN", "PHI2", rot=90)
R("R2", "33", 32, 26, "CS_IN", "CS#", rot=90)
R("R3", "10k", 28, 34, "+3V3", "CS#")
R("R4", "10k", 34, 34, "+3V3", "OE#")             # 595 outputs off until the firmware is up

# ---------------------------------------------------------------- shift registers
# U2 first in the chain (SER from the Pico): D0-D7. U3 second: A0-A4, RES#, AMP_EN, SD_CS#.
part("U2", "74xx:74HC595", "74HC595", FP_SOIC16, 62, 22, {
    "14": "SER", "11": "SCK", "12": "RCLK", "13": "OE#", "10": "+3V3",
    "15": "D0", "1": "D1", "2": "D2", "3": "D3", "4": "D4", "5": "D5", "6": "D6", "7": "D7",
    "9": "SER2", "16": "+3V3", "8": "GND"})
part("U3", "74xx:74HC595", "74HC595", FP_SOIC16, 62, 48, {
    "14": "SER2", "11": "SCK", "12": "RCLK", "13": "OE#", "10": "+3V3",
    "15": "A0", "1": "A1", "2": "A2", "3": "A3", "4": "A4", "5": "RES#", "6": "AMP_EN",
    "7": "SD_CS#", "9": None, "16": "+3V3", "8": "GND"})
C("C2", "100nF", 50, 12, "+3V3")
C("C3", "100nF", 50, 38, "+3V3")
R("R5", "10k", 80, 56, "RES#", "GND")             # SID held in reset while the 595s are off
R("R6", "10k", 86, 56, "AMP_EN", "GND")           # amplifier off likewise

# ---------------------------------------------------------------- SID
# U1's footprint is a 3M Textool 228-1277 ZIF socket (25 x 64 mm with the lever's cam end, which
# reaches 23 mm past pin 1): lift the lever, drop the chip in, lower it. Its 1.0 mm holes on the
# same 600 mil grid also take a plain DIP-28 socket instead.
part("U1", "ScopeClock:SID_6581", "6581 / 8580", FP_ZIF28, 124, 28, {
    "5": "RES#", "6": "PHI2", "7": "GND", "8": "CS#",
    "9": "A0", "10": "A1", "11": "A2", "12": "A3", "13": "A4",
    "15": "D0", "16": "D1", "17": "D2", "18": "D3", "19": "D4", "20": "D5", "21": "D6", "22": "D7",
    "28": "VDD", "25": "+5VA", "1": "CAP1A", "2": "CAP1B", "3": "CAP2A", "4": "CAP2B",
    "26": "EXT_IN", "27": "SID_OUT", "24": None, "23": None, "14": "GND"})
C("C4", "100nF", 146, 10, "VDD")
C("C5", "10uF 25V", 152, 10, "VDD", fp=FP_C0805)
C("C6", "100nF", 146, 20, "+5VA")
C("C7", "10uF", 152, 20, "+5VA", fp=FP_C0805)
# filter: 470 pF always, 22 nF added by JP2 / JP3 for an 8580
C("C8", "470pF C0G", 104, 50, "CAP1A", "CAP1B")
C("C9", "470pF C0G", 104, 58, "CAP2A", "CAP2B")
C("C10", "22nF C0G", 116, 50, "CAP1_8580", "CAP1B", fp=FP_C0805)
C("C11", "22nF C0G", 116, 58, "CAP2_8580", "CAP2B", fp=FP_C0805)
part("JP2", "Connector_Generic:Conn_01x02", "8580 filter 1", FP_HDR2, 128, 50,
     {"1": "CAP1A", "2": "CAP1_8580"})
part("JP3", "Connector_Generic:Conn_01x02", "8580 filter 2", FP_HDR2, 128, 58,
     {"1": "CAP2A", "2": "CAP2_8580"})
C("C12", "1uF", 146, 34, "EXT_IN")                # EXT IN AC-grounded
TP("TP1", "PHI2", 100, 12)

# ---------------------------------------------------------------- microSD card
part("J7", "Connector:Micro_SD_Card_Det2", "microSD", FP_SD, 192, 24, {
    "1": "SD_DAT2", "2": "SD_CS#", "3": "SD_CMD", "4": "+3V3", "5": "SD_CLK", "6": "GND",
    "7": "SD_DAT0", "8": "SD_DAT1", "9": None, "10": None, "SH": "GND"})
for i, sig in enumerate(("SD_CS#", "SD_CMD", "SD_DAT1", "SD_DAT2")):
    R(f"R{17 + i}", "10k", 172 + 8 * i, 44, "+3V3", sig)
R("R23", "10k", 204, 44, "+3V3", "SD_DAT0")
R("R21", "33", 172, 56, "SD_DAT0", "SD_MISO")
R("R22", "100k", 180, 56, "SD_CLK", "GND")
part("D3", "Device:LED", "yellow", FP_LED, 206, 56, {"1": "SD_CS#", "2": "SD_LED"})   # card activity
R("R24", "3.9k", 204, 62, "+3V3", "SD_LED")        # ~0.4 mA, about as D2 on tube-board-74a: bright enough
C("C25", "10uF", 188, 56, "+3V3", fp=FP_C0805)
C("C26", "100nF", 196, 56, "+3V3")

# ---------------------------------------------------------------- power
part("J2", "Connector_Generic:Conn_01x02", "+5 V from power board", FP_JST2, 11, 80,
     {"1": "+5V_EXT", "2": "GND"})
# or USB-C: 5.1k on CC1/CC2 asks any source for plain 5 V (as on the power board)
part("J6", "Connector:USB_C_Receptacle_USB2.0_16P", "USB-C 5 V", FP_USBC, 12, 96, {
    "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS",
    "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "SH": "GND",
    "A5": "CC1", "B5": "CC2",
    "A6": None, "B6": None, "A7": None, "B7": None, "A8": None, "B8": None,
})
R("R15", "5.1k", 26, 104, "CC1", "GND")
R("R16", "5.1k", 30, 104, "CC2", "GND")
part("F2", "Device:Polyfuse", "1.1A hold", FP_FUSE, 26, 86, {"1": "VBUS", "2": "+5V_USB"}, rot=90)
part("D2", "Device:D_Zener", "SMF5.0A", FP_SOD123F, 30, 97, {"1": "+5V_USB", "2": "GND"}, mpn="SMF5.0A (TVS)")
# source select: 1-2 J2, 2-3 USB-C
part("JP4", "Connector_Generic:Conn_01x03", "5 V: J2 / USB-C", FP_HDR3, 22, 76,
     {"1": "+5V_EXT", "2": "+5V", "3": "+5V_USB"})
C("C13", "22uF", 30, 76, "+5V", fp=FP_C1206)
part("FB1", "Device:FerriteBead", "600R@100MHz", FP_FB, 36, 104, {"1": "+5V", "2": "+5VA"})
# MT3608 boost: +5 V -> L1 -> SW -> D1 -> VBOOST = 0.6 V x (1 + 47k / 2k) = 14.7 V
part("U4", "Regulator_Switching:MT3608", "MT3608", FP_SOT23_6, 42, 84, {
    "5": "+5V", "4": "+5V", "1": "SW", "2": "GND", "3": "FB", "6": None})
C("C14", "10uF", 32, 90, "+5V", fp=FP_C0805)
part("L1", "Device:L", "22uH", FP_L_POWER, 42, 76, {"1": "+5V", "2": "SW"}, rot=90)
part("D1", "Device:D_Schottky", "B5819W", FP_SOD123, 52, 76, {"1": "VBOOST", "2": "SW"},
     lcsc="C8598", mpn="B5819W")
C("C15", "22uF 25V", 58, 82, "VBOOST", fp=FP_C1206)
R("R7", "47k", 52, 86, "VBOOST", "FB")
R("R8", "2k", 52, 94, "FB", "GND")
# LC filter, then the two regulators; JP1 picks one for VDD
part("L2", "Device:L", "10uH", FP_L_FILTER, 66, 76, {"1": "VBOOST", "2": "+15V"}, rot=90)
C("C16", "22uF 25V", 72, 82, "+15V", fp=FP_C1206)
part("U5", "Regulator_Linear:L78L12_SOT89", "L78L12", FP_SOT89, 80, 80,
     {"3": "+15V", "2": "GND", "1": "+12V"})
part("U6", "Regulator_Linear:L78L09_SOT89", "78L09", FP_SOT89, 80, 96,
     {"3": "+15V", "2": "GND", "1": "+9V"})
C("C17", "1uF", 72, 100, "+15V")
C("C18", "1uF", 88, 86, "+12V")
C("C19", "1uF", 88, 102, "+9V")
part("JP1", "Connector_Generic:Conn_01x03", "VDD: 12 V / 9 V", FP_HDR3, 62, 104,
     {"1": "+12V", "2": "VDD", "3": "+9V"})
TP("TP2", "VDD", 70, 108)

# ---------------------------------------------------------------- audio
R("R10", "1k", 100, 80, "SID_OUT", "GND")         # source resistor (datasheet)
part("C20", "Device:C", "10uF 25V", FP_C0805, 106, 76, {"1": "SID_OUT", "2": "AUDIO"}, rot=90)
R("R11", "100k", 112, 80, "AUDIO", "GND")         # holds the outputs at 0 V DC
# line out: mono on tip and ring, 3- or 4-pole plugs
R("R12", "100", 118, 76, "AUDIO", "LINE", rot=90)
part("J3", "Connector_Audio:AudioJack4", "Line out", FP_JACK, 150, 76,
     {"T": "LINE", "R1": "LINE", "R2": "GND", "S": "GND"})
# amplifier: RV1 sets the maximum level, gain 150k / (10k + 47k)
part("RV1", "Device:R_Potentiometer_Trim", "10k", FP_TRIM, 102, 90,
     {"1": "AUDIO", "2": "VOL", "3": "GND"})
R("R13", "47k", 110, 86, "VOL", "AMP_P", rot=90)
C("C21", "220nF", 116, 86, "AMP_P", "AMP_INP")
R("R14", "47k", 110, 94, "GND", "AMP_N", rot=90)
C("C22", "220nF", 116, 94, "AMP_N", "AMP_INN")
part("U7", "Amplifier_Audio:PAM8302AAS", "PAM8302A", FP_MSOP8, 132, 89, {
    "1": "AMP_EN", "2": None, "3": "AMP_INP", "4": "AMP_INN",
    "5": "SPK_P", "8": "SPK_N", "6": "+5V", "7": "GND"})
C("C23", "1uF", 144, 88, "+5V")
C("C24", "10uF", 150, 88, "+5V", fp=FP_C0805)
part("J4", "Connector_Generic:Conn_01x02", "Speaker 8R", FP_JST2, 154, 94,
     {"1": "SPK_P", "2": "SPK_N"})
TP("TP3", "AUDIO", 112, 72)

# ---------------------------------------------------------------- mounting
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         6 + 4 * i, 62, {})

PWR_FLAGS = {
    "+5V": (36 * G, 76 * G),       # through JP4 (passive pins)
    "+5V_EXT": (6 * G, 76 * G),    # from J2
    "+5V_USB": (36 * G, 86 * G),   # through F2
    "VBUS": (20 * G, 82 * G),      # from J6
    "+3V3": (10 * G, 12 * G),      # from J1
    "GND": (10 * G, 46 * G),
    "+5VA": (40 * G, 108 * G),     # behind FB1
    "VBOOST": (56 * G, 72 * G),    # D1 output
    "+15V": (70 * G, 72 * G),      # behind L2
    "VDD": (66 * G, 108 * G),      # through JP1
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Active parts checked on jlcsearch.tscircuit.com on 2026-12-04 (stock in brackets):
# 74HC595D C5947 (basic, 353k), MT3608 C84817 (125k), L78L12ACUTR C69601 (5.7k),
# 78L09 C22458782 (8.7k), PAM8302AASCR C113367 (18k), SLW4030S220MST C206327 (6k),
# 470 pF C0G C342912 (3k), PJ-320D C431535 (79k), GZ2012D601TF C1017 (basic, 613k).
# The basic resistors and capacitors are JLC's usual basic parts; the ones already used on
# the other boards are copied from there. 22 nF C0G 0805: Murata GRM21B5C1H223JA01L C77069
# (extended, 44.5k in stock on JLC's own parts search, 2026-12-04; jlcsearch lists it without
# stock). THT parts are hand-fitted.
JLC = {
    ('100nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C14663', 'CC0603KRX7R9BB104'),
    ('1uF', 'Capacitor_SMD:C_0603_1608Metric'): ('C15849', 'CL10A105KB8NNNC'),
    ('220nF', 'Capacitor_SMD:C_0603_1608Metric'): ('C21120', 'CL10B224KA8NNNC'),
    ('10uF', 'Capacitor_SMD:C_0805_2012Metric'): ('C15850', 'CL21A106KAYNNNE'),
    ('10uF 25V', 'Capacitor_SMD:C_0805_2012Metric'): ('C15850', 'CL21A106KAYNNNE'),
    ('22uF', 'Capacitor_SMD:C_1206_3216Metric'): ('C12891', 'CL31A226KAHNNNE'),
    ('22uF 25V', 'Capacitor_SMD:C_1206_3216Metric'): ('C12891', 'CL31A226KAHNNNE'),
    ('470pF C0G', 'Capacitor_SMD:C_0603_1608Metric'): ('C342912', 'CGA3E2C0G1H471JT0Y0N'),
    ('22nF C0G', 'Capacitor_SMD:C_0805_2012Metric'): ('C77069', 'GRM21B5C1H223JA01L'),
    ('33', 'Resistor_SMD:R_0603_1608Metric'): ('C23140', '0603WAF330JT5E'),
    ('100', 'Resistor_SMD:R_0603_1608Metric'): ('C22775', '0603WAF1000T5E'),
    ('1k', 'Resistor_SMD:R_0603_1608Metric'): ('C21190', '0603WAF1001T5E'),
    ('3.9k', 'Resistor_SMD:R_0603_1608Metric'): ('C23018', '0603WAF3901T5E'),
    ('5.1k', 'Resistor_SMD:R_0603_1608Metric'): ('C23186', '0603WAF5101T5E'),
    ('2k', 'Resistor_SMD:R_0603_1608Metric'): ('C22975', '0603WAF2001T5E'),
    ('10k', 'Resistor_SMD:R_0603_1608Metric'): ('C25804', '0603WAF1002T5E'),
    ('47k', 'Resistor_SMD:R_0603_1608Metric'): ('C25819', '0603WAF4702T5E'),
    ('100k', 'Resistor_SMD:R_0603_1608Metric'): ('C25803', '0603WAF1003T5E'),
}
BY_REF = {
    'U2': ('C5947', '74HC595D'),
    'U3': ('C5947', '74HC595D'),
    'U4': ('C84817', 'MT3608'),
    'U5': ('C69601', 'L78L12ACUTR'),
    'U6': ('C22458782', '78L09 (SOT-89)'),
    'U7': ('C113367', 'PAM8302AASCR'),
    'L1': ('C206327', 'SLW4030S220MST'),
    'L2': ('C304184', 'CMI322513X100KT'),
    'D1': ('C8598', 'B5819W'),
    'FB1': ('C1017', 'GZ2012D601TF'),
    'J3': ('C431535', 'PJ-320D'),
    'U1': ('', 'ZIF socket, 28-pin, 600 mil (Reichelt TEX 28 or 3M 228-1277-00-0602J); the SID goes in it'),
    'J1': ('', 'Box header 2x8, 2.54 mm (LCSC C2977594)'),
    'J2': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J6': ('C165948', 'TYPE-C-31-M-12'),
    'F2': ('C71465', 'nSMD110'),
    'D2': ('C2688145', 'SMF5.0A'),
    'D3': ('C89811', 'NCD0603Y2'),       # yellow, 'preferred' at JLC: no loading fee (2026-12-30)
    'J7': ('C585350', '1040310811'),     # 34k in stock (jlcsearch.tscircuit.com, 2026-12-29)
    'JP4': ('', '2.54 mm pin header 1x03, plus a jumper'),
    'J4': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J5': ('', '2.54 mm pin header 1x03'),
    'JP1': ('', '2.54 mm pin header 1x03, plus a jumper'),
    'JP2': ('', '2.54 mm pin header 1x02, plus a jumper (8580 only)'),
    'JP3': ('', '2.54 mm pin header 1x02, plus a jumper (8580 only)'),
    'RV1': ('', 'Bourns 3296W-1-103LF'),
}
finish(jlc=JLC, by_ref=BY_REF)

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_NOTES = {
    "U1": ("ZIF socket 28-pin, 600 mil: Reichelt TEX 28 (50.4 x 22.9 mm; mount the lever towards the board's "
           "top edge, and check that the end without the lever reaches no more than 7 mm past the last pin). "
           "Or 3M Textool 228-1277-00-0602J, or a plain DIP-28 socket, 600 mil, in the same holes"),
}
ORDER_EXTRAS = [
    (1, "SID chip: MOS 6581 or 8580, or a replacement (ARMSID, SwinSID, FPGASID)",
        "buy from a seller who tests them: many 'new' SIDs are relabelled or dead",
        "Sound; set JP1 (and JP2/JP3) for the chip before power-on"),
    (1, "microSD card, 32 GB or less (FAT32)", "", "J7"),
    (2, "IDC socket 2×8, 2.54 mm, for 1.27 mm ribbon", "", "Ribbon from the controller's J4"),
    ("~20 cm", "Flat ribbon cable, 16-way, 1.27 mm", "", "Ribbon from the controller's J4"),
    (2, "JST XH housing, 2-pin", "JST XHP-2", "Power cable to J2, speaker cable to J4"),
    (4, "JST XH crimp contact", "JST SXH-001T-P0.6", "Power and speaker cables"),
    ("~30 cm", "Stranded wire, red and black, 0.25 mm²", "",
     "+5 V and GND from the underside of the power board's J2 (pins 1 and 2) to J2"),
    (1, "Speaker, 8 Ω, 1–2 W, about 40 mm", "keep it away from the tube: its magnet bends the beam",
     "Sound"),
    (4, "Jumper, 2.54 mm", "", "JP1 (VDD), JP2 and JP3 (8580 filter), JP4 (5 V source)"),
    (1, "USB-C cable and a 5 V charger port", "only when J6 is used instead of J2", "5 V in"),
]
