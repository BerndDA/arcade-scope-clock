"""Board folder conventions shared by the scripts in hardware/tools.

Every board is a folder under hardware/ named after the board, e.g. hardware/controller:

    controller/controller.kicad_sch, .kicad_pcb, .kicad_pro   generated KiCad project
    controller/tools/design.py       the circuit as data (parts, pin -> net, sheet positions)
    controller/tools/placement.py    board outline, part placement and board options
    controller/fab/, autoroute/      outputs

The shared scripts take the board folder as their first argument; without one they use
the current directory (or its parent, when run from the board's tools/ folder):

    python3 hardware/tools/gen_schematic.py hardware/controller
    $KPY hardware/tools/gen_pcb.py hardware/controller

Board options are optional names in placement.py; opt() returns the default when one
is missing. The defaults suit a 2-layer JLCPCB board.
"""
import argparse
import os
import sys
import uuid as uuidlib

KICAD_APP = os.environ.get("KICAD_APP", "/Applications/KiCad/KiCad.app")
CLI = os.environ.get("KICAD_CLI", os.path.join(KICAD_APP, "Contents/MacOS/kicad-cli"))
KPY = os.path.join(KICAD_APP, "Contents/Frameworks/Python.framework/Versions/Current/bin/python3")
KICAD_SYM = os.path.join(KICAD_APP, "Contents/SharedSupport/symbols")
KICAD_FP = os.path.join(KICAD_APP, "Contents/SharedSupport/footprints")

TOOLS = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(TOOLS)
LIB = os.path.join(HW, "lib")         # project libraries: <name>.kicad_sym, <name>.pretty
ORIGIN = (100.0, 100.0)               # board corner on the KiCad canvas, in mm
NS = uuidlib.UUID("3f6b0c52-8d1e-4f0a-a7c4-5c0c1d2e9b71")


class Board:
    def __init__(self, path):
        d = os.path.abspath(path)
        if os.path.basename(d) == "tools" and os.path.exists(os.path.join(d, "design.py")):
            d = os.path.dirname(d)
        self.dir = d
        self.name = os.path.basename(d)
        self.tools = os.path.join(d, "tools")
        if not os.path.exists(os.path.join(self.tools, "design.py")):
            sys.exit(f"{d}: not a board folder (no tools/design.py)")
        if self.tools not in sys.path:
            sys.path.insert(0, self.tools)
        self.sch = self.file(".kicad_sch")
        self.pcb = self.file(".kicad_pcb")
        self.pro = self.file(".kicad_pro")
        self.dru = self.file(".kicad_dru")
        self.ns = uuidlib.uuid5(NS, self.name)
        self._design = self._placement = None

    def file(self, suffix):
        """<board>/<board><suffix>"""
        return os.path.join(self.dir, self.name + suffix)

    def path(self, *parts):
        return os.path.join(self.dir, *parts)

    @property
    def design(self):
        if self._design is None:
            import design
            self._design = design
        return self._design

    @property
    def placement(self):
        if self._placement is None:
            import placement
            self._placement = placement
        return self._placement

    def opt(self, name, default=None):
        """A board option from placement.py, or the default."""
        return getattr(self.placement, name, default)

    def uid(self, *parts):
        """Stable UUID string: the same inputs give the same UUID, so regenerating doesn't churn files."""
        return str(uuidlib.uuid5(self.ns, "/".join(map(str, parts))))


def parse(ap=None, argv=None):
    """Parse the command line with a leading board folder argument: (Board, args)."""
    ap = ap or argparse.ArgumentParser()
    ap.add_argument("board", nargs="?", default=".", help="board folder, e.g. hardware/controller")
    args = ap.parse_args(argv)
    return Board(args.board), args


def local_libs(ext):
    """Names of the project libraries in hardware/lib with this extension (.kicad_sym or .pretty)."""
    if not os.path.isdir(LIB):
        return []
    return sorted(f[: -len(ext)] for f in os.listdir(LIB) if f.endswith(ext))


def write_lib_tables(b):
    """sym-lib-table and fp-lib-table in the board folder, listing every library in hardware/lib."""
    rel = os.path.relpath(LIB, b.dir)
    for table, ext in (("sym_lib_table", ".kicad_sym"), ("fp_lib_table", ".pretty")):
        rows = "".join(f'\t(lib (name "{n}")(type "KiCad")(uri "${{KIPRJMOD}}/{rel}/{n}{ext}")(options "")(descr ""))\n'
                       for n in local_libs(ext))
        with open(b.path(table.replace("_", "-")), "w") as f:
            f.write(f"({table}\n\t(version 7)\n{rows})\n")
