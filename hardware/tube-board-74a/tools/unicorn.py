"""A unicorn for the silkscreen, by Claude: strokes and dots in mm, about 9.4 x 9.2, y down."""

# each stroke: a start point, then cubic Beziers (two control points, end) or straight points
STROKES = [
    # forehead, nose, muzzle, chin, jaw, throat
    [(4.15, 3.05), ((3.2, 3.6), (2.1, 4.6), (1.3, 5.5)), ((0.75, 6.15), (0.95, 6.95), (1.7, 7.0)),
     ((2.3, 7.05), (2.5, 6.65), (3.0, 6.6)), ((3.8, 6.5), (4.5, 6.2), (4.9, 5.6)), ((5.0, 6.9), (4.6, 8.1), (3.9, 9.2))],
    # horn and its turns
    [(4.15, 3.05), (1.7, 0.1), (4.85, 2.5)],
    [(2.3, 0.82), (2.65, 0.82)], [(2.85, 1.48), (3.25, 1.28)], [(3.4, 2.15), (3.95, 1.81)],
    # ear
    [(4.85, 2.5), ((4.8, 1.9), (5.0, 1.3), (5.4, 0.9)), ((5.9, 1.4), (6.0, 2.0), (5.8, 2.6))],
    # mane: the outer edge, then the locks
    [(5.85, 1.9), ((7.4, 1.2), (8.7, 2.2), (8.3, 3.5)), ((9.4, 3.8), (9.7, 5.0), (8.9, 5.8)),
     ((9.9, 6.4), (9.9, 7.6), (9.0, 8.1)), ((9.3, 8.5), (9.3, 8.9), (9.1, 9.2))],
    [(5.8, 2.6), ((6.9, 2.7), (7.5, 3.5), (6.9, 4.5)), ((8.0, 4.8), (8.1, 6.0), (7.2, 6.6)),
     ((8.0, 7.2), (7.9, 8.3), (7.1, 9.2))],
    [(6.7, 2.2), ((7.6, 2.5), (7.9, 3.1), (7.7, 3.9))],
    [(7.9, 4.6), ((8.6, 5.0), (8.6, 5.7), (8.1, 6.3))],
    [(4.9, 2.6), ((4.6, 3.1), (4.9, 3.6), (5.6, 3.8))],
    # lashes, smile
    [(3.5, 4.1), ((3.7, 3.8), (4.2, 3.8), (4.4, 4.2))],
    [(1.75, 6.45), ((2.0, 6.5), (2.3, 6.35), (2.45, 6.1))],
]
DOTS = [(3.95, 4.4, 0.27), (1.65, 5.95, 0.13)]          # eye, nostril: x, y, radius
WIDTH = 0.18


def lines(steps=10):
    """The strokes as polylines."""
    out = []
    for first, *rest in STROKES:
        pts = [first]
        for s in rest:
            if isinstance(s[0], tuple):
                p0, (p1, p2, p3) = pts[-1], s
                pts += [tuple((1 - t) ** 3 * a + 3 * (1 - t) ** 2 * t * b + 3 * (1 - t) * t * t * c + t ** 3 * d
                              for a, b, c, d in zip(p0, p1, p2, p3)) for t in (i / steps for i in range(1, steps + 1))]
            else:
                pts.append(s)
        out.append(pts)
    return out
