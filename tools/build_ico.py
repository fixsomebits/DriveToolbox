# SPDX-License-Identifier: GPL-3.0-or-later
# DriveToolbox - drive information and S.M.A.R.T. status
# Copyright (c) 2026 Markus Debus
#
# Builds the program icon with one image per size (not scaled down), so that
# it stays sharp in the taskbar, the Explorer and the window header.
#
#   python3 tools/build_ico.py [design] [output]
#   default: design B, src/DriveToolbox.ico

import os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_icons import ICONS, render
from PIL import Image

here = os.path.dirname(os.path.abspath(__file__))
design = sys.argv[1] if len(sys.argv) > 1 else 'B'
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, '..', 'src', 'DriveToolbox.ico')
sizes = [256, 64, 48, 44, 40, 36, 32, 24, 20, 16]
imgs = []
with tempfile.TemporaryDirectory() as tmp:
    for s in sizes:
        p = os.path.join(tmp, f'{s}.png')
        render(ICONS[design], s).write_to_png(p)
        imgs.append(Image.open(p).convert('RGBA'))
        imgs[-1].load()
imgs[0].save(out, format='ICO', sizes=[(s, s) for s in sizes], append_images=imgs[1:])
print('written:', os.path.normpath(out))
