#!/usr/bin/env python3
"""Generate ScopeClock.kicad_sym: project symbols KiCad's libraries don't have.

    python3 hardware/lib/gen_lib.py

Each symbol is a box with pins on the left and right, from the data below (pin numbers
and names from the datasheets in docs/datasheets/). Regenerating overwrites the file:
edit this script, not the .kicad_sym.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import sexp  # noqa: E402
from sexp import Q  # noqa: E402

G = 2.54
FONT = ["effects", ["font", ["size", 1.27, 1.27]]]

# (number, name, type); None leaves a one-pin gap
SYMBOLS = [
    dict(
        name="CH224D",
        ref="U",
        footprint="Package_DFN_QFN:QFN-20-1EP_3x3mm_P0.4mm_EP1.65x1.65mm",
        datasheet="https://www.wch-ic.com/downloads/CH224DS1_PDF.html",
        description="USB PD 3.0 sink controller (WCH CH224D, QFN-20 3x3): requests 5-20 V from a "
                    "USB-C PD source. Single-resistor setting: DRV and CFG1 tied, CFG2-3 open, Rset to GND "
                    "(6.8k 9 V, 24k 12 V, 56k 15 V, open 20 V). VBUS max 24 V",
        width=12,
        left=[("2", "VBUS", "power_in"), None, ("11", "CC1", "bidirectional"), ("10", "CC2", "bidirectional"),
              ("8", "DP", "bidirectional"), ("9", "DM", "bidirectional"), None,
              ("1", "DRV", "output"), ("19", "CFG1", "input"), ("13", "CFG2", "input"), ("12", "CFG3", "input")],
        right=[("7", "VDD", "power_out"), None, ("5", "GATE", "output"), ("6", "NMOS#", "input"),
               ("14", "ISP", "input"), ("15", "ISN", "input"), None,
               ("3", "NC", "no_connect"), ("4", "NC", "no_connect"), ("16", "NC", "no_connect"),
               ("17", "NC", "no_connect"), ("18", "NC", "no_connect"), ("20", "NC", "no_connect"),
               None, ("21", "GND", "power_in")],
    ),
    dict(
        name="ISO_DCDC_SIP6",
        ref="PS",
        footprint="ScopeClock:Converter_DCDC_EVISUN_B_S-3WR2_SIP",
        datasheet="https://www.lcsc.com/datasheet/C22388247.pdf",
        description="Isolated 3 W DC-DC module, SIP 19.65 mm (EVISUN / Mornsun B_S-3WR2 pinout): "
                    "1 +Vin, 2 GND, 4 0V, 6 +Vo; pins 3 and 5 absent. Keep a board slot between pins 2 and 4",
        width=10,
        left=[("1", "+VIN", "power_in"), None, ("2", "GND", "power_in")],
        right=[("6", "+VO", "power_out"), None, ("4", "0V", "power_out")],
    ),
    dict(
        name="ISO_DCDC_MGJ6_SIP",
        ref="PS",
        footprint="ScopeClock:Converter_DCDC_Murata_MGJ6DxxxxxxSC_THT",
        datasheet="https://pim.murata.com/asset/pim4/isolatedGateDrivePower/KDC_MGJ6SCDC_PDF_ISOLATEDGATEDRIVEPOWER",
        description="Isolated 6 W DC-DC module, SIP (Murata MGJ6DxxxxxxSC): 3000 V DC across the barrier continuously "
                    "(as functional isolation), 5.7 kVDC (1 min), 8 mm creepage. Outputs in series, 15 V + 5 V (+ 5 V); pins 4-6: which "
                    "are connected depends on the type, xx1505 pin 4 NC, xx1510 pin 5 NC, xx2005 pin 6 NC",
        width=12,
        left=[("2", "+VIN", "power_in"), None, ("1", "DIS/SYNC", "input"), None, ("7", "-VIN", "power_in"), ("8", "-VIN", "passive")],
        right=[("3", "15V", "power_out"), ("6", "15V_RTN/5VA", "passive"), ("5", "5VA_RTN/5VB", "power_out"),
               ("4", "5VB_RTN", "passive")],
    ),
    dict(
        name="ISO7710DW",
        ref="U",
        footprint="Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm",
        datasheet="https://www.ti.com/lit/ds/symlink/iso7710.pdf",
        description="Digital isolator, 1 channel, SOIC-16 wide (TI ISO7710DWR): VIOWM 1500 V rms / 2121 V DC, 8 mm "
                    "creepage. The output is high when side 1 has no power or IN is open. NC pins: tie them to "
                    "their side's ground (keeps HV rules simple)",
        width=12,
        left=[("3", "VCC1", "power_in"), None, ("4", "IN", "input"), None, ("2", "NC", "passive"), ("5", "NC", "passive"),
              ("6", "NC", "passive"), ("8", "NC", "passive"), None, ("1", "GND1", "power_in"), ("7", "GND1", "passive")],
        right=[("14", "VCC2", "power_in"), None, ("13", "OUT", "output"), None, ("10", "NC", "passive"), ("11", "NC", "passive"),
               ("12", "NC", "passive"), ("15", "NC", "passive"), None, ("16", "GND2", "power_in"), ("9", "GND2", "passive")],
    ),
    dict(
        name="ISO1640DW",
        ref="U",
        footprint="Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm",
        datasheet="https://www.ti.com/lit/ds/symlink/iso1640.pdf",
        description="Isolated I2C buffer, SOIC-16 wide (TI ISO1640DWR): VIORM 2121 V peak, 8 mm "
                    "creepage. VCC1 3.0-5.5 V, VCC2 2.25-5.5 V. Side 1 drives low only to "
                    "0.57-0.71 V and needs others below 0.48 V; pull-ups on both sides. NC pins: no connection inside; "
                    "tie them to their side's ground (keeps HV rules simple)",
        width=12,
        left=[("3", "VCC1", "power_in"), None, ("5", "SDA1", "bidirectional"),
              ("6", "SCL1", "bidirectional"), None, ("2", "NC", "passive"), ("4", "NC", "passive"),
              ("8", "NC", "passive"), None, ("1", "GND1", "power_in"), ("7", "GND1", "passive")],
        right=[("14", "VCC2", "power_in"), None, ("12", "SDA2", "bidirectional"),
               ("11", "SCL2", "bidirectional"), None, ("10", "NC", "passive"), ("13", "NC", "passive"),
               ("15", "NC", "passive"), None, ("16", "GND2", "power_in"), ("9", "GND2", "passive")],
    ),
    dict(
        name="DAC8812",
        ref="U",
        footprint="Package_SO:TSSOP-16_4.4x5mm_P0.65mm",
        datasheet="https://www.ti.com/lit/ds/symlink/dac8812.pdf",
        description="Dual 16-bit multiplying DAC, current output, SPI (18-bit words: A1 A0 D15..D0), "
                    "VREF +-15 V, 10 MHz reference bandwidth (TI DAC8812, TSSOP-16)",
        width=11,
        left=[("11", "~{CS}", "input"), ("16", "CLK", "input"), ("9", "SDI", "input"),
              ("15", "~{LDAC}", "input"), ("10", "~{RS}", "input"), ("14", "MSB", "input"),
              None, ("13", "VDD", "power_in"), ("12", "DGND", "power_in")],
        right=[("2", "VREFA", "input"), ("3", "IOUTA", "output"), ("1", "RFBA", "passive"),
               ("4", "AGNDA", "power_in"), None,
               ("7", "VREFB", "input"), ("6", "IOUTB", "output"), ("8", "RFBB", "passive"),
               ("5", "AGNDB", "power_in")],
    ),
    dict(
        name="DG409",
        ref="U",
        footprint="Package_SO:SOIC-16_3.9x9.9mm_P1.27mm",
        datasheet="https://www.vishay.com/docs/70062/dg408.pdf",
        description="Dual 4-channel analog multiplexer, +-5 to +-20 V (Vishay DG409, SOIC-16). "
                    "A1 A0 = 00..11 selects S1..S4 when EN = 1",
        width=8,
        left=[("4", "S1a", "passive"), ("5", "S2a", "passive"), ("6", "S3a", "passive"),
              ("7", "S4a", "passive"), None,
              ("13", "S1b", "passive"), ("12", "S2b", "passive"), ("11", "S3b", "passive"),
              ("10", "S4b", "passive"), None,
              ("1", "A0", "input"), ("16", "A1", "input"), ("2", "EN", "input")],
        right=[("14", "V+", "power_in"), None, ("8", "Da", "passive"), None, None, None,
               ("9", "Db", "passive"), None, None, None, ("15", "GND", "power_in"),
               None, ("3", "V-", "power_in")],
    ),
    dict(
        name="SID_6581",
        ref="U",
        footprint="Package_DIP:DIP-28_W15.24mm_Socket",
        datasheet="http://www.6502.org/documents/datasheets/mos/mos_6581_sid.pdf",
        description="MOS 6581 / 8580 Sound Interface Device (C64 SID), DIP-28. Inputs TTL level "
                    "(VIH 2 V). VDD 12 V (6581) or 9 V (8580), VCC 5 V. AUDIO OUT is an open source "
                    "follower at ~6 V DC: 1k to GND, AC-coupled. Filter caps between CAP1A/B and "
                    "CAP2A/B: 470 pF (6581) or 22 nF (8580)",
        width=12,
        left=[("5", "~{RES}", "input"), ("6", "PHI2", "input"), ("7", "R/~{W}", "input"),
              ("8", "~{CS}", "input"), None,
              ("9", "A0", "input"), ("10", "A1", "input"), ("11", "A2", "input"),
              ("12", "A3", "input"), ("13", "A4", "input"), None,
              ("15", "D0", "bidirectional"), ("16", "D1", "bidirectional"),
              ("17", "D2", "bidirectional"), ("18", "D3", "bidirectional"),
              ("19", "D4", "bidirectional"), ("20", "D5", "bidirectional"),
              ("21", "D6", "bidirectional"), ("22", "D7", "bidirectional")],
        right=[("28", "VDD", "power_in"), ("25", "VCC", "power_in"), None,
               ("1", "CAP1A", "passive"), ("2", "CAP1B", "passive"),
               ("3", "CAP2A", "passive"), ("4", "CAP2B", "passive"), None,
               ("26", "EXT_IN", "passive"), ("27", "AUDIO_OUT", "output"), None,
               ("24", "POTX", "passive"), ("23", "POTY", "passive"),
               None, None, None, None, None, ("14", "GND", "power_in")],
    ),
    dict(
        name="PCA9536",
        ref="U",
        footprint="Package_SO:MSOP-8_3x3mm_P0.65mm",
        datasheet="https://www.ti.com/lit/ds/symlink/pca9536.pdf",
        description="4-bit I2C I/O expander, address 0x41, push-pull outputs; the pins are inputs "
                    "after power-up (TI PCA9536DGKR, VSSOP-8)",
        width=10,
        left=[("7", "SDA", "bidirectional"), ("6", "SCL", "input")],
        right=[("1", "IO0", "bidirectional"), ("2", "IO1", "bidirectional"),
               ("3", "IO2", "bidirectional"), ("5", "IO3", "bidirectional"), None,
               ("8", "VCC", "power_in"), ("4", "GND", "power_in")],
    ),
    dict(
        name="PHOTOMOS_1A",
        ref="K",
        footprint="Package_DIP:SMDIP-4_W9.53mm",
        datasheet="https://toshiba.semicon-storage.com/info/TLP241A_datasheet_en.pdf",
        description="Photo relay, one normally open MOSFET contact (AC/DC), DIP-4: 1 LED anode, "
                    "2 LED cathode, 3 and 4 the contact (Toshiba TLP241A: 40 V, 2 A, 0.15 ohm)",
        width=10,
        left=[("1", "A", "passive"), None, ("2", "K", "passive")],
        right=[("4", "D", "passive"), None, ("3", "D", "passive")],
    ),
    dict(
        name="DS1882",
        ref="U",
        footprint="Package_SO:SOIC-16_3.9x9.9mm_P1.27mm",
        datasheet="https://www.analog.com/media/en/technical-documentation/data-sheets/DS1882.pdf",
        description="Dual audio log potentiometer, I2C (0101 A2 A1 A0), 45k, 63 x 1 dB steps + mute, "
                    "zero-crossing detection, NV or volatile. VDD 4.5-5.5 V (logic, VIH 0.8 VDD), "
                    "VCC 4.5-7 V, V- -4.5 to -7 V; H/W/L within V-..VCC. VDD never above VCC "
                    "(Maxim DS1882Z, SO-16)",
        width=12,
        left=[("13", "SDA", "bidirectional"), ("14", "SCL", "input"), ("12", "~{CE}", "input"), None,
              ("5", "A0", "input"), ("3", "A1", "input"), ("2", "A2", "input")],
        right=[("8", "H0", "passive"), ("6", "W0", "passive"), ("7", "L0", "passive"), None,
               ("10", "H1", "passive"), ("11", "W1", "passive"), ("9", "L1", "passive"), None,
               ("16", "VDD", "power_in"), ("15", "VCC", "power_in"), ("4", "V-", "power_in"),
               ("1", "GND", "power_in")],
    ),
    dict(
        name="PCA9306",
        ref="U",
        footprint="Package_SO:VSSOP-8_2.3x2mm_P0.5mm",
        datasheet="https://www.ti.com/lit/ds/symlink/pca9306.pdf",
        description="Dual bidirectional I2C level translator (TI PCA9306, DCU VSSOP-8): VREF1 = the "
                    "low side's supply, EN and VREF2 tied, 200k to the high side's supply",
        width=10,
        left=[("2", "VREF1", "passive"), ("3", "SCL1", "bidirectional"), ("4", "SDA1", "bidirectional"),
              None, ("1", "GND", "power_in")],
        right=[("7", "VREF2", "passive"), ("8", "EN", "input"), ("6", "SCL2", "bidirectional"),
               ("5", "SDA2", "bidirectional")],
    ),
    dict(
        name="PT2259",
        ref="U",
        footprint="Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
        datasheet="https://www.princeton.com.tw",
        description="2-channel volume controller, I2C (address 0x44, max 100 kHz, VIH 3.5 V), "
                    "0 to -79 dB in 1 dB steps, mute; 4-9 V single supply, inputs and outputs "
                    "biased at VDD/2: capacitor-coupled (Princeton PT2259-S, SOP-8)",
        width=10,
        left=[("1", "LIN", "input"), ("8", "RIN", "input"), None,
              ("4", "SDA", "bidirectional"), ("5", "SCL", "input")],
        right=[("2", "LOUT", "output"), ("7", "ROUT", "output"), None,
               ("6", "VDD", "power_in"), ("3", "VSS", "power_in")],
    ),
]


def symbol(d):
    n = max(len(d["left"]), len(d["right"]))
    w = d["width"] * G / 2
    top = (n - 1) * G / 2 + G
    bottom = -top
    out = ["symbol", Q(d["name"]), ["pin_names", ["offset", 1.016]],
           ["exclude_from_sim", "no"], ["in_bom", "yes"], ["on_board", "yes"]]
    props = [("Reference", d["ref"], (-w, top + 1.27), False),
             ("Value", d["name"], (-w, bottom - 1.27), False),
             ("Footprint", d["footprint"], (0, 0), True),
             ("Datasheet", d["datasheet"], (0, 0), True),
             ("Description", d["description"], (0, 0), True)]
    for k, v, (x, y), hide in props:
        eff = ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left"]] + ([["hide", "yes"]] if hide else [])
        out.append(["property", Q(k), Q(v), ["at", round(x, 3), round(y, 3), 0], eff])
    out.append(["symbol", Q(d["name"] + "_0_1"),
                ["rectangle", ["start", -w, top], ["end", w, bottom],
                 ["stroke", ["width", 0.254], ["type", "default"]], ["fill", ["type", "background"]]]])
    pins = []
    for side, x, ang in (("left", -w - G, 0), ("right", w + G, 180)):
        for i, p in enumerate(d[side]):
            if p is None:
                continue
            num, name, typ = p
            y = round((n - 1) * G / 2 - i * G, 3)
            pins.append(["pin", typ, "line", ["at", round(x, 3), y, ang], ["length", G],
                         ["name", Q(name), FONT], ["number", Q(num), FONT]])
    out.append(["symbol", Q(d["name"] + "_1_1")] + pins)
    out.append(["embedded_fonts", "no"])
    return out


def main():
    lib = ["kicad_symbol_lib", ["version", 20241209], ["generator", Q("kicad_symbol_editor")],
           ["generator_version", Q("9.0")]] + [symbol(d) for d in SYMBOLS]
    path = os.path.join(HERE, "ScopeClock.kicad_sym")
    with open(path, "w") as f:
        f.write(sexp.dump(lib) + "\n")
    print(f"{len(SYMBOLS)} symbols -> {os.path.basename(path)}")


if __name__ == "__main__":
    main()
