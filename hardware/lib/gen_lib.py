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
        name="AD5415",
        ref="U",
        footprint="Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm",
        datasheet="docs/datasheets/AD5415.pdf",
        description="Dual 12-bit multiplying DAC, current output, SPI, VREF +-10 V (Analog Devices AD5415, TSSOP-24)",
        width=11,
        left=[("14", "~{SYNC}", "input"), ("11", "SCLK", "input"), ("12", "SDIN", "input"),
              ("13", "SDO", "output"), ("10", "~{LDAC}", "input"), ("15", "~{CLR}", "input"),
              None, ("16", "VDD", "power_in"), ("9", "GND", "power_in")],
        right=[("8", "VREFA", "input"), ("1", "IOUT1A", "output"), ("2", "IOUT2A", "passive"),
               ("3", "RFBA", "passive"), ("4", "R1A", "passive"), ("5", "R2A", "passive"),
               ("6", "R2_3A", "passive"), ("7", "R3A", "passive"), None,
               ("17", "VREFB", "input"), ("24", "IOUT1B", "output"), ("23", "IOUT2B", "passive"),
               ("22", "RFBB", "passive"), ("21", "R1B", "passive"), ("20", "R2B", "passive"),
               ("19", "R2_3B", "passive"), ("18", "R3B", "passive")],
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
