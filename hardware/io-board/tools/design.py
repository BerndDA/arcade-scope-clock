"""The arcade scope clock I/O board as data: every part, its pin -> net map and its place on
the A3 sheet. hardware/tools/gen_schematic.py turns this into io-board.kicad_sch.

A small board on the controller's I2C header (J3), so nothing on the built controller
changes. It
- switches the tube board on and off from software (its 15 V, through the tube board's J5),
- switches the SID board's 5 V,
- sets the speaker's volume: a digital potentiometer in place of the SID board's RV1.
The speaker needs no switch here: the SID board's AMP_EN (bit 14 of its 595 chain) already
shuts its PAM8302 down; muting it for the line out is a firmware setting.

I2C (the controller's I2C1, GP14 SDA / GP15 SCL; its R5/R6 4.7k pull-ups are the bus's only
ones, so none here). Addresses, none taken twice:
  0x41 PCA9536 I/O,
  0x44 PT2259 volume (on the 5 V side; also the SHT31's default: use its 0x45),
  0x60 MCP4725 (planned on the tube board, hardware/tube-board/i2c-brightness.md).
J1 takes the bus in; J2, J9 and J10 pass it on unchanged, one breakout each (Dupont cables):
an RTC (a DS3231 module: 0x68, its EEPROM 0x57), a light sensor behind a window in the case
(BH1750 0x23, or VEML7700 0x10) and a temperature sensor (AHT20 0x38, SHT31 at 0x45, BME280
0x76), later the tube board's brightness. Most breakouts bring their own pull-ups: with
three of them and the controller's 4.7k the bus is at ~1.5k (2.2 mA at 3.3 V, within
I2C's 3 mA); remove some if more modules come. All four have the controller J3's pin order: 1 GND, 2 +3V3, 3 SDA, 4 SCL.
Power: the Pico's 3.3 V through the cable, a few mA.

Tube board on/off: Q5, a P-MOSFET (AO3401A: 30 V, 60 mOhm at -4.5 V) in the tube board's +15 V.
J3's two wires go where the jumper on the tube board's J5 sits today, pin for pin: J3.1
TUBE_IN = J5.1 (VPD, from its fuse), J3.2 TUBE_OUT = J5.2 (VIN15). In the case, in series with the
front switch's tube pole, so that switch stays the hard off. 15 V x ~0.5 A: 15 mW in Q5.
It replaces a TLP241A photo relay ($1.57 and JLC's $3.07 loading fee): all basic parts, but
- not isolated: Q5's gate is pulled to this board's GND, which is the tube board's through the
  controller and the ribbon. With the ribbon unplugged Q5 just stays off.
- polarised: swapped wires put Q5's body diode in the forward direction, and the tube board
  is always on. J3's pins are marked IN and OUT on the board.
- TUBE_ON high -> Q6 (2N7002) pulls Q5's gate down through R2 against R3 (100k each): Vgs =
  half the 15 V, -7.5 V. The AO3401A takes 12 V: the divider holds it below that up to 24 V,
  where the tube board's TVS clamps.
- Soft start: C4 10 nF gate-drain sets the slope (~13 V/ms) into the tube board's ~36 uF: about
  1 A at most (a simple model, 2026-12-23, load included), 1.1 A polyfuse and charger are fine with
  it. C3 1 uF gate-source keeps Q5 off when the 15 V arrives suddenly (charger plugged in, front
  switch): C3/C4 leave 0.15 V at the gate; with 100 nF it would turn on for a moment.
  So on takes ~15 ms, off ~0.15-0.2 s: blank first, then switch off.
- R1 4.7k pulls TUBE_ON low (R7 the same for SID_ON). Not 100k: the PCA9536's inputs have pull-ups
  of their own (100k typical, 100 uA at most), and 100k against them left 1.65 V, enough to turn
  on a 2N7002 (threshold 1-2.5 V). With 4.7k: 0.15 V, 0.47 V at worst.
  The PCA9536's pins are inputs after power-up, so the tube
  board stays off until the firmware switches it on, also with the cable unplugged or the
  controller off or booting.
- JP1, a solder jumper across Q5: closed, the tube board is always on (bring-up,
  or without the firmware for it).
- IO2 and IO3 come out on J4 for later (buttons, a fan), with GND and +3V3.

SID board on/off: IO1 (SID_ON) switches the +5 V to J7 with a P-MOSFET (AO3401A, 60 mOhm
at -4.5 V: ~30 mV at the SID board's 0.5 A). Muted with AMP_EN, the SID board still draws
~0.25 A (the SID, its 12 V boost); off, nothing.
- SID_ON high -> Q1 (2N7002) pulls Q2's gate down through R8 10k against R9 100k:
  Vgs = -4.5 V, on. R7 4.7k holds SID_ON low after power-up: the SID board stays off until
  the firmware switches it on (as the tube board). C17 100 nF gate-source with R8: the
  turn-on takes ~1 ms, so the SID board's input caps don't pull the +5 V down.
- JP2, a solder jumper across Q2: closed, the SID board is always powered (bring-up, or
  without the firmware for it).
- Only for the SID board's JP4 on 1-2 (its J2); on its own USB-C the switch has no effect.
- Firmware order: on: SID_ON high, wait ~20 ms, then start the SID bus (PHI2, the 595s'
  OE#). Off: AMP_EN low, stop PHI2, OE# high (the 595 outputs float, the board's pull-downs
  hold them low), then SID_ON low. Never drive the 595 outputs into an unpowered SID.

Volume: PT2259-S (Princeton, 2-channel volume controller, I2C, 0 to -79 dB in 1 dB steps,
mute; $1.18 at LCSC, the DS1882 was $5.51 with 4 in stock) replaces the SID board's RV1, so the
SID board doesn't change: leave RV1 out and solder a 1x3 pin header into its holes; a 3-wire
cable (twisted) goes to J5, pin for pin (1 AUDIO, 2 VOL = where the wiper was, 3 GND). The SID
tunes set the SID's own master volume ($D418) themselves, so this is the only volume the clock
controls. Left channel only; RIN to GND through C10, ROUT open.
- Supply (datasheet): 4-9 V, ~2.5 mA. From the unswitched +5 V through the datasheet's RC
  filter (R11 100 ohm, C11 100 uF, C13 100 nF): the +5 V also feeds the SID board's boost and
  speaker amplifier. 0.25 V drop: ~4.75 V at VDD.
- Single supply, so the inputs and outputs sit at VDD/2: the audio is capacitor-coupled, as in
  the datasheet's application circuit. AUDIO (0 V DC, the SID board's C20 and R11) -> C8 10 uF
  -> R10 2k (the datasheet's ESD resistor on the input) -> LIN; LOUT -> C9 10 uF -> VOL (the
  SID board's R13 47k to the PAM8302: 0.3 Hz with C9).
- Level: with VDD ~4.75 V an input swing of about 3 V peak-to-peak fits (Vomax is 2.3 Vrms at
  9 V). Measure the SID board's AUDIO at full volume before relying on it; if it clips, make
  R10 larger (a divider with the PT2259's input resistance).
- No zero-crossing detection (the DS1882 had it): a volume step while sound plays can click
  a little; steps of 1 dB keep it small. Power-up: C9 charges to VDD/2 through the SID board's
  47k: keep the amplifier off (AMP_EN low) for the first second.
- I2C: VIH 3.5 V, so it sits on the 5 V side of the level shifter: Q3 (SDA) and Q4 (SCL), a
  BSS138 each (gate +3V3, source on the 3.3 V bus, drain on the 5 V side with R4/R5 4.7k to +5V).
  Max clock 100 kHz: the whole bus runs at 100 kHz. Two BSS138 instead of a PCA9306: a JLC
  "preferred" part, no loading fee ($3.07) and $0.05 instead of $0.72. BSS138, not the 2N7002 of
  Q1: its threshold can be 2.5 V, too close to the 3.3 V on the gate.
- The price for it: with +3V3 on but the +5 V off (the Pico on USB alone, or J6 unplugged), the
  MOSFETs pull the 3.3 V bus down through R4/R5 to the dead +5 V, so the whole I2C bus is out,
  not only the 5 V side. In the clock both supplies come from the same +5 V.
- J8, J11, J12 (the same) bring the 5 V side out for extensions: GND, +5V (straight from J6, not
  switched), SDA5, SCL5 (with R4/R5's 4.7k to +5V). 5 V parts go there without a level shifter
  of their own; 3.3 V parts on J2, J9, J10. Current for extensions: what the power board's
  fuse leaves (with the 0.2 board's eFuse at ~2 A: ~0.7 A at the clock's peak).
- J6 (JST XH 2-pin) brings +5 V and GND from the underside of the power board's J2 (pins 1
  and 2; the SID board takes its +5 V from the same pins); the circle generator's cable stays
  as it is, so the clock's main current doesn't pass this board. J7 passes the +5 V (switched
  by Q2) on to the SID board's J2 (its JP4 on 1-2), so the power board needs only one tap for
  both boards: up to ~0.5 A through J6 pin 1 and J7, on wide copper. The 6581 needs VCC >=
  4.75 V: two more JST contacts and the wires drop ~30-50 mV at 0.5 A with 0.5 mm2 wire.
- Firmware: wait 200 ms after power-on, send 0xF0 (clear register), then the volume. A volume
  is always two bytes in one transfer: the 10 dB code (0xE0 | tens) and the 1 dB code
  (0xD0 | units), both channels; mute 0x77, unmute 0x74.
"""
from parts import *

TITLE = "Arcade scope clock I/O board"
REV = "0.1"
PAPER = "A3"
COMMENTS = ["On the controller's I2C: tube board and SID board on/off, speaker volume",
            "Values and decisions: hardware/io-board/tools/design.py"]

POWER_NETS = {"GND", "+3V3", "+5V"}

FP_HDR4 = "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"
FP_HDR5 = "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical"
FP_JST2 = "Connector_JST:JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical"
FP_MSOP8 = "Package_SO:MSOP-8_3x3mm_P0.65mm"
FP_SJ2 = "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm"

GROUPS = [
    ("I2C from the controller's J3, and on to three breakouts", 4, 6, 40, 50),
    ("PCA9536: SID board on/off (Q2), spare I/O", 42, 6, 114, 50),
    ("Tube board on/off: its +15 V through Q5", 118, 6, 158, 50),
    ("I2C at 5 V and +5 V for extensions: the level shifter's 5 V side", 4, 52, 40, 76),
    ("Volume: PT2259 in place of the SID board's RV1; +5 V in, I2C 3.3 <-> 5 V", 2, 80, 76, 108),
]
NOTES = [("No pull-ups here: the controller's 4.7k are the bus's", 6, 48),
         ("TUBE_ON low after power-up: tube board off. JP1 closed: always on", 120, 48)]

# ================================================================ I2C in and out
part("J1", "Connector_Generic:Conn_01x04", "I2C from controller J3", FP_HDR4, 12, 16,
     {"1": "GND", "2": "+3V3", "3": "SDA", "4": "SCL"})
for ref, what, y in (("J2", "RTC", 28), ("J9", "light", 36), ("J10", "temperature", 44)):
    part(ref, "Connector_Generic:Conn_01x04", f"I2C on ({what} breakout)", FP_HDR4, 12, y,
         {"1": "GND", "2": "+3V3", "3": "SDA", "4": "SCL"})
C("C1", "10uF", 30, 16, "+3V3", fp=FP_C0805)

# ================================================================ I/O expander, tube board switch
part("U1", "ScopeClock:PCA9536", "PCA9536", FP_MSOP8, 56, 20, {
    "7": "SDA", "6": "SCL", "1": "TUBE_ON", "2": "SID_ON", "3": "IO2", "5": "IO3",
    "8": "+3V3", "4": "GND"})
C("C2", "100nF", 56, 10, "+3V3")
R("R1", "4.7k", 70, 26, "TUBE_ON", "GND")
part("Q6", "Transistor_FET:2N7002", "2N7002", "Package_TO_SOT_SMD:SOT-23", 126, 34,
     {"1": "TUBE_ON", "2": "GND", "3": "TUBE_GN"})
R("R2", "100k", 134, 34, "TUBE_G", "TUBE_GN")
R("R3", "100k", 126, 18, "TUBE_IN", "TUBE_G")
C("C3", "1uF", 134, 18, "TUBE_IN", "TUBE_G")                    # off while the 15 V arrives
C("C4", "10nF", 142, 34, "TUBE_OUT", "TUBE_G")                  # slope at turn-on
part("Q5", "Transistor_FET:AO3401A", "AO3401A", "Package_TO_SOT_SMD:SOT-23", 144, 18,
     {"1": "TUBE_G", "2": "TUBE_IN", "3": "TUBE_OUT"})
part("J3", "Connector_Generic:Conn_01x02", "To tube board J5 (15 V)", FP_JST2, 154, 28,
     {"1": "TUBE_IN", "2": "TUBE_OUT"})
part("JP1", "Jumper:SolderJumper_2_Open", "Tube always on", FP_SJ2, 150, 40,
     {"1": "TUBE_IN", "2": "TUBE_OUT"})
part("J4", "Connector_Generic:Conn_01x04", "Spare I/O", FP_HDR4, 64, 40,
     {"1": "+3V3", "2": "IO2", "3": "IO3", "4": "GND"})

# volume: PT2259 in place of the SID board's RV1, its supply filter and coupling caps
part("J5", "Connector_Generic:Conn_01x03", "To SID board RV1 (1 AUDIO 2 VOL 3 GND)",
     "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical", 4, 86,
     {"1": "AUDIO", "2": "VOL", "3": "GND"})
part("U5", "ScopeClock:PT2259", "PT2259-S", FP_SOIC8, 36, 90, {
    "1": "LIN", "8": "RIN", "4": "SDA5", "5": "SCL5",
    "2": "LOUT", "7": None, "6": "VDD_VOL", "3": "GND"})
C("C8", "10uF", 18, 86, "AUDIO", "AUDIO_C", fp=FP_C0805)       # input coupling
R("R10", "2k", 24, 86, "AUDIO_C", "LIN")                       # the datasheet's input resistor
C("C9", "10uF", 50, 86, "LOUT", "VOL", fp=FP_C0805)            # output coupling
C("C10", "100nF", 24, 94, "RIN")                               # right channel unused
R("R11", "100", 58, 84, "+5V", "VDD_VOL")                      # supply filter (datasheet)
C("C11", "100uF", 64, 90, "VDD_VOL", fp=FP_C1206)
C("C13", "100nF", 68, 90, "VDD_VOL")
# I2C 3.3 <-> 5 V: gate +3V3, source 3.3 V side, drain 5 V side
part("Q3", "Transistor_FET:BSS138", "BSS138", "Package_TO_SOT_SMD:SOT-23", 10, 100,
     {"1": "+3V3", "2": "SDA", "3": "SDA5"})
part("Q4", "Transistor_FET:BSS138", "BSS138", "Package_TO_SOT_SMD:SOT-23", 20, 100,
     {"1": "+3V3", "2": "SCL", "3": "SCL5"})
R("R4", "4.7k", 26, 98, "+5V", "SDA5")
R("R5", "4.7k", 30, 98, "+5V", "SCL5")
# I2C 5 V for extensions: three headers, all the same
for ref, x in (("J8", 8), ("J11", 20), ("J12", 32)):
    part(ref, "Connector_Generic:Conn_01x04", "I2C 5 V and +5 V for extensions", FP_HDR4, x, 62,
         {"1": "GND", "2": "+5V", "3": "SDA5", "4": "SCL5"})
part("J6", "Connector_Generic:Conn_01x02", "+5 V from the power board", FP_JST2, 60, 98,
     {"1": "+5V", "2": "GND"})
C("C16", "10uF", 66, 98, "+5V", fp=FP_C0805)
part("J7", "Connector_Generic:Conn_01x02", "+5 V on to the SID board's J2", FP_JST2, 72, 98,
     {"1": "+5V_SID", "2": "GND"})
# SID board's +5 V on/off (PCA9536 IO1)
R("R7", "4.7k", 70, 34, "SID_ON", "GND")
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
    ('100nF', FP_C0603): ('C14663', 'CC0603KRX7R9BB104'),
    ('1uF', FP_C0603): ('C15849', 'CL10A105KB8NNNC'),      # 50 V
    ('10nF', FP_C0603): ('C57112', '0603B103K500NT'),      # 50 V
    ('10uF', FP_C0805): ('C15850', 'CL21A106KAYNNNE'),
    ('10k', FP_R0603): ('C25804', '0603WAF1002T5E'),
    ('4.7k', FP_R0603): ('C23162', '0603WAF4701T5E'),
    ('2k', FP_R0603): ('C22975', '0603WAF2001T5E'),
    ('100', FP_R0603): ('C22775', '0603WAF1000T5E'),
    ('100uF', FP_C1206): ('C15008', 'CL31A107MQHNNNE'),
}
BY_REF = {
    'U1': ('C2649389', 'PCA9536DGKR'),
    'U5': ('C83945', 'PT2259-S'),
    'J6': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J7': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J8': ('', '2.54 mm pin header 1x04 (only if used)'),
    'J11': ('', '2.54 mm pin header 1x04 (only if used)'),
    'J12': ('', '2.54 mm pin header 1x04 (only if used)'),
    'J5': ('', '2.54 mm pin header 1x03'),
    'J1': ('', '2.54 mm pin header 1x04'),
    'J2': ('', '2.54 mm pin header 1x04'),
    'J9': ('', '2.54 mm pin header 1x04'),
    'J10': ('', '2.54 mm pin header 1x04'),
    'J3': ('', 'JST B2B-XH-A (LCSC C158012)'),
    'J4': ('', '2.54 mm pin header 1x04 (only if used)'),
    'Q1': ('C8545', '2N7002'),
    'Q2': ('C15127', 'AO3401A'),
    'Q5': ('C15127', 'AO3401A'),
    'Q6': ('C8545', '2N7002'),
    'Q3': ('C7420339', 'BSS138'),        # preferred: no loading fee (2026-12-23)
    'Q4': ('C7420339', 'BSS138'),
}
finish(jlc=JLC, by_ref=BY_REF, not_in_bom={"JP1", "JP2"})

# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (1, "Dupont cable, 4 wires, female-female, ~30 cm", "", "Controller J3 to J1"),
    (1, "JST XH housing, 2-pin", "JST XHP-2", "J3 to the tube board's J5"),
    (2, "JST XH crimp contact", "JST SXH-001T-P0.6", "J3's cable"),
    (1, "Dupont housing 2-pin with 2 contacts", "", "On the tube board's J5, instead of its jumper"),
    ("~40 cm", "Stranded wire, 0.25 mm², two colours", "", "J3 to the tube board's J5 (15 V, 0.5 A), pin for pin: 1 IN, 2 OUT"),
    (4, "M3 nylon standoff and screws", "", "Mounting"),
    (3, "Dupont cable, 4 wires, female-female", "", "J2, J9, J10 to the RTC, light and temperature breakouts"),
    (1, "RTC breakout, DS3231 (ZS-042 or similar)", "with a CR2032: remove its charging resistor or diode", "J2"),
    (1, "Light sensor breakout, BH1750 or VEML7700", "", "J9; behind a small window in the case"),
    (1, "Temperature breakout, AHT20, SHT31 or BME280", "an SHT31 on 0x45 (its ADDR pad): 0x44 is the PT2259", "J10; inside the case"),
    (1, "2.54 mm pin header 1x03", "", "In the SID board's RV1 holes, instead of the trimmer"),
    (1, "Dupont cable, 3 wires, female-female, twisted, ~30 cm", "", "SID board RV1 to J5"),
    (1, "JST XH housing, 2-pin, 2 contacts", "JST XHP-2", "J6's cable"),
    ("~30 cm", "Stranded wire, 0.5 mm², red and black", "",
     "+5 V, GND from the underside of the power board's J2 (pins 1, 2) to J6"),
    (1, "JST XH housing, 2-pin, 2 contacts", "JST XHP-2", "J7 to the SID board's J2"),
    ("~30 cm", "Stranded wire, 0.5 mm², red and black", "", "J7 to the SID board's J2 (+5 V, GND)"),
]
