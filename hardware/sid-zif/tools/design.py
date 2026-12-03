"""The SID sound board with a ZIF socket: the same circuit as hardware/sid/ (its tools/design.py
is loaded unchanged), only U1's footprint and the board's name differ.

U1 is a 3M Textool 228-1277-00-0602J, a 28-pin zero insertion force socket for 600 mil
DIPs: lift the lever, drop the SID in, lower the lever. Swapping a 6581 for an 8580 (or a
replacement chip) then bends no pins and wears no socket. Its body is 25 x 64 mm (the
lever's cam adds 23 mm past pin 1), so this board is 80 x 72 mm instead of 80 x 64.
Placement: tools/placement.py. Everything else, values and reasons: ../../sid/tools/design.py.
"""
import os

_SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "sid", "tools", "design.py")
exec(compile(open(_SRC).read(), _SRC, "exec"))

FP_ZIF28 = "Socket:DIP_Socket-28_W11.9mm_W12.7mm_W15.24mm_W17.78mm_W18.5mm_3M_228-1277-00-0602J"
_U1 = next(p for p in PARTS if p["ref"] == "U1")
_U1["footprint"] = FP_ZIF28
_U1["mpn"] = "3M 228-1277-00-0602J (ZIF socket); the SID goes in it"

TITLE = "Arcade scope clock SID sound board (ZIF)"
COMMENTS = ["MOS 6581 / 8580 in a ZIF socket, on the controller's J4",
            "Circuit: hardware/sid/tools/design.py; ZIF variant: hardware/sid-zif/tools/design.py"]
ORDER_NOTES = dict(ORDER_NOTES, U1="ZIF socket 28-pin, 600 mil: 3M Textool 228-1277-00-0602J "
                   "(or Aries 28-6554-10 / a same-size clone: check the pin-1-to-lever distance, 23 mm max)")
