"""What a 100 nF 1 kV X7R 1812 has left under DC voltage: for boost_spice.py and hv_sim.py.

Read off KEMET's simulated curve for its C1812C104KDRACTU (25 C, small signal; search.kemet.com/download/specsheet/
C1812C104KDRACTU, page 2). Holy Stone publishes none for the C1812X104K102T on the order list: the same size, value,
voltage and dielectric, so assumed to be alike.
"""
import numpy as np

VOLTS = [0, 50, 100, 150, 200, 250, 300, 400, 500, 600, 700, 800, 900, 1000]
LOSS = [0, 2.5, 10, 21, 41, 53, 60.5, 71, 76.5, 80.5, 83, 85.5, 87, 88]          # %


def left(v):
    """C(v) / C(0), v in volts (a number or an array)."""
    return 1 - np.interp(np.abs(v), VOLTS, LOSS) / 100


if __name__ == "__main__":
    for v in (118, 126, 252, 500, 750, 1000):
        print(f"{v:5d} V  {100 * left(v):5.1f} nF")
