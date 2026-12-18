#!/usr/bin/env python3
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

"""Run PROFET (prediction/profet) with the given arguments.

Usage: run_profet.py <PROFET arguments>   (run_profet.py -h for PROFET's help)

PROFET targets older numpy/matplotlib versions, so the few names they removed
are restored here before running it.
"""
import runpy
import sys
import warnings
from pathlib import Path

import matplotlib
import matplotlib.cm
import numpy

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "profet" / "src"))
warnings.filterwarnings("ignore", category=SyntaxWarning)
matplotlib.use("Agg")

# numpy.float128 does not exist on some platforms (e.g. macOS on ARM)
if not hasattr(numpy, "float128"):
    numpy.float128 = numpy.longdouble
# matplotlib.cm.get_cmap was removed in matplotlib 3.9
if not hasattr(matplotlib.cm, "get_cmap"):
    matplotlib.cm.get_cmap = matplotlib.colormaps.get_cmap

sys.argv[0] = "profet"
if sys.argv[1:] in (["-h"], ["--help"]):
    sys.argv += ["", "", ""]  # PROFET prints its usage and exits 1 with fewer than 3 arguments
runpy.run_module("profet.run", run_name="__main__", alter_sys=True)
