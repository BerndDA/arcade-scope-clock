"""Helpers for a board's tools/design.py: the part list and common footprints.

    from parts import *          # PARTS, G, part, R, C, L, TP, FP_* ...

    part("U1", "Amplifier_Operational:OPA2140", "OPA2140", FP_SOIC8, 40, 30,
         {"1": "BP_SIN", "2": "BP_SIN_N", ...}, lcsc="C...")
    R("R1", "10k", 30, 30, "BP_IN", "BP_SIN_N")
    ...
    finish(jlc=JLC, not_in_bom={"TP1"})   # at the end of design.py

Sheet positions are in grid units (G = 2.54 mm); part() stores them in mm.
A pin net of None means "unconnected" (no-connect flag); nc_rest=True marks every pin
that isn't listed as unconnected.
"""
G = 2.54

FP_R0603 = "Resistor_SMD:R_0603_1608Metric"
FP_R0805 = "Resistor_SMD:R_0805_2012Metric"
FP_C0603 = "Capacitor_SMD:C_0603_1608Metric"
FP_C0805 = "Capacitor_SMD:C_0805_2012Metric"
FP_C1206 = "Capacitor_SMD:C_1206_3216Metric"
FP_L0603 = "Inductor_SMD:L_0603_1608Metric"
FP_LED = "LED_SMD:LED_0603_1608Metric"
FP_SOIC8 = "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm"
FP_SOIC14 = "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
FP_SOIC16 = "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm"
FP_TSSOP20 = "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm"
FP_TP = "TestPoint:TestPoint_Pad_D1.5mm"
FP_TRIM = "Potentiometer_THT:Potentiometer_Bourns_3296W_Vertical"

PARTS = []


def part(ref, lib_id, value, footprint, x, y, nets, dnp=False, lcsc="", mpn="", nc_rest=False, rot=0,
         units=None):
    """units: {unit: (x, y, rot)} for the other units of a multi-unit symbol (op-amp B,
    power unit ...); (x, y, rot) is unit 1. Every unit with pins must be placed."""
    PARTS.append(dict(ref=ref, lib_id=lib_id, value=value, footprint=footprint,
                      x=x * G, y=y * G, nets=nets, dnp=dnp, lcsc=lcsc, mpn=mpn,
                      nc_rest=nc_rest, rot=rot, in_bom=True,
                      units={u: (ux * G, uy * G, ur) for u, (ux, uy, ur) in (units or {}).items()}))


def R(ref, value, x, y, top, bottom, fp=FP_R0603, **kw):
    part(ref, "Device:R", value, fp, x, y, {"1": top, "2": bottom}, **kw)


def C(ref, value, x, y, top, bottom="GND", fp=FP_C0603, **kw):
    part(ref, "Device:C", value, fp, x, y, {"1": top, "2": bottom}, **kw)


def L(ref, value, x, y, top, bottom, fp=FP_L0603, **kw):
    part(ref, "Device:L", value, fp, x, y, {"1": top, "2": bottom}, **kw)


def TP(ref, net, x, y, fp=FP_TP, value=None):
    part(ref, "Connector:TestPoint", value or net, fp, x, y, {"1": net})


def finish(jlc=None, not_in_bom=(), by_ref=None):
    """Fill in LCSC/MPN and mark BOM exclusions.

    jlc: {(value, footprint): (lcsc, mpn)} for passives; by_ref: {ref: (lcsc, mpn)} for
    the other parts (overrides anything given in part()). A part with no LCSC number is
    left for hand assembly (export_fab.py lists it). Test pads are never in the BOM.
    Note the date the numbers were checked: stock and basic/extended status change.
    """
    for p in PARTS:
        if by_ref and p["ref"] in by_ref:
            p["lcsc"], p["mpn"] = by_ref[p["ref"]]
        if jlc and not p["lcsc"] and (p["value"], p["footprint"]) in jlc:
            p["lcsc"], mpn = jlc[(p["value"], p["footprint"])]
            p["mpn"] = p["mpn"] or mpn
        p["in_bom"] = p["ref"] not in not_in_bom and not p["ref"].startswith("TP")
    refs = [p["ref"] for p in PARTS]
    dupes = sorted({r for r in refs if refs.count(r) > 1})
    if dupes:
        raise SystemExit(f"duplicate references: {dupes}")
