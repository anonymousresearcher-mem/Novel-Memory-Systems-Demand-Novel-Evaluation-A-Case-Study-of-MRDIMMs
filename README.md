# Novel Memory Systems Demand Novel Evaluation: A Case Study of MRDIMMs

Anonymous authors

## Setup

```bash
git clone https://github.com/anonymousresearcher-mem/Novel-Memory-Systems-Demand-Novel-Evaluation-A-Case-Study-of-MRDIMMs.git
cd Novel-Memory-Systems-Demand-Novel-Evaluation-A-Case-Study-of-MRDIMMs
```

Requirements: Linux with `perf` access (`kernel.perf_event_paranoid` ≤ 0), `gcc`/`g++` (C++17 with OpenMP), `make`, `numactl`, `taskset`, and Python 3 with the Mess plotting packages. Mess is built automatically on first use.

```bash
pip install -r characterization/Mess/utils/requirements.txt
```

## Reproduce the paper profiles

The repository includes the paper data for the Intel Xeon 6980P server:

- Curves in `characterization/results/`, sequential (`multiseq`) and random:
  - MRDIMMs: `intel_xeon_6980p_ddr5_8800_12ch_{multiseq,random}`
  - RDIMMs: `intel_xeon_6980p_ddr5_6400_12ch_{multiseq,random}`
- Traces in `profiling/traces/`, organized by benchmark category (`Memory/`, `HPC/`, `AI-ML/`, `SPEC/SPEC2017/`, `SPEC/SPEC2026/`), with per-system folders `intel_xeon_6980p_ddr5_{8800,6400}_12ch/` inside each.

To plot the combined RDIMM and MRDIMM characterization curves (bandwidth–latency and power):

```bash
python3 characterization/Mess/utils/plotter.py \
    characterization/results/intel_xeon_6980p_ddr5_6400_12ch_multiseq/multisequential \
    characterization/results/intel_xeon_6980p_ddr5_8800_12ch_multiseq/multisequential
```

To plot an application profile on the curves (for example, BenchFFT on the MRDIMM and RDIMM curves):

```bash
./profiling/scripts/mess_profiling.py --app=BenchFFT_pocketfft_concurrent \
    --curves=intel_xeon_6980p_ddr5_8800_12ch_multiseq,intel_xeon_6980p_ddr5_6400_12ch_multiseq
```

Run `./profiling/scripts/mess_profiling.py` without options to browse benchmarks interactively with arrow keys and live search filtering.

## Reproduce the paper predictions

PROFET (`prediction/profet/`) predicts the performance of an application on a target memory system from its trace on a baseline system and the bandwidth-latency curves of both. The inputs for the Intel Xeon 6980P are in `prediction/`:

- Traces in `prediction/traces/`, with the same categories and benchmark names as the profiling traces (`intel_xeon_6980p_ddr5_{8800,6400}_12ch/` inside each category).
- Curves in `prediction/curves/` (in PROFET format: MB/s, CPU cycles): sequential (`multiseq`) and random curves for MRDIMM-8800 and RDIMM-6400, plus the projected MRDIMM-12800 curves (`intel_xeon_6980p_ddr5_12800_12ch_multiseq.json`).
- CPU configuration in `prediction/systems/graniterapids.json`.

MRDIMM 8800 to MRDIMM 12800 (projected):

```bash
./prediction/scripts/predict.py --app=all --system=intel_xeon_6980p_ddr5_8800_12ch \
    --base=multiseq --target=intel_xeon_6980p_ddr5_12800_12ch_multiseq --cpu=graniterapids
```

RDIMM 6400 to MRDIMM 8800, automatically compared with the measured CPI on MRDIMM 8800:

```bash
./prediction/scripts/predict.py --app=all --system=intel_xeon_6980p_ddr5_6400_12ch \
    --base=multiseq --target=intel_xeon_6980p_ddr5_8800_12ch_multiseq --cpu=graniterapids
```

Replace `--app=all` with a category (e.g. `--app=Memory`) or a benchmark (e.g. `--app=STREAM_scalar_triad`) to run a subset, or run `./prediction/scripts/predict.py` without options to choose interactively with the same menus as `mess_profiling.py`. For multi-benchmark runs, the predicted IPC change of each benchmark is saved in `<output folder>/results_IPC.csv`, with the measured change and the estimation error when target traces are available (the paper reports the geometric mean of per-benchmark estimation errors, printed as `Geomean IPC Estimation Error`).

## Profile your own system

### 1. Measure the bandwidth-latency curves

```bash
./characterization/scripts/characterize.sh            # sequential curves
./characterization/scripts/characterize.sh --random   # random curves
./characterization/scripts/characterize.sh --flex     # mixed sequential/random curves
```

A full run takes a few hours (about 3 h on a 2-socket Xeon). Add `--power` to also measure power. Curves are saved in `characterization/results/<system>_<curves>/`, where `<system>` names the CPU and memory (type, speed, channels) detected by Mess, e.g. `intel_xeon_platinum_8568cxl_ddr5_4800_8ch`.

To also predict performance (step 4), first describe the CPU in `prediction/systems/<cpu>.json` (copy `graniterapids.json`) and add `--cpu=<cpu>`: the curves are then also saved in PROFET format in `prediction/curves/<system>_<curves>.json`. For curves already measured, run `./prediction/scripts/make_curves.sh characterization/results/<system>_<curves> <cpu>`. The CPU parameters are:

| Parameter | Meaning | Xeon 6980P |
|---|---|---|
| `Frequency` | Core frequency while running the applications, in GHz. It converts the curves' latencies from ns to cycles (`make_curves.sh`), so use the same CPU configuration for the curves and the prediction. | 3.18 |
| `Ins_ROB` | Reorder buffer size, in instructions | 512 |
| `IPC_max` | Maximum instructions per cycle of a core | 6 |
| `MSHR` | Outstanding L1 data cache misses per core (miss status holding registers) | 16 |
| `Lat_LLC` | Last-level cache hit latency, in cycles | 60 |

### 2. Profile an application

```bash
./profiling/scripts/profile.sh ./my_app --my-args
```

The trace is named after the application file, pass `--name=<name>` first to choose another name (e.g. for `python3 my_script.py` or `mpirun ...`).

Memory bandwidth is sampled every 50 ms with `perf` (using Intel x86 core events and the memory counters Mess detects for the platform). The trace is saved in `profiling/traces/MyBenchmarks/<system>/<app>.csv`, in the format that Mess profiler accepts. The same run also saves the trace for prediction in `prediction/traces/MyBenchmarks/<system>/<app>/`.

### 3. Plot the application on the curves

```bash
./profiling/scripts/mess_profiling.py
```

Browse benchmarks by category (`Memory`, `HPC`, `AI-ML`, `SPEC`, and `MyBenchmarks`), type to filter, use `Tab` to select one or more benchmarks, systems, and curves, and press `Enter` to confirm. Only systems where all selected benchmarks have traces and bandwidth-latency curves are offered (profiling and performance prediction on flex curves is not supported yet). To skip the menus, pass the application and curves directly:

```bash
./profiling/scripts/mess_profiling.py --app=my_app --curves=<system>_<curves>
```

Options `--app`, `--system`, and `--curves` accept comma lists (e.g. `--app=app1,app2`), and each application is plotted on the given curves of its own system. To disambiguate an application profiled in multiple categories or systems, pass `--app=<category>/my_app`, `--app=<system>/my_app`, or `--system=<system>`. Plots are made with Mess `utils/app_plotter.py` and saved in one folder per application, `profiling/plots/<app>/<system>/<curves>.{pdf,png}`, with the per-sample latencies in a `.csv` next to them.

### 4. Predict the performance on another memory system

```bash
./prediction/scripts/predict.py
```

Choose the benchmarks, its baseline system and curves, the target curves (any curves in `prediction/curves/`), and the CPU configuration. To skip the menus, pass them directly:

```bash
./prediction/scripts/predict.py --app=my_app --base=multiseq --target=<system>_<curves> --cpu=<cpu>
```

Results (IPC and CPI on both memory systems) are printed and saved in `prediction/plots/<app>/<system>/<base>_to_<target>/`, with a plot of the application on both curves. With several benchmarks, PROFET saves `results_IPC.csv`, the IPC/CPI bar plots, and each benchmark's curve projection (`curves/<app>.pdf`) in `prediction/plots/benchmarks/<benchmarks>/<system>/<base>_to_<target>/` (with measured change and estimation error whenever target traces exist). 

To predict on a memory system that is not available, `./prediction/scripts/make_curves.sh --scale-to <MT/s> characterization/results/<system>_<curves> <cpu>` projects the curves to another memory speed (or use `extend_curves.sh` for a percentage increase). Feel free to manually craft your own bandwidth-latency curves by characterizing a new system, or hand-writing your own curves.

To run PROFET directly without `predict.py` (using the same Python environment from Setup), run it from `prediction/`:

```bash
cd prediction
mkdir -p results_8800_to_12800
# Single benchmark or a category folder (-b)
./scripts/run_profet.py -b -w traces/Memory/intel_xeon_6980p_ddr5_8800_12ch \
    systems/graniterapids.json curves/intel_xeon_6980p_ddr5_8800_12ch_multiseq.json \
    --mem-target curves/intel_xeon_6980p_ddr5_12800_12ch_multiseq.json -p results_8800_to_12800
```

Pass `--app_target <dir>` (a folder containing `average_cpi.csv`, which `predict.py` generates automatically when target traces exist) to also save measured changes and estimation errors in `<output folder>/results_IPC.csv`. On legacy environments matching `prediction/profet/requirements.txt`, `PYTHONPATH=profet/src python3 -m profet.run` can be used with the same arguments.
