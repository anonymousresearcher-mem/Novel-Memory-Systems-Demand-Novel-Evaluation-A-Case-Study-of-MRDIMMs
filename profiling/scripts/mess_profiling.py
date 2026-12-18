#!/usr/bin/env python3
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

import argparse
import curses
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
APPS_DIR = ROOT / "profiling" / "traces"
CURVES_DIR = ROOT / "characterization" / "results"
PLOTS_DIR = ROOT / "profiling" / "plots"
PLOTTER = ROOT / "characterization" / "Mess" / "utils" / "app_plotter.py"
CAT_ORDER = ["Memory", "HPC", "AI-ML", "SPEC", "MyBenchmarks"]


def system_of(curve):
    return curve.rsplit("_", 1)[0]


def curve_type(curve):
    return curve.rsplit("_", 1)[1]


def list_curves():
    if not CURVES_DIR.is_dir():
        return []
    return sorted(
        p.name for p in CURVES_DIR.iterdir()
        if p.is_dir() and not p.name.endswith("_flex")
    )


def has_traces(directory):
    return any("raw" not in p.parts for p in directory.rglob("*.csv"))


def list_traces():
    if not APPS_DIR.is_dir():
        return []
    return sorted(
        p.relative_to(APPS_DIR)
        for p in APPS_DIR.rglob("*.csv")
        if "raw" not in p.parts
    )


def child_categories(directory):
    present = {
        p.name for p in directory.iterdir()
        if p.is_dir() and p.name != "raw" and has_traces(p)
    }
    ordered = [c for c in CAT_ORDER if c in present]
    ordered += sorted(present - set(ordered))
    return ordered


def init_curses():
    curses.curs_set(0)
    if curses.has_colors():
        curses.start_color()
        curses.use_default_colors()
        curses.init_pair(1, curses.COLOR_YELLOW, -1)


def warn_attr():
    if curses.has_colors():
        return curses.color_pair(1) | curses.A_BOLD
    return curses.A_BOLD


def put(stdscr, y, x, text, attr=0):
    h, w = stdscr.getmaxyx()
    if 0 <= y < h and 0 <= x < w - 1:
        try:
            stdscr.addnstr(y, x, text, w - x - 1, attr)
        except curses.error:
            pass


def read_key(stdscr):
    key = stdscr.getch()
    if key == 27:
        stdscr.nodelay(True)
        nxt = stdscr.getch()
        if nxt == ord("["):
            code = stdscr.getch()
            stdscr.nodelay(False)
            return {
                ord("A"): curses.KEY_UP,
                ord("B"): curses.KEY_DOWN,
                ord("C"): curses.KEY_RIGHT,
                ord("D"): curses.KEY_LEFT,
            }.get(code, -1)
        stdscr.nodelay(False)
        if nxt != -1:
            curses.ungetch(nxt)
    return key


def pick(stdscr, title, items, can_back=False, multi=False, kind="", subtitle="", validator=None, initial=None):
    query = ""
    idx = 0
    top = 0
    marked = set(initial or ()) & set(items)
    warn = ""

    while True:
        terms = query.lower().split()
        filtered = [x for x in items if all(t in x.lower() for t in terms)]
        idx = max(0, min(idx, len(filtered) - 1)) if filtered else 0

        live_warn = ""
        if multi and marked and validator:
            live_warn = validator([x for x in items if x in marked])
        active_warn = live_warn or warn

        stdscr.erase()
        h, w = stdscr.getmaxyx()
        y = 1

        put(stdscr, y, 2, title, curses.A_BOLD)
        y += 1
        if subtitle:
            put(stdscr, y, 2, subtitle, curses.A_DIM)
            y += 1

        count = f"({len(filtered)}/{len(items)})"
        selected_info = f"  [{len(marked)} selected]" if multi and marked else ""
        put(stdscr, y, 2, f"Filter: {query}_  {count}{selected_info}")
        y += 2

        hint = "↑/↓ move  "
        if multi:
            hint += "Tab select  "
        hint += "Enter confirm  Type to filter"
        hint += "  ←/Esc back" if can_back else "  Esc quit"

        footer = 2 + (1 if active_warn else 0)
        list_height = max(1, h - y - footer)
        if idx < top:
            top = idx
        elif idx >= top + list_height:
            top = idx - list_height + 1

        if not filtered:
            put(stdscr, y, 4, "(no matches)", curses.A_DIM)
        else:
            for row, item in enumerate(filtered[top : top + list_height]):
                pos = top + row
                prefix = f"[{'x' if item in marked else ' '}] " if multi else ""
                marker = "> " if pos == idx else "  "
                attr = curses.A_REVERSE if pos == idx else 0
                put(stdscr, y + row, 2, f"{marker}{prefix}{item}", attr)

        if active_warn:
            put(stdscr, h - 3, 2, active_warn, warn_attr())
        if len(filtered) > list_height:
            end = min(top + list_height, len(filtered))
            put(stdscr, h - 2, 2, f"Showing {top + 1}-{end} of {len(filtered)}", curses.A_DIM)
        put(stdscr, h - 1, 2, hint, curses.A_DIM)
        stdscr.refresh()

        key = read_key(stdscr)
        if key == curses.KEY_RESIZE:
            continue
        if key == 3:
            raise KeyboardInterrupt
        warn = ""
        if key == curses.KEY_UP:
            idx -= 1
        elif key == curses.KEY_DOWN:
            idx += 1
        elif key == curses.KEY_PPAGE:
            idx -= list_height
        elif key == curses.KEY_NPAGE:
            idx += list_height
        elif key == curses.KEY_LEFT and can_back:
            return None
        elif key == 27:
            if query:
                query = ""
                idx = top = 0
            elif can_back:
                return None
            else:
                raise KeyboardInterrupt
        elif key in (curses.KEY_BACKSPACE, 127, 8):
            query = query[:-1]
            idx = top = 0
        elif key == 9 and multi:
            if filtered:
                val = filtered[idx]
                if val in marked:
                    marked.remove(val)
                else:
                    marked.add(val)
        elif key in (10, 13, curses.KEY_ENTER):
            if multi:
                if not marked:
                    warn = f"Use Tab to select the {kind}."
                    continue
                chosen = [x for x in items if x in marked]
                if validator:
                    msg = validator(chosen)
                    if msg:
                        warn = msg
                        continue
                return chosen
            if filtered:
                return filtered[idx]
        elif 32 <= key <= 126:
            query += chr(key)
            idx = top = 0


def browse_interactive(stdscr, curves, system_filter, curve_arg):
    init_curses()
    curve_systems = {system_of(c) for c in curves}
    cur = APPS_DIR
    chosen_benches = None
    chosen_systems = None
    prev_benches = None
    prev_systems = None

    def systems_for(bench):
        return {
            p.parent.name for p in cur.glob(f"*/{bench}.csv")
            if p.parent.name in curve_systems
            and (not system_filter or p.parent.name in system_filter)
        }

    def common_systems(benches):
        sets = [systems_for(b) for b in benches]
        return sorted(set.intersection(*sets)) if sets else []

    def validate_benches(benches):
        if common_systems(benches):
            return ""
        if len(benches) == 1:
            return f"Warning: no bandwidth-latency curves found for any system where {benches[0]} was profiled."
        return "Warning: selected benchmarks do not have any system with curves in common."

    while True:
        if chosen_benches is None:
            csvs = list(cur.glob("*/*.csv"))
            rel = "" if cur == APPS_DIR else str(cur.relative_to(APPS_DIR))
            if csvs:
                benches = sorted({p.stem for p in csvs})
                title = f"{rel} > Choose benchmark(s)" if rel else "Choose benchmark(s)"
                choice = pick(
                    stdscr,
                    title,
                    benches,
                    can_back=(cur != APPS_DIR),
                    multi=True,
                    kind="benchmarks",
                    validator=validate_benches,
                    initial=prev_benches,
                )
                prev_benches = None
                if choice is None:
                    cur = cur.parent
                else:
                    chosen_benches = choice
            else:
                cats = child_categories(cur)
                title = f"{rel} > Choose a category" if rel else "Choose a benchmark category"
                choice = pick(stdscr, title, cats, can_back=(cur != APPS_DIR))
                if choice is None:
                    cur = cur.parent
                else:
                    cur = cur / choice
        elif chosen_systems is None:
            systems = common_systems(chosen_benches)
            bench_label = ", ".join(chosen_benches)
            choice = pick(
                stdscr,
                f"{bench_label} > Choose system(s)",
                systems,
                can_back=True,
                multi=True,
                kind="systems",
                subtitle="Only systems with traces for all selected benchmarks and curves are shown.",
                initial=prev_systems,
            )
            prev_systems = None
            if choice is None:
                prev_benches = chosen_benches
                chosen_benches = None
            else:
                chosen_systems = choice
        else:
            traces = [
                cur.relative_to(APPS_DIR) / s / f"{b}.csv"
                for b in chosen_benches
                for s in chosen_systems
            ]
            if curve_arg:
                return traces, curve_arg
            types = sorted({
                curve_type(c) for c in curves
                if system_of(c) in chosen_systems
            })
            bench_label = ", ".join(chosen_benches)
            sys_label = ", ".join(chosen_systems)
            choice = pick(
                stdscr,
                f"{bench_label} ({sys_label}) > Choose curve(s)",
                types,
                can_back=True,
                multi=True,
                kind="curves",
                subtitle="Flex curves are not supported yet.",
            )
            if choice is None:
                prev_systems = chosen_systems
                chosen_systems = None
            else:
                return traces, ",".join(choice)


def pick_systems_and_curves(stdscr, avail_systems, curves):
    init_curses()
    chosen_systems = None
    prev_systems = None
    while True:
        if chosen_systems is None:
            if len(avail_systems) == 1:
                chosen_systems = avail_systems
            else:
                chosen_systems = pick(
                    stdscr,
                    "Choose system(s)",
                    avail_systems,
                    can_back=False,
                    multi=True,
                    kind="systems",
                    subtitle="Only systems with traces for all selected benchmarks and curves are shown.",
                    initial=prev_systems,
                )
                prev_systems = None
        types = sorted({
            curve_type(c) for c in curves
            if system_of(c) in chosen_systems
        })
        choice = pick(
            stdscr,
            f"Choose curve(s) ({', '.join(chosen_systems)})",
            types,
            can_back=(len(avail_systems) > 1),
            multi=True,
            kind="curves",
            subtitle="Flex curves are not supported yet.",
        )
        if choice is None:
            prev_systems = chosen_systems
            chosen_systems = None
        else:
            return chosen_systems, ",".join(choice)


def match_traces(app_arg, system_filter):
    traces = list_traces()
    if not traces:
        sys.exit("No traces found. Run profile.sh first.")
    unknown = system_filter - {rel.parent.name for rel in traces}
    if unknown:
        sys.exit(f"Unknown system: {' '.join(sorted(unknown))}")
    selected = []
    for raw in app_arg.split(","):
        a = raw[:-4] if raw.endswith(".csv") else raw
        found = False
        for rel in traces:
            base = str(rel.with_suffix(""))
            app_name = rel.stem
            sys_name = rel.parent.name
            cat_part = str(rel.parent.parent) if rel.parent.parent != Path(".") else ""
            if system_filter and sys_name not in system_filter:
                continue
            candidates = {base, app_name, f"{sys_name}/{app_name}"}
            if cat_part:
                candidates.add(f"{cat_part}/{app_name}")
            if a in candidates:
                if rel not in selected:
                    selected.append(rel)
                found = True
        if not found:
            sys.exit(f"Unknown application: {a}")
    return selected


def resolve_curves(curve_arg, selected, curves):
    selected_systems = {rel.parent.name for rel in selected}
    usable = [c for c in curves if system_of(c) in selected_systems]
    if not usable:
        sys.exit("No curves from the system where the application ran. Run characterize.sh on it first.")
    resolved = []
    for raw in curve_arg.split(","):
        c = raw.rstrip("/")
        if c == "flex" or c.endswith("_flex"):
            sys.exit(f"Flex curves are not supported yet: {c}")
        matches = [u for u in usable if u == c or curve_type(u) == c]
        if not matches:
            sys.exit(f"Unknown curves for this application: {c} (available: {' '.join(usable)})")
        for m in matches:
            if m not in resolved:
                resolved.append(m)
    return resolved


def run_plotter(selected, curve_list):
    for rel in selected:
        app_name = rel.stem
        sys_name = rel.parent.name
        out_dir = PLOTS_DIR / app_name / sys_name
        for c in curve_list:
            if system_of(c) != sys_name:
                continue
            out_dir.mkdir(parents=True, exist_ok=True)
            runs = sorted((CURVES_DIR / c).rglob("plotter.txt"))
            if not runs:
                sys.exit(f"No Mess run (plotter.txt) found in {c}")
            subprocess.run(
                [
                    sys.executable,
                    str(PLOTTER),
                    "--curves", str(runs[0].parent),
                    "--profiler", str(APPS_DIR / rel),
                    "--name", app_name,
                    "--output", str(out_dir / f"{c}.pdf"),
                ],
                check=True,
            )


def main():
    parser = argparse.ArgumentParser(
        description="Browse profiled applications by category and plot them on bandwidth-latency curves."
    )
    parser.add_argument("--app", help="benchmark name, <category>/<app>, or <system>/<app> (comma list)")
    parser.add_argument("--system", help="system name(s) to plot on (comma list)")
    parser.add_argument("--curves", help="curve folder(s) or type(s), e.g. <system>_multiseq or multiseq (comma list)")
    args = parser.parse_args()

    curves = list_curves()
    if not curves:
        sys.exit("No supported curves found. Run characterize.sh first.")

    system_filter = set(args.system.split(",")) if args.system else set()
    curve_arg = args.curves

    if not args.app:
        if not has_traces(APPS_DIR):
            sys.exit("No traces found. Run profile.sh first.")
        if not sys.stdin.isatty() or not sys.stdout.isatty():
            sys.exit("Interactive mode requires a terminal. Pass --app and --curves for non-interactive use.")
        os.environ.setdefault("ESCDELAY", "25")
        selected, curve_arg = curses.wrapper(browse_interactive, curves, system_filter, curve_arg)
    else:
        selected = match_traces(args.app, system_filter)
        curve_systems = {system_of(c) for c in curves}
        avail_systems = sorted({rel.parent.name for rel in selected if rel.parent.name in curve_systems})
        if not avail_systems:
            sys.exit("No bandwidth-latency curves found for the selected application's system(s). Run characterize.sh first.")
        if not curve_arg:
            if not sys.stdin.isatty() or not sys.stdout.isatty():
                sys.exit("Interactive mode requires a terminal. Pass --curves for non-interactive use.")
            os.environ.setdefault("ESCDELAY", "25")
            chosen_systems, curve_arg = curses.wrapper(pick_systems_and_curves, avail_systems, curves)
            selected = [rel for rel in selected if rel.parent.name in chosen_systems]

    curve_list = resolve_curves(curve_arg, selected, curves)
    run_plotter(selected, curve_list)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(130)
