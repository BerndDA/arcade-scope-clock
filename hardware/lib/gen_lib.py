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
                    "USB-C PD source. Single-resistor setting: DRV and CFG1-3 tied, Rset to GND "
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
        name="ISO_DCDC_SIP4",
        ref="PS",
        footprint="Converter_DCDC:Converter_DCDC_Murata_MEE3SxxxxSC_THT",
        datasheet="https://www.murata.com/products/productdata/8807029325854/kdc-mee3.pdf",
        description="Isolated DC-DC converter module, SIP-4 (Murata MEE3S / MEE1S pinout): "
                    "1 -Vin, 2 +Vin, 3 -Vout, 4 +Vout. Keep a board slot between pins 2 and 3",
        width=10,
        left=[("2", "+VIN", "power_in"), None, ("1", "-VIN", "power_in")],
        right=[("4", "+VOUT", "power_out"), None, ("3", "-VOUT", "power_out")],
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
