"""The stills as one picture, a row for each act: sheet.py FOLDER OUT.png [ACT ...]"""
import base64, glob, os, subprocess, sys
folder, out, acts = sys.argv[1], sys.argv[2], sys.argv[3:]
acts = acts or [os.path.basename(f)[:-6] for f in sorted(glob.glob(folder + "/*-0.svg"), key=os.path.getmtime)]
S = 300
def img(a, k):
    with open(f"{folder}/{a}-{k}.svg", "rb") as f:
        return "data:image/svg+xml;base64," + base64.b64encode(f.read()).decode()
rows = "".join(f'<image x="{k * S}" y="{r * S}" width="{S}" height="{S}" href="{img(a, k)}"/>' for r, a in enumerate(acts) for k in range(8))
svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{8 * S}" height="{len(acts) * S}">{rows}</svg>'
subprocess.run(["rsvg-convert", "--unlimited", "-o", out], input=svg.encode(), check=True)
