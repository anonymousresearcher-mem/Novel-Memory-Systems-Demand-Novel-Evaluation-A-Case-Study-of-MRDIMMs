<!--
Copyright (c) 2026, The Authors
All rights reserved.

This software is part of a blind review submission and is provided
solely for review purposes, including reproducing the results of the
submission. It may not be copied, modified, or distributed without
the explicit permission of the authors.
-->

# Mess Utilities

This directory hosts helper scripts for working with Mess outputs.

## Setup

To run the Python scripts, it is recommended to use a virtual environment:

```bash
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
```

---

## `plotter.py`

Generates memory bandwidth-latency curve visualizations from Mess measurement results.

By default the plotter corrects the read:write ratios to their measured values
(perread bucketing), removes empty/sparse ratio buckets, and plots the raw
values of each curve in pause-sweep order. Ratios below 50:50 are not plotted
by default (they are affected by write-allocate evasion) but are always kept in
the CSV. The RD:WR ratio gradient legend is saved as standalone PDF/PNG files:
one shared legend for a dataset's individual charts (`processed/curves.legends.pdf`)
and, for multi-directory runs, one legend covering all combined charts
(`processed/combined.legends.pdf` in the first directory).

### Usage

```bash
python3 plotter.py [OPTIONS] <directory> [<directory2> ...]
```

### Options

| Option | Description |
|--------|-------------|
| `--smooth` | Apply a subtle Savitzky-Golay smoothing to the plotted curves (off by default) |
| `--dots` | Plot the raw points as dots instead of connected curves; also plots write-dominant ratios (below 50:50), widening the ratio legend to 100:0-0:100 |
| `--perkernel` | Group curves by the issued read ratio instead of correcting to the measured one |
| `--step {1,2,4,5,10,50}` | Plot curves in steps of N load ratios (default: 1) |
| `--progress` | Ignore validity checks and plot in-progress curves |
| `--mlp` | Plot theoretical MLP limit equations |

### Examples

```bash
# Single directory
python3 plotter.py /path/to/results

# Multiple directories (overlay comparison)
python3 plotter.py /path/to/local /path/to/remote

# Raw dots including write-dominant ratios
python3 plotter.py --dots /path/to/results

# Plot every 5th read ratio
python3 plotter.py --step 5 /path/to/results
```

### Output

- `processed/memory_curves.pdf` - Vector plot
- `processed/memory_curves.png` - Raster plot
- `processed/memory_curves.csv` - Full processed dataset (all ratio buckets)
- `processed/memory_curves.json` - Compact JSON mirroring exactly the plotted curves

---

## `app_plotter.py`

Plots application profiler data (from `mess-profiler`) on top of memory bandwidth-latency curves. This visualizes where your application sits on the memory roofline.

### Usage

```bash
python3 app_plotter.py -c <curves_path> -p <profiler_output> [OPTIONS]
```

### Options

| Option | Description |
|--------|-------------|
| `-c, --curves` | Path to measurement directory (with bw/lat subdirs) or `memory_curves.csv` |
| `-p, --profiler` | Path to mess-profiler output CSV |
| `-o, --output` | Output PDF path (default: `app_on_curves.pdf` in profiler dir) |
| `-n, --name` | Application name for the plot title |
| `--cmap` | Colormap for curves (default: Blues) |

### Examples

```bash
# Using measurement directory (recommended - gets proper config for max BW line)
python3 app_plotter.py -c /path/to/measurement_dir -p profile.csv -n "My App"

# Using pre-generated CSV
python3 app_plotter.py -c /path/to/memory_curves.csv -p profile.csv

# Custom output location
python3 app_plotter.py -c /path/to/curves -p profile.csv -o results/app_plot.pdf
```

### How It Works

1. Loads memory curves from Mess measurement data
2. For each profiler sample, calculates read ratio from `ReadBytes/(ReadBytes+WriteBytes)`
3. Finds the curve with the closest read ratio
4. Interpolates latency from that curve at the sample's bandwidth
5. Plots application samples as black dots on top of the curves

### Output

- `app_on_curves.pdf` - Plot with application overlay
- `app_on_curves.png` - Raster version
- `app_on_curves.csv` - Enriched data with calculated read ratios and estimated latencies

---

## `parse_runtimes.py`

Reads Mess run logs and summarizes the total runtime of each execution, allowing quick comparisons across configurations.

