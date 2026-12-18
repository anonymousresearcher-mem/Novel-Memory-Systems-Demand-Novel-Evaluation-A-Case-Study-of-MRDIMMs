#!/usr/bin/env python3
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

import argparse
import glob
import json
import os
import re

import pandas as pd
import numpy as np
from scipy.signal import savgol_filter

from libs.parser import curves_to_json_compact, bwlat_files, iter_bwlat_points, parse_filename
from libs.processor import process_data, calculate_mean_curves, filter_incomplete_ratios
from libs.mess_score import compute_mess_score
from libs.visualizer import (
    plot_curves, plot_combined_curves, check_smooth_curves, configure_plot_style,
    filter_large_bw_jumps, save_gradient_legends_figure, plot_metric_curves,
    plot_combined_metric_curves,
)


POWER_METRICS = (
        "cpu_power_w",
        "memory_power_w",
        "system_power_w",
        "cpu_energy_j",
        "memory_energy_j",
        "system_energy_j",
        )

POWER_SPECS = (
        ("system_power_w", "system_power_curves.pdf", "System power [W]"),
        ("cpu_power_w", "cpu_power_curves.pdf", "CPU power [W]"),
        ("memory_power_w", "memory_power_curves.pdf", "Memory Power [W]"),
        )

ENERGY_SPECS = (
        ("system_energy_j", "system_energy_curves.pdf", "System energy [J]"),
        ("cpu_energy_j", "cpu_energy_curves.pdf", "CPU energy [J]"),
        ("memory_energy_j", "memory_energy_curves.pdf", "Memory energy [J]"),
        )

COMBINED_POWER_SPECS = (
        ("cpu_power_w", "combined_cpu_power_curves.pdf", "CPU power [W]"),
        ("memory_power_w", "combined_memory_power_curves.pdf", "Memory Power [W]"),
        ("system_power_w", "combined_system_power_curves.pdf", "System power [W]"),
        )

COMBINED_ENERGY_SPECS = (
        ("cpu_energy_j", "combined_cpu_energy_curves.pdf", "CPU energy [J]"),
        ("memory_energy_j", "combined_memory_energy_curves.pdf", "Memory energy [J]"),
        ("system_energy_j", "combined_system_energy_curves.pdf", "System energy [J]"),
        )

COLORMAPS = ("Blues", "Reds", "Greens", "Oranges", "Purples", "Greys")
FLEX_RATIO_COLORMAPS = ("Blues", "Greens", "Reds", "Purples", "Oranges", "Greys", "YlGn", "PuRd", "BuPu", "YlOrBr")


def _dataset_colormaps(directories):
    names = [os.path.basename(os.path.normpath(path)).lower() for path in directories]
    normalized = [
        "multiseq" if name in ("multiseq", "multisequential")
        else "random" if name in ("rand", "random")
        else name
        for name in names
    ]
    if len(normalized) == 3 and set(normalized) == {"multiseq", "random", "flex"}:
        colors = {"multiseq": "Blues", "random": "Reds", "flex": "Greens"}
        return [colors[name] for name in normalized]
    if "multiseq" not in normalized and "random" not in normalized:
        available = COLORMAPS[2:]
        return [available[index % len(available)] for index in range(len(directories))]
    return [COLORMAPS[index % len(COLORMAPS)] for index in range(len(directories))]


def _measurement_directories(paths):
    directories = []
    seen = set()
    for value in paths:
        for match in glob.glob(os.fspath(value)) or [os.fspath(value)]:
            path = os.path.abspath(match)
            if not os.path.isdir(path):
                continue
            for root, dirnames, filenames in os.walk(path):
                dirnames.sort()
                if "plotter.txt" not in filenames:
                    continue
                normalized = os.path.normpath(root)
                if normalized not in seen:
                    seen.add(normalized)
                    directories.append(normalized)
    return directories

PEBS_LATENCY_SPECS = (
        ("mean_ns", "latency_mean.pdf", "Mean Latency [ns]"),
        ("min_ns", "latency_min.pdf", "Min Latency [ns]"),
        ("median_ns", "latency_median.pdf", "Median Latency [ns]"),
        ("p90_ns", "latency_p90.pdf", "P90 Latency [ns]"),
        ("p95_ns", "latency_p95.pdf", "P95 Latency [ns]"),
        ("p99_ns", "latency_p99.pdf", "P99 Latency [ns]"),
        ("p99_9_ns", "latency_p99_9.pdf", "P99.9 Latency [ns]"),
        ("max_ns", "latency_max.pdf", "Max Latency [ns]"),
        )

PEBS_PERCENTILE_OVERLAY_SPECS = (
        ("p99_ns", "Reds", "p99"),
        ("p95_ns", "Greens", "p95"),
        ("median_ns", "Blues", "p50"),
        )


def _with_latency_column(dfs_rw, metric_col):
    return {rw: df.assign(latency_smooth=df[metric_col]) for rw, df in dfs_rw.items() if metric_col in df.columns}


def _plot_percentile_curves(config, dfs_rw, processed_dir, cmap_name,
        draw_dots=False, draw_lines=True, legend_rw_min=None):
    """Generate separate BW-latency PDFs for each PEBS percentile."""
    sample_df = next(iter(dfs_rw.values()), None)
    if sample_df is None:
        return

    for metric_col, filename, y_label in PEBS_LATENCY_SPECS:
        if metric_col not in sample_df.columns:
            continue

        modified_dfs = _with_latency_column(dfs_rw, metric_col)
        if modified_dfs:
            plot_curves(
                    config,
                    modified_dfs,
                    os.path.join(processed_dir, filename),
                    cmap_name,
                    ignore_guards=True,
                    apply_corrections=False,
                    y_label=y_label,
                    draw_dots=draw_dots,
                    draw_lines=draw_lines,
                    legend_rw_min=legend_rw_min,
                    )


def _percentile_overlay_max_lat(dfs_rw):
    """Max latency across the p99/p95/p50 overlay columns for one dataset."""
    sample_df = next(iter(dfs_rw.values()), None)
    if sample_df is None:
        return 0.0
    cols = [c for c, _, _ in PEBS_PERCENTILE_OVERLAY_SPECS if c in sample_df.columns]
    max_lat = 0.0
    for df in dfs_rw.values():
        for col in cols:
            if col in df.columns:
                series = df[col].dropna()
                if not series.empty:
                    max_lat = max(max_lat, series.max())
    return max_lat


def _plot_percentile_overlay(config, dfs_rw, processed_dir, measuring_dir,
        limit_lat, draw_dots=False, draw_lines=True,
        legend_rw_min=None):
    """Overlay p99/p95/p50 latency bands for a single dataset on one chart.

    Reuses the combined-curves flow: each percentile becomes its own pseudo
    dataset (one colormap band of per-read-ratio curves), so the processing is
    identical to combined_memory_curves.pdf. p99 -> Reds, p95 -> Greens,
    p50 (median) -> Blues.
    """
    sample_df = next(iter(dfs_rw.values()), None)
    if sample_df is None:
        return

    label = os.path.basename(os.path.normpath(measuring_dir))
    overlay_datasets = []

    for metric_col, cmap_name, pct_label in PEBS_PERCENTILE_OVERLAY_SPECS:
        if metric_col not in sample_df.columns:
            continue

        modified_dfs = _with_latency_column(dfs_rw, metric_col)
        if modified_dfs:
            overlay_datasets.append((f'{label} {pct_label}', modified_dfs, config, cmap_name, measuring_dir))

    if len(overlay_datasets) < 2:
        return

    plot_combined_curves(
            overlay_datasets,
            os.path.join(processed_dir, "latency_percentiles.pdf"),
            limit_lat_override=limit_lat,
            ignore_guards=True,
            apply_corrections=False,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            legend_rw_min=legend_rw_min,
            )


def _parse_first_float(text):
    match = re.search(r"[-+]?\d*\.?\d+(?:[eE][-+]?\d+)?", text)
    if not match:
        return None
    try:
        return float(match.group(0))
    except ValueError:
        return None

def _parse_power_file(filepath):
    samples = []
    current = {}

    try:
        with open(filepath, "r") as f:
            lines = f.readlines()
    except Exception:
        return samples

    for raw in lines:
        line = raw.strip()
        lower = line.lower()

        if not line:
            continue

        key = next((k for k in POWER_METRICS if k in lower), None)
        if key is not None:
            value = _parse_first_float(line)
            if value is not None:
                current[key] = value
            continue

        if "package-0:" in lower and "watts" in lower:
            value = _parse_first_float(line)
            if value is not None:
                current["cpu_power_w"] = value
            continue

        if "dram:" in lower and "watts" in lower and "memory_power_w" not in current:
            value = _parse_first_float(line)
            if value is not None:
                current["memory_power_w"] = value
            continue

        if ("psys:" in lower or "platform power" in lower) and "watts" in lower:
            value = _parse_first_float(line)
            if value is not None:
                current["system_power_w"] = value
            continue

        if "seconds time elapsed" in lower:
            value = _parse_first_float(line)
            if value is not None:
                current["duration_s"] = value
            if any(k in current for k in POWER_METRICS):
                samples.append(current.copy())
                current = {}

    if any(k in current for k in POWER_METRICS):
        samples.append(current.copy())

    return samples


def _load_power_means(measuring_dir, df_bw, step, group_mode):
    power_dir = os.path.join(measuring_dir, "power")
    if not os.path.exists(power_dir):
        return pd.DataFrame(), None

    rows = []
    for filename in os.listdir(power_dir):
        if not (filename.startswith("power_") and filename.endswith(".txt")):
            continue

        rd_percentage, pause = parse_filename(filename)
        if rd_percentage is None:
            continue

        filepath = os.path.join(power_dir, filename)
        samples = _parse_power_file(filepath)
        if not samples:
            continue

        for sample in samples:
            row = {"rd_percentage": rd_percentage, "pause": pause}
            for metric in POWER_METRICS:
                if metric in sample:
                    row[metric] = sample[metric]
            rows.append(row)

    if not rows:
        return pd.DataFrame(), None

    df_power = pd.DataFrame(rows)

    if group_mode == "perread":
        if df_bw.empty or "rd_percentage_actual" not in df_bw.columns:
            return pd.DataFrame(), None

        mapping_bw = df_bw.copy()
        actual_pct = mapping_bw["rd_percentage_actual"] * 100.0
        step_v = float(step)
        mapping_bw["read_pct_rounded"] = (actual_pct / step_v).round() * step_v
        mapping_bw["read_pct_rounded"] = mapping_bw["read_pct_rounded"].astype(int).clip(0, 100)
        mapping = mapping_bw[["rd_percentage", "pause", "read_pct_rounded"]].drop_duplicates()

        df_power = df_power.merge(mapping, on=["rd_percentage", "pause"], how="left")
        df_power = df_power.dropna(subset=["read_pct_rounded"])
        ratio_col = "read_pct_rounded"
    else:
        step_v = float(step)
        df_power["rd_percentage"] = (df_power["rd_percentage"] / step_v).round() * step_v
        df_power["rd_percentage"] = df_power["rd_percentage"].astype(int).clip(0, 100)
        ratio_col = "rd_percentage"

    metric_cols = [metric for metric in POWER_METRICS if metric in df_power.columns]
    if not metric_cols:
        return pd.DataFrame(), None

    df_power = df_power.dropna(subset=[ratio_col, "pause"])
    if df_power.empty:
        return pd.DataFrame(), None

    agg_map = {metric: "mean" for metric in metric_cols}
    grouped = df_power.groupby([ratio_col, "pause"], as_index=False).agg(agg_map)
    return grouped, ratio_col



def _build_metric_curves(df_for_metrics, ratio_col, metric_col, apply_smoothing=False):
    """One bandwidth-vs-metric curve per read:write bucket, ordered by bandwidth.

    Like the memory curves, orphan points disconnected from the bucket's main
    curve are dropped and the raw values are plotted unless ``apply_smoothing``
    (--smooth) is set.
    """
    if df_for_metrics.empty or metric_col not in df_for_metrics.columns:
        return {}

    bw_col = next((c for c in ("bandwidth_mean", "bandwidth_smooth", "bandwidth") if c in df_for_metrics.columns), None)
    if bw_col is None:
        return {}

    required = [ratio_col, "pause", bw_col, metric_col]
    missing = [col for col in required if col not in df_for_metrics.columns]
    if missing:
        return {}

    if "source_row" in df_for_metrics.columns:
        required.append("source_row")
    dfs_metric = {}
    for rw in sorted(df_for_metrics[ratio_col].dropna().unique()):
        df_rw = df_for_metrics[df_for_metrics[ratio_col] == rw][required].copy()
        df_rw = df_rw.dropna(subset=[bw_col, metric_col])
        if df_rw.empty:
            continue

        df_rw = df_rw.sort_values(bw_col).reset_index(drop=True)
        df_rw = filter_large_bw_jumps(df_rw, bw_col=bw_col)
        if df_rw.empty:
            continue

        x = df_rw[bw_col].to_numpy(dtype=float)
        y = df_rw[metric_col].to_numpy(dtype=float)
        if apply_smoothing:
            x, y = _slight_savgol_smooth(x, y)
        df_rw["bandwidth_plot"] = x
        df_rw["metric_plot"] = y

        dfs_metric[rw] = df_rw

    return dfs_metric


def export_power_data(df, ratio_col, apply_smoothing=False):
    """Measured BW/latency/power rows plus the exact power plot curves.

    Energy channels stay separate. Missing sensors remain absent, never zero.
    Do not positionally zip raw power rows with synthetic/smoothed latency curves.
    """
    import math
    frame = df.copy()
    frame["source_row"] = range(2, len(frame) + 2)
    def finite(row, key):
        try:
            value = float(row.get(key))
            return value if math.isfinite(value) else None
        except (TypeError, ValueError):
            return None
    points = []
    for _, row in frame.iterrows():
        bandwidth, ratio = finite(row, "bandwidth_mean"), finite(row, ratio_col)
        powers = {domain: value for domain in ("cpu", "memory", "system")
                  if (value := finite(row, domain + "_power_w")) is not None and value >= 0}
        if bandwidth is None or bandwidth < 0 or ratio is None or not 0 <= ratio <= 100 or not powers:
            continue
        points.append({"source_row": int(row["source_row"]), "read_pct": ratio,
                       "bandwidth_gb_s": bandwidth, "latency_ns": finite(row, "latency_mean"),
                       "pause": finite(row, "pause"), "power_w": powers,
                       "energy_j": {domain: value for domain in ("cpu", "memory", "system")
                                    if (value := finite(row, domain + "_energy_j")) is not None and value >= 0}})
    if not points:
        return None
    valid_rows = {point["source_row"] for point in points}
    frame = frame[frame["source_row"].isin(valid_rows)]
    plots = {}
    for domain in ("cpu", "memory", "system"):
        metric = domain + "_power_w"
        if metric not in frame.columns:
            continue
        curves = _build_metric_curves(frame[frame[metric] >= 0], ratio_col, metric, apply_smoothing)
        plots[domain] = {str(int(round(float(ratio)))): [
            [float(row["bandwidth_plot"]), float(row["metric_plot"]), int(row["source_row"])]
            for _, row in curve.iterrows()] for ratio, curve in curves.items()}
    return {"schema_version": 1, "points": points, "plot_curves": plots,
            "plot_smoothing": bool(apply_smoothing), "point_count": len(points),
            "domains": sorted({domain for point in points for domain in point["power_w"]}),
            "read_percentages": sorted({point["read_pct"] for point in points})}


def _collect_bwlat_rows(measuring_dir, config):
    return [{"bandwidth": point["bandwidth"], "latency": point["latency"], "rd_percentage": rd, "read_pct_rounded": rd, "pause": pause}
            for rd, pause, point in iter_bwlat_points(measuring_dir, config)]


def _build_curves_table(dfs_rw, read_label):
    return pd.concat([df.assign(**{read_label: key}) for key, df in dfs_rw.items()], ignore_index=True)


def _build_summary(df_for_csv):
    summary = {}
    if "bandwidth" in df_for_csv.columns:
        summary["bw_min"] = df_for_csv["bandwidth"].min()
        summary["bw_max"] = df_for_csv["bandwidth"].max()
    elif "bandwidth_mean" in df_for_csv.columns:
        summary["bw_min"] = df_for_csv["bandwidth_mean"].min()
        summary["bw_max"] = df_for_csv["bandwidth_mean"].max()

    if "latency" in df_for_csv.columns:
        summary["lat_min"] = df_for_csv["latency"].min()
        summary["lat_max"] = df_for_csv["latency"].max()
    elif "latency_mean" in df_for_csv.columns:
        summary["lat_min"] = df_for_csv["latency_mean"].min()
        summary["lat_max"] = df_for_csv["latency_mean"].max()

    return summary


def _plot_individual_metrics(
        config,
        processed_dir,
        df_curves_all,
        read_label,
        cmap_name,
        apply_smoothing=False,
        draw_dots=False,
        draw_lines=True,
        legend_rw_min=None,
        ):
    for metric_col, filename, y_label in POWER_SPECS + ENERGY_SPECS:
        dfs_metric = _build_metric_curves(
                df_curves_all,
                read_label,
                metric_col,
                apply_smoothing=apply_smoothing,
                )
        if not dfs_metric:
            continue
        plot_metric_curves(
                config,
                dfs_metric,
                metric_col=metric_col,
                y_label=y_label,
                output_path=os.path.join(processed_dir, filename),
                cmap_name=cmap_name,
                ignore_guards=True,
                apply_corrections=False,
                show_tdp_lines=metric_col.endswith("_w"),
                draw_dots=draw_dots,
                draw_lines=draw_lines,
                legend_rw_min=legend_rw_min,
                )



def _load_metric_curves_from_processed(measuring_dir, apply_smoothing, include_low_ratios=False):
    processed_csv = os.path.join(measuring_dir, "processed", "memory_curves.csv")
    if not os.path.exists(processed_csv):
        return {}

    try:
        df_processed = pd.read_csv(processed_csv)
    except Exception:
        return {}

    ratio_col = "read_pct_rounded" if "read_pct_rounded" in df_processed.columns else "rd_percentage"
    if not include_low_ratios:
        df_processed = df_processed[df_processed[ratio_col] >= 50]
    metric_curves = {}
    for metric_col in POWER_METRICS:
        metric_curves[metric_col] = _build_metric_curves(
                df_processed,
                ratio_col,
                metric_col,
                apply_smoothing=apply_smoothing,
                )
    return metric_curves


def _plot_all_available_combined(first_dir, metric_datasets, specs,
                                 draw_dots=False, draw_lines=True,
                                 legend_rw_min=None):
    """Emit one combined plot per metric channel that at least two datasets share.

    Returns the list of output filenames generated (e.g. combined_cpu_power_curves.pdf,
    combined_memory_power_curves.pdf, combined_system_power_curves.pdf).
    """
    generated = []
    for metric_col, output_filename, y_label in specs:
        selected_sets = []
        for label, metrics_map, cfg, cmap_name, measuring_dir in metric_datasets:
            curves = metrics_map.get(metric_col, {})
            if curves:
                selected_sets.append((label, curves, cfg, cmap_name, measuring_dir))
        if len(selected_sets) >= 2:
            plot_combined_metric_curves(
                    selected_sets,
                    metric_col=metric_col,
                    y_label=y_label,
                    output_path=os.path.join(first_dir, "processed", output_filename),
                    ignore_guards=True,
                    apply_corrections=False,
                    show_tdp_lines=metric_col.endswith("_w"),
                    draw_dots=draw_dots,
                    draw_lines=draw_lines,
                    legend_rw_min=legend_rw_min,
                    )
            generated.append(output_filename)
    return generated


def _select_ratios(curves, only_ratio):
    if only_ratio is None:
        return curves
    return {ratio: curve for ratio, curve in curves.items() if int(round(float(ratio))) in only_ratio}


def _ratio_output_filename(filename, ratio):
    stem, extension = os.path.splitext(filename)
    return f"{stem}_ratio{int(round(float(ratio)))}{extension}"


def _flex_shared_processed_dir(directories):
    parents = sorted({os.path.dirname(os.path.normpath(path)) for path in directories})
    return os.path.join(parents[0] if len(parents) == 1 else os.path.commonpath(parents), "processed")


def _plot_flex_ratio_outputs(directories, datasets, metric_datasets, draw_dots=False, draw_lines=True, draw_mlp=False):
    if not datasets:
        return None, []
    processed_dir = _flex_shared_processed_dir(directories)
    os.makedirs(processed_dir, exist_ok=True)
    generated = []
    for ratio in sorted({ratio for _, curves, _, _, _ in datasets for ratio in curves}):
        ratio_number = int(round(float(ratio)))
        ratio_datasets = [(label, {ratio: curves[ratio]}, config, cmap_name, measuring_dir)
                          for label, curves, config, cmap_name, measuring_dir in datasets if ratio in curves]
        if not ratio_datasets:
            continue
        memory_filename = f"memory_curves_ratio{ratio_number}.pdf"
        plot_combined_curves(
                ratio_datasets,
                os.path.join(processed_dir, memory_filename),
                ignore_guards=True,
                apply_corrections=False,
                draw_dots=draw_dots,
                draw_lines=draw_lines,
                draw_mlp=draw_mlp,
                legend_rw_min=0,
                )
        generated.append(memory_filename)
        save_gradient_legends_figure(
                os.path.join(processed_dir, "curves"),
                [(None, ratio_datasets[0][3])],
                0,
                split_config=ratio_datasets[0][2],
                split_ratios=[ratio],
                filename_suffix=f".ratio{ratio_number}",
                )
        for metric_col, filename, y_label in POWER_SPECS + ENERGY_SPECS:
            selected_sets = [(label, {ratio: metrics_map[metric_col][ratio]}, config, cmap_name, measuring_dir)
                             for label, metrics_map, config, cmap_name, measuring_dir in metric_datasets
                             if ratio in metrics_map.get(metric_col, {})]
            if not selected_sets:
                continue
            output_filename = _ratio_output_filename(filename, ratio)
            plot_combined_metric_curves(
                    selected_sets,
                    metric_col=metric_col,
                    y_label=y_label,
                    output_path=os.path.join(processed_dir, output_filename),
                    ignore_guards=True,
                    apply_corrections=False,
                    show_tdp_lines=metric_col.endswith("_w"),
                    draw_dots=draw_dots,
                    draw_lines=draw_lines,
                    legend_rw_min=0,
                    )
            generated.append(output_filename)
    return processed_dir, generated



def _slight_savgol_smooth(x, y):
    """Apply a light Savitzky-Golay filter to a single (bw, lat) curve.

    Uses a short window (7) so the curve is only gently de-noised rather than
    heavily reshaped. Returns the inputs unchanged when there are too few points
    for the filter to be well defined.
    """
    n = len(x)
    if n < 5:
        return x, y

    window = min(7, n if n % 2 == 1 else n - 1)
    if window < 5:
        return x, y

    polyorder = min(3, window - 1)
    try:
        smooth_x, smooth_y = savgol_filter((x, y), window_length=window, polyorder=polyorder)
        return smooth_x, smooth_y
    except Exception:
        return x, y


def _find_aggregated_csv(measuring_dir):
    """Locate an already-aggregated bandwidth/latency CSV for the CSV-only path.

    Prefers ``processed/memory_curves.csv`` (the canonical processed output) and
    otherwise falls back to any ``*.csv`` sitting in the directory root.
    """
    candidates = [os.path.join(measuring_dir, "processed", "memory_curves.csv")]
    try:
        for name in sorted(os.listdir(measuring_dir)):
            if name.endswith(".csv"):
                candidates.append(os.path.join(measuring_dir, name))
    except OSError:
        pass
    for path in candidates:
        if os.path.exists(path):
            return path
    return None


def _aggregate_from_csv_fallback(measuring_dir, step, group_mode):
    """Rebuild the bucketed curve table from an aggregated CSV.

    Fallback when no raw measurement data (bw/lat/bwlat) is present: reads an
    already-aggregated CSV (e.g. a previous processed/memory_curves.csv or an
    MRDIMM sweep) and recomputes the read:write buckets — from the measured
    read fraction by default, or from the issued ``rd_percentage`` for
    --perkernel. Returns ``(df, read_label)`` or ``(None, None)``.
    """
    src_csv = _find_aggregated_csv(measuring_dir)
    if src_csv is None:
        print(f"\nWarning: no aggregated CSV found in {measuring_dir} to build curves")
        return None, None

    try:
        df = pd.read_csv(src_csv)
    except Exception as e:
        print(f"\nWarning: could not read {src_csv}: {e}")
        return None, None

    bw_col = next((c for c in ("bandwidth_mean", "bandwidth") if c in df.columns), None)
    lat_col = next((c for c in ("latency_mean", "latency") if c in df.columns), None)
    if bw_col is None or lat_col is None:
        missing = [name for name, col in (("bandwidth", bw_col), ("latency", lat_col)) if col is None]
        print(f"\nWarning: {src_csv} is missing column(s): {', '.join(missing)}")
        return None, None

    if "pause" not in df.columns:
        df["pause"] = 0

    step_v = float(step)
    if group_mode == "perkernel" and "rd_percentage" in df.columns:
        read_label = "rd_percentage"
        issued = pd.to_numeric(df["rd_percentage"], errors="coerce")
        df[read_label] = (issued / step_v).round() * step_v
    else:
        if group_mode == "perkernel":
            print(f"\nWarning: {os.path.basename(src_csv)} has no rd_percentage column; correcting read ratios instead")
        actual_col = next((c for c in ("rd_mapped_mean", "rd_percentage_actual", "rd_percentage_actual_mean") if c in df.columns), None)
        if actual_col is None:
            print(f"\nWarning: {src_csv} has no measured read-fraction column — cannot correct read ratios")
            return None, None
        read_label = "read_pct_rounded"
        actual_pct = pd.to_numeric(df[actual_col], errors="coerce") * 100.0
        df[read_label] = (actual_pct / step_v).round() * step_v

    df = df.dropna(subset=[read_label])
    if df.empty:
        print(f"\nWarning: could not derive read ratios from {src_csv}")
        return None, None
    df[read_label] = df[read_label].astype(int).clip(0, 100)

    if bw_col != "bandwidth_mean":
        df["bandwidth_mean"] = df[bw_col]
    if lat_col != "latency_mean":
        df["latency_mean"] = df[lat_col]

    print(f"\nNo raw data in {measuring_dir}: rebuilt read ratios from {os.path.basename(src_csv)}")
    return df, read_label

def _clean_latency(df, lat_col, window=9, n_sigma=3.0, min_scale_fraction=0.02,
                   max_removed_fraction=0.30, passes=2):
    """Drop latency points that spike above the local trend and then
    recover.
    """
    if df.empty or lat_col not in df.columns or len(df) < 5:
        return df

    span = pd.to_numeric(df[lat_col], errors="coerce")
    span = span.max() - span.min()
    if not np.isfinite(span) or span <= 0:
        return df

    for _ in range(max(1, passes)):
        n = len(df)
        win = min(window, n if n % 2 == 1 else n - 1)
        if win < 5:
            break

        lat = pd.to_numeric(df[lat_col], errors="coerce")
        local = lat.rolling(win, center=True, min_periods=3).median()
        dev = (lat - local).abs()
        mad = dev.rolling(win, center=True, min_periods=3).median()

        lat_vals = lat.to_numpy(dtype=float)
        scale = np.maximum(1.4826 * mad.to_numpy(dtype=float), span * min_scale_fraction)
        ratio = np.divide(dev.to_numpy(dtype=float), scale,
                          out=np.zeros(n), where=scale > 0)

        # min(lat[i+1:]) for every i; +inf past the end, so nothing can ever
        # look like it "recovers" from the sequence's own last point.
        suffix_min_after = np.r_[np.minimum.accumulate(lat_vals[::-1])[::-1][1:], np.inf]
        recovers = suffix_min_after < (lat_vals - scale * n_sigma)
        is_high = lat_vals > np.nan_to_num(local.to_numpy(dtype=float), nan=-np.inf)
        gated = np.where(is_high, recovers, True)

        outlier = (ratio > n_sigma) & gated
        outlier[0] = False
        outlier[-1] = False
        outlier |= ~np.isfinite(lat_vals)

        n_out = int(outlier.sum())
        if n_out == 0:
            break

        # Never a silent no-op: if the pass wants too much, take the worst
        # offenders up to the cap and leave the rest for a later run.
        allowed = int(max_removed_fraction * n)
        if n_out > allowed:
            if allowed < 1:
                break
            worst = np.argsort(np.where(outlier, ratio, -np.inf))[::-1][:allowed]
            capped = np.zeros(n, dtype=bool)
            capped[worst] = True
            outlier &= capped

        df = df[~outlier].reset_index(drop=True)

    return df




def _build_plot_curves(df_for_csv, read_label, apply_smoothing=False,
                       apply_completion_filter=True,
                       min_span_fraction=0.30,
                       min_points=4):
    """One curve per read:write bucket, holding exactly the values to draw.

    Connects each bucket's points in pause-sweep order (descending pause =
    ascending offered load), drops orphan idle-noise clusters disconnected from
    the bucket's main curve, and — only when --smooth is given — applies a light
    Savitzky-Golay pass. The drawn values live in bandwidth_smooth/latency_smooth.
    """
    if df_for_csv.empty or read_label not in df_for_csv.columns:
        return {}

    bw_col = next((c for c in ("bandwidth_mean", "bandwidth") if c in df_for_csv.columns), None)
    lat_col = next((c for c in ("latency_mean", "latency") if c in df_for_csv.columns), None)
    if bw_col is None or lat_col is None:
        return {}

    sort_col = "pause" if "pause" in df_for_csv.columns else bw_col
    valid_bw = df_for_csv[bw_col].dropna()
    global_span = valid_bw.max() - valid_bw.min() if not valid_bw.empty else 0.0

    dfs_rw = {}
    for ratio in sorted(df_for_csv[read_label].dropna().unique()):
        group = df_for_csv[df_for_csv[read_label] == ratio].copy()
        group = group.dropna(subset=[bw_col, lat_col])
        if group.empty:
            continue
        # Stray points that only round into this bucket at the idle end of the
        # sweep form an orphan cluster separated by a large BW gap from the
        # bucket's main curve; drop the disconnected side.
        group = filter_large_bw_jumps(group, bw_col=bw_col)
        if group.empty:
            continue
        if apply_completion_filter and global_span > 0:
            bw = group[bw_col].dropna()
            if len(bw) < min_points:
                continue
            # After orphan-cluster removal, reject only buckets that collapsed
            # into a narrow fragment. Do not require every ratio to reach the
            # dataset-wide max BW: each ratio has its own natural high-BW end.
            if (bw.max() - bw.min()) < global_span * min_span_fraction:
                continue

        group = group.sort_values(sort_col, ascending=False).reset_index(drop=True)
        group = _clean_latency(group, lat_col)

        bw_vals = group[bw_col].to_numpy(dtype=float)
        lat_vals = group[lat_col].to_numpy(dtype=float)
        if apply_smoothing:
            bw_vals, lat_vals = _slight_savgol_smooth(bw_vals, lat_vals)
        group["bandwidth_smooth"] = bw_vals
        group["latency_smooth"] = lat_vals
        # Only extrapolate down to the y-axis when the bucket's own lowest
        # sample is actually near-idle; a bucket whose cheapest point is
        # already deep in the loaded region (e.g. it only has high-pause
        # samples) has no business being anchored at bandwidth 0 — doing so
        # fabricated a flat/diagonal line clear across the plot at that
        # point's (unrelated) latency.
        near_idle = global_span > 0 and bw_vals.min() <= global_span * 0.15
        if len(bw_vals) and bw_vals.min() > 0 and near_idle:
            pos = int(bw_vals.argmin())
            last5 = group["latency_smooth"].to_numpy()[np.argsort(bw_vals)[:5]]
            stable = len(last5) == 5 and (last5.max() - last5.min()) / last5.mean() <= 0.05
            if stable:
                anchor = group.iloc[[pos]].copy()
                anchor["bandwidth_smooth"] = 0.0
                group = pd.concat([group.iloc[:pos], anchor, group.iloc[pos:]], ignore_index=True)
        dfs_rw[ratio] = group
    return dfs_rw


def process_directory(measuring_dir, step, group_mode, cmap_name="Blues",
                      ignore_guards=False, apply_smoothing=False,
                      include_low_ratios=False, draw_dots=False, json_power=False,
                      draw_mlp=False,
                      flex_plot=False, flex_colormaps=None,
                      only_ratio=None,
                      ):
    """Process one measurement directory: bucket, filter, plot, write CSV/JSON."""
    if not os.path.exists(measuring_dir):
        return None, None, None

    processed_dir = os.path.join(measuring_dir, "processed")
    os.makedirs(processed_dir, exist_ok=True)
    draw_lines = not draw_dots

    df_bw, df_lat, config = process_data(measuring_dir)
    if flex_plot:
        config["_FLEX_PLOT"] = "true"
        config["_FLEX_RATIO_COLORMAPS"] = flex_colormaps or {}

    has_bw_lat_dirs = os.path.exists(os.path.join(measuring_dir, "bw")) and os.path.exists(os.path.join(measuring_dir, "lat"))
    has_bwlat_files = bool(bwlat_files(measuring_dir))

    if df_bw.empty or df_lat.empty:
        df_for_csv, read_label = _aggregate_from_csv_fallback(measuring_dir, step, group_mode)
        if df_for_csv is None:
            return None, None, None
    elif has_bwlat_files and not has_bw_lat_dirs:
        read_label = "read_pct_rounded"
        df_for_csv = pd.DataFrame(_collect_bwlat_rows(measuring_dir, config))
        if df_for_csv.empty:
            return None, None, None
    else:
        read_label = "read_pct_rounded" if group_mode == "perread" else "rd_percentage"
        df_for_csv = calculate_mean_curves(df_bw, df_lat, step, group_mode)
        if df_for_csv.empty:
            return None, None, None
        if read_label not in df_for_csv.columns:
            fallback_label = "read_pct_rounded" if read_label == "rd_percentage" else "rd_percentage"
            if fallback_label in df_for_csv.columns:
                read_label = fallback_label

    if not ignore_guards:
        df_for_csv = filter_incomplete_ratios(df_for_csv, read_label)

    dfs_rw = _build_plot_curves(df_for_csv, read_label,
                                apply_smoothing=apply_smoothing,
                                apply_completion_filter=not ignore_guards)
    if not dfs_rw:
        return None, None, None
    dfs_plot = _select_ratios(dfs_rw, only_ratio)
    if not dfs_plot:
        print(f"\nWarning: none of the requested ratios are in {os.path.basename(os.path.normpath(measuring_dir))}")
        return None, None, None

    # The CSV keeps every bucket so any run can be re-plotted later.
    df_curves_all = _build_curves_table(dfs_rw, read_label)

    smooth_ok, problematic = check_smooth_curves(df_curves_all, gap_fraction=0.4, ignore_guards=ignore_guards)
    if not smooth_ok and problematic:
        print(f"\nWarning: large bandwidth gaps in ratio bucket(s) {problematic} of {os.path.basename(os.path.normpath(measuring_dir))}")

    df_power_mean, power_ratio_col = _load_power_means(measuring_dir, df_bw, step, group_mode)
    if not df_power_mean.empty and power_ratio_col in df_curves_all.columns:
        df_curves_all = df_curves_all.merge(df_power_mean, on=[power_ratio_col, "pause"], how="left")

    csv_path = os.path.join(processed_dir, "memory_curves.csv")
    df_curves_all.to_csv(csv_path, index=False)

    legend_rw_min = 0 if group_mode == "perkernel" or include_low_ratios else None

    plot_curves(
        config,
        dfs_plot,
        os.path.join(processed_dir, "memory_curves.pdf"),
        cmap_name,
        ignore_guards=True,
        apply_corrections=False,
        draw_dots=draw_dots,
        draw_lines=draw_lines,
        draw_mlp=draw_mlp,
        legend_rw_min=legend_rw_min,
    )

    _plot_percentile_curves(
        config, dfs_plot, processed_dir, cmap_name,
        draw_dots=draw_dots,
        draw_lines=draw_lines,
        legend_rw_min=legend_rw_min,
    )

    json_path = os.path.join(processed_dir, "memory_curves.json")
    power_data = None
    df_for_metrics = df_curves_all if include_low_ratios else df_curves_all[df_curves_all[read_label] >= 50]
    if json_power:
        power_data = export_power_data(df_for_metrics, read_label, apply_smoothing)
    curves_to_json_compact(dfs_rw, json_path, power_data=power_data)

    # Drop outputs that this plotter no longer produces: legend files from
    # previous runs (rewritten below) and charts only emitted by older
    # plotter versions (e.g. combined_power_curves without a channel prefix).
    stale_patterns = ("*.legends.*", "combined_power_curves.*", "combined_energy_curves.*")
    for pattern in stale_patterns:
        for stale in glob.glob(os.path.join(processed_dir, pattern)):
            try:
                os.remove(stale)
            except OSError:
                pass

    rw_min = legend_rw_min if legend_rw_min is not None else (0 if any(float(rw) < 50 for rw in dfs_plot) else 50)
    save_gradient_legends_figure(os.path.join(processed_dir, "curves"), [(None, cmap_name)], rw_min,
                                 split_config=config, split_ratios=dfs_plot,
                                 )

    _plot_individual_metrics(
            config,
            processed_dir,
            df_for_metrics if only_ratio is None else df_for_metrics[df_for_metrics[read_label].round().isin(only_ratio)],
            read_label,
            cmap_name,
            apply_smoothing=apply_smoothing,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            legend_rw_min=legend_rw_min,
            )

    summary = _build_summary(df_for_csv)
    score = compute_mess_score(dfs_rw, config)
    if score is not None:
        summary["mess_score"] = score["overall_score"]
    return dfs_plot, config, summary


def regenerate_json_from_processed(measuring_dir, include_power=False, apply_smoothing=False):
    """Refresh only JSON from existing processed outputs; preserve BW/lat pairs.

    No raw benchmark reprocessing, figure rewrites, or synthetic power points.
    Pass include_power=False to restore the legacy ratio/pair representation.
    """
    processed = os.path.join(measuring_dir, "processed")
    path = os.path.join(processed, "memory_curves.json")
    with open(path) as file:
        existing = json.load(file)
    if "schema_version" in existing and existing["schema_version"] != 2:
        raise ValueError("Unsupported combined Mess JSON schema")
    curves = existing["curves"] if "schema_version" in existing else existing
    power = None
    if include_power:
        frame = pd.read_csv(os.path.join(processed, "memory_curves.csv"))
        ratio_col = "read_pct_rounded" if "read_pct_rounded" in frame.columns else "rd_percentage"
        power = export_power_data(frame, ratio_col, apply_smoothing)
    output = {"schema_version": 2, "curves": curves, "power": power} if power else curves
    temporary = path + ".tmp"
    with open(temporary, "w") as file:
        json.dump(output, file, separators=(",", ":"), allow_nan=False)
        file.write("\n")
    os.replace(temporary, path)
    return output


def _flex_ratio_colormaps(directories, step):
    ratios = set()
    for directory in directories:
        files = glob.glob(os.path.join(directory, "bw", "bw_*.txt"))
        files += glob.glob(os.path.join(directory, "bwlat_*.txt"))
        files += glob.glob(os.path.join(directory, "curves", "bwlat_*.txt"))
        for filename in files:
            ratio, _ = parse_filename(os.path.basename(filename))
            if ratio is not None:
                ratios.add(round(float(ratio) / float(step)) * float(step))
        if not files:
            frame, ratio_col = _aggregate_from_csv_fallback(directory, step, "perkernel")
            if frame is not None:
                ratios.update(frame[ratio_col].dropna())
    return {str(int(round(ratio))): FLEX_RATIO_COLORMAPS[index % len(FLEX_RATIO_COLORMAPS)]
            for index, ratio in enumerate(sorted(ratios, reverse=True))}


def main():
    parser = argparse.ArgumentParser(
            description="Generate memory bandwidth-latency roofline plots",
            formatter_class=argparse.ArgumentDefaultsHelpFormatter,
            )
    parser.add_argument("directories", nargs="+", help="One or more measurement directories or parent directories")
    parser.add_argument(
        "--step",
        choices=["1", "2", "4", "5", "10", "50"],
        default="1",
        help="Plotting step: plot curves in steps of 1, 2, 4, 5, 10 or 50",
    )
    parser.add_argument(
        "--progress",
        action="store_true",
        help="Ignore validity checks and plot in-progress curves",
    )
    parser.add_argument(
        "--smooth",
        action="store_true",
        help="Apply a subtle Savitzky-Golay smoothing to the plotted curves (off by default)",
    )
    parser.add_argument(
        "--dots",
        action="store_true",
        help="Plot the raw points as dots instead of connected curves; also plots "
             "write-dominant ratios (below 50:50), widening the ratio legend to 100:0-0:100",
    )
    parser.add_argument(
        "--ratio",
        type=lambda value: {int(part) for part in value.split(",") if part.strip()},
        default=None,
        help="Plot only the curves of the given read ratios, comma separated (e.g. --ratio 100 or --ratio 0,50,100)",
    )
    parser.add_argument(
        "--perkernel",
        action="store_true",
        help="Group curves by the issued read ratio instead of correcting to the measured one",
    )
    parser.add_argument("--json-power", action="store_true",
                        help="Opt in to v2 memory_curves.json with BW/latency and separate power domains; default JSON stays legacy")
    parser.add_argument("--json-only", action="store_true",
                        help="Regenerate existing processed JSON without reprocessing benchmarks or figures; all stored read mixes are retained")
    parser.add_argument(
        "--flex", action="store_true",
        help="Compare Flex splits; expands a sweep directory into its flexN datasets and writes one chart per read ratio",
    )
    parser.add_argument(
        "--mlp",
        action="store_true",
        help="Plot theoretical MLP limit equations (L1 MLP Limit and L2 MLP Limit)"
    )

    args = parser.parse_args()
    json_power = args.json_power
    if args.json_only:
        for directory in args.directories:
            regenerate_json_from_processed(directory, json_power, args.smooth and not args.dots)
        return
    configure_plot_style()

    directories = _measurement_directories(args.directories)
    if not directories:
        parser.error("no measurement directories containing plotter.txt were found")
    group_mode = "perkernel" if args.perkernel else "perread"
    if args.flex:
        expanded = []
        for directory in directories:
            children = [path for path in glob.glob(os.path.join(directory, "flex*"))
                        if os.path.isdir(path) and re.fullmatch(r"flex\d+", os.path.basename(path))]
            expanded.extend(sorted(children, key=lambda path: int(os.path.basename(path)[4:])) or [directory])
        directories = list(dict.fromkeys(expanded))
    flex_colormaps = _flex_ratio_colormaps(directories, args.step) if args.flex else {}
    ignore_guards = args.progress
    draw_dots = args.dots
    draw_lines = not draw_dots
    draw_mlp = args.mlp
    apply_smoothing = args.smooth and not args.dots
    if args.smooth and args.dots:
        print("Warning: --smooth is ignored with --dots (raw dots are never smoothed)")
    include_low_ratios = args.dots or args.flex or args.ratio is not None
    legend_rw_min = 0 if group_mode == "perkernel" or include_low_ratios else None

    datasets = []
    metric_datasets = []
    summary_list = []
    dataset_colormaps = _dataset_colormaps(directories)

    print("Processing directories...", end="", flush=True)

    for index, measuring_dir in enumerate(directories):
        print(".", end="", flush=True)
        dataset_cmap = dataset_colormaps[index]
        dfs_rw, config, summary = process_directory(
            measuring_dir,
            args.step,
            group_mode,
            dataset_cmap,
            ignore_guards=ignore_guards,
            apply_smoothing=apply_smoothing,
            include_low_ratios=include_low_ratios,
            draw_dots=draw_dots,
            json_power=json_power,
            draw_mlp=draw_mlp,
            flex_plot=args.flex, flex_colormaps=flex_colormaps,
            only_ratio=args.ratio,
        )
        if not dfs_rw:
            continue

        label = os.path.basename(os.path.normpath(measuring_dir))
        datasets.append((label, dfs_rw, config, dataset_cmap, measuring_dir))
        metric_curves = _load_metric_curves_from_processed(
            measuring_dir,
            apply_smoothing,
            include_low_ratios=include_low_ratios,
        )
        metric_curves = {metric: _select_ratios(curves, args.ratio) for metric, curves in metric_curves.items()}
        metric_datasets.append((label, metric_curves, config, dataset_cmap, measuring_dir))

        if summary:
            summary["label"] = label
            summary["dir"] = measuring_dir
            summary_list.append(summary)

    print(" Done!")

    if not datasets:
        return

    # Generate the p99/p95/p50 latency overlay per dataset using a single shared
    # Y limit across all datasets so they can be compared directly.
    overlay_max_lat = 0.0
    for _, dfs_rw, _, _, _ in datasets:
        overlay_max_lat = max(overlay_max_lat, _percentile_overlay_max_lat(dfs_rw))
    overlay_limit = max(900.0, overlay_max_lat * 1.1) if overlay_max_lat > 0 else 900.0

    for _, dfs_rw, cfg, _, measuring_dir in datasets:
        _plot_percentile_overlay(
            cfg,
            dfs_rw,
            os.path.join(measuring_dir, "processed"),
            measuring_dir,
            overlay_limit,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            legend_rw_min=legend_rw_min,
        )

    combined_power_files = []
    combined_energy_files = []
    flex_ratio_dir, flex_ratio_files = None, []
    if args.flex:
        flex_ratio_dir, flex_ratio_files = _plot_flex_ratio_outputs(
            directories,
            datasets,
            metric_datasets,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            draw_mlp=draw_mlp,
        )

    if len(datasets) > 1:
        first_dir = directories[0]
        plot_combined_curves(
            datasets,
            os.path.join(first_dir, "processed", "combined_memory_curves.pdf"),
            ignore_guards=True,
            apply_corrections=False,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            draw_mlp=draw_mlp,
            legends_output_base=os.path.join(first_dir, "processed", "combined"),
            legend_rw_min=legend_rw_min,
        )

        combined_power_files = _plot_all_available_combined(
            first_dir,
            metric_datasets,
            COMBINED_POWER_SPECS,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            legend_rw_min=legend_rw_min,
        )

        combined_energy_files = _plot_all_available_combined(
            first_dir,
            metric_datasets,
            COMBINED_ENERGY_SPECS,
            draw_dots=draw_dots,
            draw_lines=draw_lines,
            legend_rw_min=legend_rw_min,
        )

    print("\n\n===========================================================================================================")
    print("                                             PLOTTING SUMMARY")
    print("===========================================================================================================")
    print(f"{'Directory':<30} | {'Bandwidth Range (GB/s)':<25} | {'Latency Range (ns)':<25} | {'Mess Score (0-100)':<18}")
    print("-" * 107)

    for item in summary_list:
        bw_range = f"{item.get('bw_min', 0):.2f} - {item.get('bw_max', 0):.2f}"
        lat_range = f"{item.get('lat_min', 0):.1f} - {item.get('lat_max', 0):.1f}"
        mess = f"{item['mess_score']:.2f}" if item.get("mess_score") is not None else "N/A"
        print(f"{item['label']:<30} | {bw_range:<25} | {lat_range:<25} | {mess:<18}")
        rel_dir = os.path.relpath(item["dir"], os.getcwd())
        print(f"   -> {rel_dir}/processed")

    if len(datasets) > 1:
        first_dir = directories[0]
        rel_first_dir = os.path.relpath(first_dir, os.getcwd())
        print("-" * 107)
        print("Combined plot saved to:")
        print(f"   -> {rel_first_dir}/processed/combined_memory_curves.pdf")
        for filename in combined_power_files + combined_energy_files:
            print(f"   -> {rel_first_dir}/processed/{filename}")

    if flex_ratio_files:
        rel_flex_dir = os.path.relpath(flex_ratio_dir, os.getcwd())
        print("-" * 107)
        print(f"Per-ratio Flex charts saved to {rel_flex_dir}:")
        for filename in flex_ratio_files:
            print(f"   -> {filename}")

    print("===========================================================================================================\n")


if __name__ == "__main__":
    main()
