"""The arcade scope clock I/O board as data: every part, its pin -> net map and its place on
the A3 sheet. hardware/tools/gen_schematic.py turns this into io-board.kicad_sch.

A small board on the controller's I2C header (J3), so nothing on the built controller
changes. It does three things:
- switches the tube board on and off from software (its 15 V, through the tube board's J5),
- measures the room's light (for night dimming),
- measures the temperature inside the case,
- keeps the time through a power cut (RTC with a backup cell),
- sets the speaker's volume: a digital potentiometer in place of the SID board's RV1.
The speaker needs no switch here: the SID board's AMP_EN (bit 14 of its 595 chain) already
shuts its PAM8302 down; muting it for the line out is a firmware setting.

I2C (the controller's I2C1, GP14 SDA / GP15 SCL; its R5/R6 4.7k pull-ups are the bus's only
ones, so none here). Addresses, none taken twice:
  0x10 VEML7700 light, 0x41 PCA9536 I/O, 0x48 TMP102 temperature, 0x6F MCP7940N clock,
  0x28 DS1882 volume,
  0x60 MCP4725 (planned on the tube board, hardware/tube-board/i2c-brightness.md).
J1 takes the bus in, J2 passes it on unchanged (later the tube board's brightness). Both have the controller J3's pin order: 1 GND, 2 +3V3, 3 SDA, 4 SCL.
Power: the Pico's 3.3 V through the cable, a few mA (K1's LED 5 mA at most).

Tube board on/off: K1, a photo relay (Toshiba TLP241A: 40 V, 2 A, 0.15 ohm, contact isolated
from its LED), in series with the tube board's +15 V. J3's two wires go where the jumper on
the tube board's J5 sits today; in the case, in series with the front switch's tube pole,
so that switch stays the hard off. 15 V x ~0.5 A: 40 mW in the contact. Isolated, so it
can sit in the + line (a low-side switch would be bridged by the ribbon's ground).
- PCA9536 IO0 (TUBE_ON) high -> R2 -> K1's LED: (3.3 V - 1.3 V) / 390 = 5 mA (TLP241A
  trigger current 3 mA max; the PCA9536 drives 10 mA).
- R1 100k pulls TUBE_ON low: the PCA9536's pins are inputs after power-up, so the tube
  board stays off until the firmware switches it on, also with the cable unplugged or the
  controller off or booting.
- JP1, a solder jumper across K1's contact: closed, the tube board is always on (bring-up,
  or without the firmware for it).
- IO2 and IO3 come out on J4 for later (buttons, a fan), with GND and +3V3.

SID board on/off: IO1 (SID_ON) switches the +5 V to J7 with a P-MOSFET (AO3401A, 60 mOhm
at -4.5 V: ~30 mV at the SID board's 0.5 A). Muted with AMP_EN, the SID board still draws
~0.25 A (the SID, its 12 V boost); off, nothing.
- SID_ON high -> Q1 (2N7002) pulls Q2's gate down through R8 10k against R9 100k:
  Vgs = -4.5 V, on. R7 100k holds SID_ON low after power-up: the SID board stays off until
  the firmware switches it on (as the tube board). C17 100 nF gate-source with R8: the
  turn-on takes ~1 ms, so the SID board's input caps don't pull the +5 V down.
- JP2, a solder jumper across Q2: closed, the SID board is always powered (bring-up, or
  without the firmware for it).
- Only for the SID board's JP4 on 1-2 (its J2); on its own USB-C the switch has no effect.
- Firmware order: on: SID_ON high, wait ~20 ms, then start the SID bus (PHI2, the 595s'
  OE#). Off: AMP_EN low, stop PHI2, OE# high (the 595 outputs float, the board's pull-downs
  hold them low), then SID_ON low. Never drive the 595 outputs into an unpowered SID.

Light: VEML7700, looks up, so the board's top faces the room: it sits behind a small hole
or window in the case. Temperature: TMP102 at the far end from K1 (which warms by a few
mW only), ADD0 to GND; ALERT unused.

Clock: MCP7940N (0x6F) with a 32.768 kHz crystal (9 pF load: 2 x 12 pF C0G, about 3 pF
stray), backed by a CR2032 on the board's underside. The clock still sets itself by NTP
every hour; the RTC only bridges a power cut until Wi-Fi is back, so the clock shows the
time at once instead of "--:--". Why not a DS3231: about $8 and not in stock at JLC; the
MCP7940N is about $1, and its crystal's +-20 ppm (under 2 s a day) is trimmed by the
firmware against NTP (OSCTRIM), which beats the DS3231's +-2 ppm while the case's
temperature is steady. It switches to the cell by itself once the firmware has set VBATEN
(register 0x03, bit 3): it must, or the time is lost. Backup current about 1 uA: a CR2032
(220 mAh) lasts longer than its shelf life. MFP (open drain) unused.

Volume: DS1882 (Maxim, dual audio log pot, 45k, 63 steps of 1 dB plus mute, zero-crossing
detection) replaces the SID board's RV1, so the SID board doesn't change: leave RV1 out and
solder a 1x3 pin header into its holes; a 3-wire cable (twisted) goes to J5, pin for pin
(1 AUDIO, 2 VOL = the wiper, 3 GND). The SID tunes set the SID's own master volume ($D418)
themselves, so this is the only volume the clock controls. Pot 0 only; pot 1's pins to GND.
- Supplies (datasheet): VDD (logic) 4.5-5.5 V, VCC (pots) 4.5-7 V, V- -4.5 to -7 V, the pot
  pins anywhere within V-..VCC. VDD must never exceed VCC, VCC first: both from the same
  +5 V. J6 (JST XH 3-pin) brings +5 V, GND and -15 V from the underside of the power
  board's J2 (pins 1, 2 and 5; the SID board takes its +5 V from the same pins); the
  circle generator's cable stays as it is, so the clock's main current doesn't pass this
  board. J7 passes the +5 V (switched by Q2, see below) on to the SID board's J2 (its JP4 on 1-2), so the power board
  needs only one tap for both boards: up to ~0.5 A (SID, its boost, the speaker amplifier)
  through J6 pin 1 and J7, on wide copper. The 6581 needs VCC >= 4.75 V: two more JST
  contacts and the wires drop ~30-50 mV at 0.5 A with 0.5 mm2 wire; keep the wires short.
  V- = -5 V from an L79L05 (as the circle generator's L79L12): linear, nothing
  switches on this board. The DS1882 takes about 10 uA from it, the 79L05 a few mA itself.
  The power board's switch cuts +5 V and -15 V together; the TPS65131 brings -15 V up
  within milliseconds, while the SID is still silent.
- So the audio goes straight through, DC-coupled: AUDIO (0 V DC, the SID board's R11
  holds it) to H0, L0 to GND, the wiper W0 to VOL. No coupling cap, no bias, and the
  zero-crossing detector sees the signal against GND as it should: a wiper move waits
  until H0 = L0 (at most 50 ms), so no click.
- The load on AUDIO: 45k (RV1 was 10k), with the SID board's R11 100k about 31k: fine for
  its C20 10 uF. The wiper drives the SID board's R13 47k; in mid positions the pot's own
  source resistance (up to ~11k) takes up to ~2 dB more off: still monotonic, the firmware's
  table can take it up.
- I2C: VIH is 0.8 x VDD = 4 V, more than the 3.3 V bus gives: a PCA9306 translates (VREF1
  = +3V3, VREF2 = EN through 200k from +5V, 4.7k pull-ups to +5V on the DS1882's side). The
  3.3 V side keeps the controller's 4.7k pull-ups. With the 5 V off, the PCA9306 isolates
  the DS1882's side, so the rest of the bus works on.
- J8 brings the 5 V side out for extensions: GND, +5V (straight from J6, not switched),
  SDA5, SCL5 (the PCA9306's 5 V side, with R4/R5's 4.7k to +5V). 5 V parts go there
  without a level shifter of their own; 3.3 V parts on J2. Without J6's 5 V the PCA9306
  cuts that side off and the 3.3 V bus works on. Current for extensions: what the power
  board's fuse leaves (with the 0.2 board's eFuse at ~2 A: ~0.7 A at the clock's peak).
- Address 0101 A2 A1 A0, all to GND: 0x28. CE (active low) to GND.
- Configuration register (EEPROM, factory 0x87): the firmware writes 0x86 once: volatile
  wipers (mute at power-up: no pop, no EEPROM wear; the volume lives in the clock's
  settings), zero-crossing on, 63 positions + mute. Wiper: 0x00 | position (0 = 0 dB,
  62 = -62 dB, 63 = mute).
"""
from parts import *

TITLE = "Arcade scope clock I/O board"
REV = "0.1"
PAPER = "A3"
COMMENTS = ["On the controller's I2C: tube board on/off, light, temperature",
            "Values and decisions: hardware/io-board/tools/design.py"]

POWER_NETS = {"GND", "+3V3", "+5V", "-15V"}

FP_HDR4 = "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"
FP_HDR5 = "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical"
FP_JST2 = "Connector_JST:JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical"
FP_JST3 = "Connector_JST:JST_XH_B3B-XH-A_1x03_P2.50mm_Vertical"
FP_MSOP8 = "Package_SO:MSOP-8_3x3mm_P0.65mm"
FP_SJ2 = "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm"

GROUPS = [
    ("I2C from the controller's J3, and on", 4, 6, 40, 50),
    ("PCA9536: tube board on/off (K1), SID board on/off (Q2), spare I/O", 42, 6, 114, 50),
    ("Light, temperature, clock (CR2032 on the underside)", 4, 52, 114, 79),
    ("Volume: DS1882 in place of the SID board's RV1; +5 V and -15 V in, -5 V (79L05), I2C 3.3 <-> 5 V", 2, 80, 76, 108),
]
NOTES = [("No pull-ups here: the controller's 4.7k are the bus's", 6, 48),
         ("TUBE_ON low after power-up: tube board off. JP1 closed: always on", 44, 48)]

# ================================================================ I2C in and out
part("J1", "Connector_Generic:Conn_01x04", "I2C from controller J3", FP_HDR4, 12, 16,
     {"1": "GND", "2": "+3V3", "3": "SDA", "4": "SCL"})
part("J2", "Connector_Generic:Conn_01x04", "I2C on (DS3231, tube board)", FP_HDR4, 12, 34,
     {"1": "GND", "2": "+3V3", "3": "SDA", "4": "SCL"})
C("C1", "10uF", 30, 16, "+3V3", fp=FP_C0805)

# ================================================================ I/O expander, tube board switch
part("U1", "ScopeClock:PCA9536", "PCA9536", FP_MSOP8, 56, 20, {
    "7": "SDA", "6": "SCL", "1": "TUBE_ON", "2": "SID_ON", "3": "IO2", "5": "IO3",
    "8": "+3V3", "4": "GND"})
C("C2", "100nF", 56, 10, "+3V3")
R("R1", "100k", 70, 26, "TUBE_ON", "GND")
R("R2", "390", 76, 18, "TUBE_ON", "K1_A")
part("K1", "ScopeClock:PHOTOMOS_1A", "TLP241A", "Package_DIP:SMDIP-4_W9.53mm", 88, 20, {
    "1": "K1_A", "2": "GND", "4": "TUBE_SW_A", "3": "TUBE_SW_B"})
part("J3", "Connector_Generic:Conn_01x02", "To tube board J5 (15 V)", FP_JST2, 104, 20,
     {"1": "TUBE_SW_A", "2": "TUBE_SW_B"})
part("JP1", "Jumper:SolderJumper_2_Open", "Tube always on", FP_SJ2, 96, 32,
     {"1": "TUBE_SW_A", "2": "TUBE_SW_B"})
part("J4", "Connector_Generic:Conn_01x04", "Spare I/O", FP_HDR4, 64, 40,
     {"1": "+3V3", "2": "IO2", "3": "IO3", "4": "GND"})

# ================================================================ light, temperature
part("U2", "ScopeClock:VEML7700", "VEML7700", "ScopeClock:Vishay_VEML7700", 20, 64, {
    "4": "SDA", "1": "SCL", "2": "+3V3", "3": "GND"})
C("C3", "100nF", 32, 64, "+3V3")
part("U3", "ScopeClock:TMP102", "TMP102", "Package_TO_SOT_SMD:SOT-563", 60, 64, {
    "6": "SDA", "1": "SCL", "4": "GND", "5": "+3V3", "3": None, "2": "GND"})
C("C4", "100nF", 72, 64, "+3V3")
part("U4", "ScopeClock:MCP7940N", "MCP7940N", FP_SOIC8, 96, 64, {
    "5": "SDA", "6": "SCL", "1": "X1", "2": "X2", "8": "+3V3", "3": "VBAT", "7": None, "4": "GND"})
C("C5", "100nF", 106, 60, "+3V3")
part("Y1", "Device:Crystal", "32.768kHz 9pF", "Crystal:Crystal_SMD_3215-2Pin_3.2x1.5mm", 84, 68,
     {"1": "X1", "2": "X2"})
C("C6", "12pF C0G", 80, 72, "X1")
C("C7", "12pF C0G", 88, 72, "X2")
part("BT1", "Device:Battery_Cell", "CR2032", "Battery:BatteryHolder_Keystone_3034_1x20mm", 106, 68,
     {"1": "VBAT", "2": "GND"})
# volume: DS1882 in place of the SID board's RV1, its 5 V, -5 V and the I2C level shifter
part("J5", "Connector_Generic:Conn_01x03", "To SID board RV1 (1 AUDIO 2 VOL 3 GND)",
     "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical", 4, 86,
     {"1": "AUDIO", "2": "VOL", "3": "GND"})
part("U5", "ScopeClock:DS1882", "DS1882Z-050", "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm", 30, 90, {
    "13": "SDA5", "14": "SCL5", "12": "GND", "5": "GND", "3": "GND", "2": "GND",
    "8": "AUDIO", "6": "VOL", "7": "GND", "10": "GND", "11": "GND", "9": "GND",
    "16": "+5V", "15": "+5V", "4": "VNEG", "1": "GND"})
C("C8", "100nF", 42, 84, "+5V")          # VDD
C("C9", "100nF", 46, 84, "+5V")          # VCC
C("C10", "100nF", 42, 96, "VNEG")
part("U6", "ScopeClock:PCA9306", "PCA9306", "Package_SO:VSSOP-8_2.3x2mm_P0.5mm", 12, 100, {
    "2": "+3V3", "3": "SCL", "4": "SDA", "1": "GND", "7": "VREF2", "8": "VREF2",
    "6": "SCL5", "5": "SDA5"})
R("R6", "200k", 22, 98, "+5V", "VREF2")
C("C12", "100nF", 22, 104, "VREF2")
R("R4", "4.7k", 26, 98, "+5V", "SDA5")
R("R5", "4.7k", 30, 98, "+5V", "SCL5")
part("J8", "Connector_Generic:Conn_01x04", "I2C 5 V and +5 V for extensions", FP_HDR4, 4, 102,
     {"1": "GND", "2": "+5V", "3": "SDA5", "4": "SCL5"})
part("U7", "Regulator_Linear:L79L05_SOT89", "L79L05", "Package_TO_SOT_SMD:SOT-89-3", 56, 92,
     {"1": "GND", "2": "-15V", "3": "VNEG"}, mpn="L79L05ABUTR")
C("C13", "1uF 50V", 50, 96, "-15V")
C("C11", "10uF", 62, 96, "VNEG", fp=FP_C0805)
part("J6", "Connector_Generic:Conn_01x03", "+5 V, -15 V from the power board", FP_JST3, 60, 82,
     {"1": "+5V", "2": "GND", "3": "-15V"})
C("C16", "10uF", 66, 82, "+5V", fp=FP_C0805)
part("J7", "Connector_Generic:Conn_01x02", "+5 V on to the SID board's J2", FP_JST2, 72, 82,
     {"1": "+5V_SID", "2": "GND"})
# SID board's +5 V on/off (PCA9536 IO1)
R("R7", "100k", 70, 34, "SID_ON", "GND")
part("Q1", "Transistor_FET:2N7002", "2N7002", "Package_TO_SOT_SMD:SOT-23", 78, 36,
     {"1": "SID_ON", "2": "GND", "3": "SID_GN"})
R("R8", "10k", 84, 32, "SID_GN", "SID_G")
R("R9", "100k", 90, 26, "+5V", "SID_G")
C("C17", "100nF", 94, 26, "+5V", "SID_G")
part("Q2", "Transistor_FET:AO3401A", "AO3401A", "Package_TO_SOT_SMD:SOT-23", 98, 36,
     {"1": "SID_G", "2": "+5V", "3": "+5V_SID"})
part("JP2", "Jumper:SolderJumper_2_Open", "SID always on", FP_SJ2, 106, 40,
     {"1": "+5V", "2": "+5V_SID"})
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         84 + 5 * i, 100, {})

PWR_FLAGS = {
    "GND": (8 * G, 46 * G),
    "+3V3": (24 * G, 8 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com on 2026-12-18 (stock and basic/extended change:
# check at upload). The pinouts in hardware/lib/gen_lib.py: check them against the
# datasheets before ordering.
JLC = {
    ('100k', FP_R0603): ('C25803', '0603WAF1003T5E'),
    ('390', FP_R0603): ('C23151', '0603WAF3900T5E'),
    ('100nF', FP_C0603): ('C14663', 'CC0603KRX7R9BB104'),
    ('10uF', FP_C0805): ('C15850', 'CL21A106KAYNNNE'),
    ('12pF C0G', FP_C0603): ('C38523', 'CL10C120JB8NNNC'),
    ('10k', FP_R0603): ('C25804', '0603WAF1002T5E'),
    ('4.7k', FP_R0603): ('C23162', '0603WAF4701T5E'),
    ('200k', FP_R0603): ('C25811', '0603WAF2003T5E'),
    ('1uF 50V', FP_C0603): ('C15849', 'CL10A105KB8NNNC'),
}
BY_REF = {
    'U1': ('C2649389', 'PCA9536DGKR'),
    'U2': ('C1850416', 'VEML7700-TT'),
    'U3': ('C99269', 'TMP102AIDRLR'),
    'K1': ('C2152214', 'TLP241A(TP1,F)'),
    'U4': ('', 'Microchip MCP7940N-I/SN (not in JLC\'s stock when checked: hand-fitted, or global sourcing)'),
    'Y1': ('C2848222', 'FC31M2-32.768-N09LLDT'),
    'U5': ('C7458313', 'DS1882Z-050+ (only a few in JLC\'s stock when checked)'),
    'U6': ('C33196', 'PCA9306DCUR'),
    'U7': ('C157452', 'L79L05ABUTR'),
    'J6': ('', 'JST B3B-XH-A (LCSC C144394)'),
    'J7': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J8': ('', '2.54 mm pin header 1x04 (only if used)'),
    'J5': ('', '2.54 mm pin header 1x03'),
    'BT1': ('', 'Keystone 3034, CR2032 holder, SMD, underside (hand-fitted)'),
    'J1': ('', '2.54 mm pin header 1x04'),
    'J2': ('', '2.54 mm pin header 1x04'),
    'J3': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J4': ('', '2.54 mm pin header 1x04 (only if used)'),
    'Q1': ('C8545', '2N7002'),
    'Q2': ('C15127', 'AO3401A'),
}
finish(jlc=JLC, by_ref=BY_REF, not_in_bom={"JP1", "JP2"})

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (1, "Dupont cable, 4 wires, female-female, ~30 cm", "", "Controller J3 to J1"),
    (1, "JST XH housing, 2-pin", "JST XHP-2", "J3 to the tube board's J5"),
    (2, "JST XH crimp contact", "JST SXH-001T-P0.6", "J3's cable"),
    (1, "Dupont housing 2-pin with 2 contacts", "", "On the tube board's J5, instead of its jumper"),
    ("~40 cm", "Stranded wire, 0.25 mm², two colours", "", "J3 to the tube board's J5 (15 V, 0.5 A)"),
    (4, "M3 nylon standoff and screws", "", "Behind the case's light window"),
    (1, "CR2032 lithium cell", "", "BT1, the clock's backup"),
    (1, "2.54 mm pin header 1x03", "", "In the SID board's RV1 holes, instead of the trimmer"),
    (1, "Dupont cable, 3 wires, female-female, twisted, ~30 cm", "", "SID board RV1 to J5"),
    (1, "JST XH housing, 3-pin, 3 contacts", "JST XHP-3", "J6's cable"),
    ("~30 cm", "Stranded wire, 0.5 mm², red, black and blue", "",
     "+5 V, GND, -15 V from the underside of the power board's J2 (pins 1, 2, 5) to J6"),
    (1, "JST XH housing, 2-pin, 2 contacts", "JST XHP-2", "J7 to the SID board's J2"),
    ("~30 cm", "Stranded wire, 0.5 mm², red and black", "", "J7 to the SID board's J2 (+5 V, GND)"),
]
