#!/usr/bin/env python3
# Copyright (c) 2026, The Authors
# All rights reserved.
#
# This software is part of a blind review submission and is provided
# solely for review purposes, including reproducing the results of the
# submission. It may not be copied, modified, or distributed without
# the explicit permission of the authors.

import argparse
import csv
import curses
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "profiling" / "scripts"))
from mess_profiling import CAT_ORDER, curve_type, init_curses, pick, system_of  # noqa: E402

TRACES_DIR = ROOT / "prediction" / "traces"
CURVES_DIR = ROOT / "prediction" / "curves"
CPUS_DIR = ROOT / "prediction" / "systems"
PLOTS_DIR = ROOT / "prediction" / "plots"
RUN_PROFET = ROOT / "prediction" / "scripts" / "run_profet.py"


def is_app(directory):
    return (directory / "bw.csv").is_file()


def list_apps():
    """Application traces, as paths <category>/<system>/<app> relative to TRACES_DIR."""
    if not TRACES_DIR.is_dir():
        return []
    return sorted(p.parent.relative_to(TRACES_DIR) for p in TRACES_DIR.rglob("bw.csv"))


def list_curves():
    return sorted(p.stem for p in CURVES_DIR.glob("*.json")) if CURVES_DIR.is_dir() else []


def list_cpus():
    return sorted(p.stem for p in CPUS_DIR.glob("*.json")) if CPUS_DIR.is_dir() else []


def child_categories(directory):
    present = {
        p.name for p in directory.iterdir()
        if p.is_dir() and any(p.rglob("bw.csv"))
    }
    ordered = [c for c in CAT_ORDER if c in present]
    return ordered + sorted(present - set(ordered))


def base_curves(system, curves):
    """Curves measured on the system (not derived ones, e.g. with extend_curves.sh)."""
    return [c for c in curves if system_of(c) == system]


def common_systems(apps, curves, system_filter=()):
    """Systems with traces for all the given apps (relative paths) and curves to predict from."""
    sets = []
    for name in {a.name for a in apps}:
        sets.append({
            a.parent.name for a in apps if a.name == name
            if base_curves(a.parent.name, curves)
            and (not system_filter or a.parent.name in system_filter)
        })
    return sorted(set.intersection(*sets)) if sets else []


def browse_interactive(stdscr, curves, cpus, args):
    """Menus: benchmark(s) > system > baseline curves > target curves > CPU configuration."""
    init_curses()
    system_filter = set(args.system.split(",")) if args.system else set()
    cur = TRACES_DIR
    state = {}
    prev = {}
    shown = []  # steps whose menu was shown, to know if going back is possible
    steps = ["system", "base", "target", "cpu"]
    step = "apps" if not args.app else "system"
    if args.app:
        state["apps"] = match_apps(args.app, system_filter)

    def apps_here(names):
        return [p.relative_to(TRACES_DIR) for n in names for p in cur.glob(f"*/{n}") if is_app(p)]

    def validate_apps(names):
        if common_systems(apps_here(names), curves, system_filter):
            return ""
        if len(names) == 1:
            return f"Warning: no curves found for any system where {names[0]} was profiled (run characterize.sh --cpu=<cpu> there)."
        return "Warning: selected benchmarks do not have any system with curves in common."

    while True:
        if step == "apps":
            app_dirs = [p for p in cur.glob("*/*") if p.is_dir() and is_app(p)]
            rel = "" if cur == TRACES_DIR else str(cur.relative_to(TRACES_DIR))
            if app_dirs:
                names = sorted({p.name for p in app_dirs})
                choice = pick(
                    stdscr, f"{rel} > Choose benchmark(s)" if rel else "Choose benchmark(s)", names,
                    can_back=(cur != TRACES_DIR), multi=True, kind="benchmarks",
                    validator=validate_apps, initial=prev.pop("apps", None),
                )
                if choice is None:
                    cur = cur.parent
                else:
                    state["apps"] = apps_here(choice)
                    prev["apps"] = choice
                    step = "system"
            else:
                cats = child_categories(cur)
                title = f"{rel} > Choose a category" if rel else "Choose a benchmark category"
                choice = pick(stdscr, title, cats, can_back=(cur != TRACES_DIR))
                if choice is None:
                    cur = cur.parent
                else:
                    cur = cur / choice
            continue

        back = {"system": "apps", "base": "system", "target": "base", "cpu": "target"}[step]
        going_back = prev.pop(f"{step}_back", False)
        label = ", ".join(sorted({a.name for a in state["apps"]}))
        if step == "system":
            options = common_systems(state["apps"], curves, system_filter)
            if not options:
                sys.exit("No curves to predict from for the system(s) where the application was profiled. "
                         "Run characterization/scripts/characterize.sh --cpu=<cpu> on it first.")
            title = f"{label} > Choose the system where it ran"
            subtitle = "Only systems with traces for all selected benchmarks and curves are shown."
        elif step == "base":
            options = [curve_type(c) for c in base_curves(state["system"], curves)]
            if args.base:
                options = [o for o in options if args.base in (o, f"{state['system']}_{o}")]
            title = f"{label} ({state['system']}) > Choose the baseline curves"
            subtitle = "Bandwidth-latency curves of the system where the application ran."
        elif step == "target":
            base = f"{state['system']}_{state['base']}"
            options = [c for c in curves if c != base]
            if args.target:
                options = [c for c in options if c == Path(args.target).stem]
            title = f"{label} ({base}) > Choose the target curves"
            subtitle = "Memory system to predict the performance on."
        else:
            options = cpus
            if args.cpu:
                options = [c for c in options if c == Path(args.cpu).stem]
            title = f"{label} ({state['system']}) > Choose the CPU configuration"
            subtitle = "CPU parameters in prediction/systems/<cpu>.json (the CPU where the application ran)."

        if not options:
            sys.exit(f"No {step} options left for {label}.")
        if len(options) == 1:
            choice = options[0]
        else:
            initial = prev.pop(step, None)
            earlier = steps[:steps.index(step)]
            can_back = not args.app or any(s in shown for s in earlier)
            choice = pick(stdscr, title, options, can_back=can_back, subtitle=subtitle,
                          initial=[initial] if initial else None)
            if step not in shown:
                shown.append(step)
        if choice is None or (len(options) == 1 and going_back):
            if back == "apps" and args.app:
                raise KeyboardInterrupt
            prev[f"{back}_back"] = True
            step = back
            continue
        state[step] = choice
        prev[step] = choice
        step = {"system": "base", "base": "target", "target": "cpu", "cpu": None}[step]
        if step is None:
            apps = [a for a in state["apps"] if a.parent.name == state["system"]]
            return apps, f"{state['system']}_{state['base']}", state["target"], state["cpu"]


def cat_sort_key(rel):
    top = rel.parts[0]
    return (CAT_ORDER.index(top) if top in CAT_ORDER else len(CAT_ORDER), str(rel))


def match_apps(app_arg, system_filter):
    apps = sorted(list_apps(), key=cat_sort_key)
    if not apps:
        sys.exit("No prediction traces found. Run profiling/scripts/profile.sh first.")
    selected = []
    for a in app_arg.split(","):
        a = a.rstrip("/")
        found = False
        for rel in apps:
            sys_name = rel.parent.name
            cat_part = str(rel.parent.parent)
            if system_filter and sys_name not in system_filter:
                continue
            if (
                a.lower() == "all"
                or a == cat_part
                or cat_part.startswith(f"{a}/")
                or a in {str(rel), rel.name, f"{sys_name}/{rel.name}", f"{cat_part}/{rel.name}"}
            ):
                if rel not in selected:
                    selected.append(rel)
                found = True
        if not found:
            sys.exit(f"Unknown application: {a}")
    return selected


def measured_cpi(trace_dir):
    """Measured CPI (total cycles / total instructions across sockets) of a trace."""
    totals = {}
    for metric in ("cycles", "instructions"):
        with open(trace_dir / f"{metric}.csv", newline="") as f:
            reader = csv.reader(f)
            header = next(reader)
            cols = [i for i, h in enumerate(header) if h != "time"]
            totals[metric] = sum(float(row[i]) for row in reader if row for i in cols)
    return totals["cycles"] / totals["instructions"]


def target_cpis(apps, base_system, target_curve):
    """Measured CPI on the target system, if all selected apps have traces there."""
    target_system = system_of(target_curve)
    if target_system == base_system:
        return {}
    cpis = {}
    for a in apps:
        tdir = TRACES_DIR / a.parent.parent / target_system / a.name
        if not ((tdir / "cycles.csv").is_file() and (tdir / "instructions.csv").is_file()):
            return {}
        cpis[a.name] = measured_cpi(tdir)
    return cpis


def resolve(args, curves, cpus):
    """Non-interactive selection from --app, --system, --base, --target and --cpu."""
    system_filter = set(args.system.split(",")) if args.system else set()
    known = {a.parent.name for a in list_apps()}
    if system_filter - known:
        sys.exit(f"Unknown system: {' '.join(sorted(system_filter - known))} (available: {' '.join(sorted(known))})")
    apps = match_apps(args.app, system_filter)
    systems = common_systems(apps, curves, system_filter)
    if not systems:
        sys.exit("No curves to predict from for the system(s) where the application was profiled. "
                 "Run characterization/scripts/characterize.sh --cpu=<cpu> on it first.")
    if len(systems) > 1:
        sys.exit(f"The application was profiled on several systems, choose one with --system: {' '.join(systems)}")
    system = systems[0]
    bases = base_curves(system, curves)
    base = [c for c in bases if args.base in (c, curve_type(c))]
    if len(base) != 1:
        sys.exit(f"Choose the baseline curves with --base: {' '.join(curve_type(c) for c in bases)}")
    target = Path(args.target).stem
    if target not in curves or target == base[0]:
        sys.exit(f"Choose the target curves with --target: {' '.join(c for c in curves if c != base[0])}")
    cpu = Path(args.cpu).stem if args.cpu else (cpus[0] if len(cpus) == 1 else None)
    if cpu not in cpus:
        sys.exit(f"Choose the CPU configuration with --cpu: {' '.join(cpus)}")
    return [a for a in apps if a.parent.name == system], base[0], target, cpu


def run_profet(apps, base, target, cpu, app_arg=None):
    system = system_of(base)
    run_name = f"{curve_type(base)}_to_{target}"
    cpis = target_cpis(apps, system, target)
    cmd = [
        sys.executable, str(RUN_PROFET), "",
        str(CPUS_DIR / f"{cpu}.json"),
        str(CURVES_DIR / f"{base}.json"),
        "--mem-target", str(CURVES_DIR / f"{target}.json"),
        "-w",
    ]
    print(f"Predicting {len(apps)} benchmarks (profiled on {system})" if len(apps) > 5
          else f"Predicting {', '.join(a.name for a in apps)} (profiled on {system})")
    print(f"  from {base}\n  to   {target}\n  CPU  {cpu}")
    if cpis:
        print(f"  comparing with measured traces on {system_of(target)}")
    print("Running PROFET (it can take a minute per application)...\n", flush=True)

    with tempfile.TemporaryDirectory() as tmp:
        if cpis:
            target_dir = Path(tmp) / "target"
            target_dir.mkdir()
            lines = ["# Measured CPI: total cycles / total instructions of each trace\n", "benchmark CPI\n"]
            for name, cpi in cpis.items():
                quoted = f'"{name}"' if any(c.isspace() for c in name) else name
                lines.append(f"{quoted} {cpi}\n")
            (target_dir / "average_cpi.csv").write_text("".join(lines))
            cmd += ["--app_target", str(target_dir)]

        if len(apps) == 1:
            out_dir = PLOTS_DIR / apps[0].name / system / run_name
            out_dir.mkdir(parents=True, exist_ok=True)
            cmd[2] = str(TRACES_DIR / apps[0])
            cmd += ["-p", str(out_dir)]
            output = stream(cmd)
        else:
            # PROFET benchmark mode: one folder with the selected applications, in order
            names = [a.name for a in apps]
            all_on_sys = {a.name for a in list_apps() if a.parent.name == system}
            if set(names) == all_on_sys:
                label = "all"
            elif app_arg and "," not in app_arg and ".." not in app_arg and len(names) > 3:
                label = app_arg.strip("/").replace("/", "_")
            elif len(names) <= 3:
                label = "+".join(names)
            else:
                label = f"{names[0]}+{len(names) - 1}_more"
            out_dir = PLOTS_DIR / "benchmarks" / label / system / run_name
            out_dir.mkdir(parents=True, exist_ok=True)
            bench_dir = Path(tmp) / "benchmarks"
            bench_dir.mkdir()
            for a in apps:
                (bench_dir / a.name).symlink_to(TRACES_DIR / a)
            order = Path(tmp) / "order.txt"
            order.write_text("".join(f"{n}\n" for n in names))
            cmd[2] = str(bench_dir)
            cmd += ["-b", "--order", str(order), "-p", str(out_dir)]
            output = stream(cmd)

    (out_dir / "results.txt").write_text(output)
    print(f"\nResults saved in {out_dir.relative_to(ROOT)}/")


def stream(cmd):
    """Run PROFET, printing its output as it comes, and return the output."""
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lines = []
    for line in proc.stdout:
        print(line, end="", flush=True)
        lines.append(line)
    if proc.wait() != 0:
        sys.exit("PROFET failed.")
    return "".join(lines)


def main():
    parser = argparse.ArgumentParser(
        description="Predict the performance of profiled applications on another memory system with PROFET."
    )
    parser.add_argument("--app", help="benchmark name, <category>, <category>/<app>, <system>/<app>, or 'all' (comma list)")
    parser.add_argument("--system", help="system where the application ran (if profiled on several)")
    parser.add_argument("--base", help="baseline curves of that system, e.g. multiseq")
    parser.add_argument("--target", help="target curves, a name from prediction/curves/")
    parser.add_argument("--cpu", help="CPU configuration, a name from prediction/systems/")
    args = parser.parse_args()

    curves = list_curves()
    if not curves:
        sys.exit("No curves found in prediction/curves. Run characterization/scripts/characterize.sh --cpu=<cpu> first.")
    cpus = list_cpus()
    if not cpus:
        sys.exit("No CPU configuration found in prediction/systems. Add one, e.g. a copy of graniterapids.json.")

    missing = [f"--{o}" for o in ("app", "base", "target") if not getattr(args, o)]
    if not args.cpu and len(cpus) > 1:
        missing.append("--cpu")
    if not missing:
        selection = resolve(args, curves, cpus)
    else:
        if not list_apps():
            sys.exit("No prediction traces found. Run profiling/scripts/profile.sh first.")
        if not sys.stdin.isatty() or not sys.stdout.isatty():
            sys.exit(f"Interactive mode requires a terminal. For non-interactive use, also pass {' '.join(missing)}.")
        os.environ.setdefault("ESCDELAY", "25")
        selection = curses.wrapper(browse_interactive, curves, cpus, args)
    run_profet(*selection, app_arg=args.app)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(130)
