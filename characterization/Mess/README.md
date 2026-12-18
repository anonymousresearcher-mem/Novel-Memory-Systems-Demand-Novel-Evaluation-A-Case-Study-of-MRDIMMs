<!--
Copyright (c) 2026, The Authors
All rights reserved.

This software is part of a blind review submission and is provided
solely for review purposes, including reproducing the results of the
submission. It may not be copied, modified, or distributed without
the explicit permission of the authors.
-->

<div align="center">
  <img src="doc/logos/512_mess_white.png" alt="Mess Benchmark Logo" width="180">
  <h1>Mess Benchmark</h1>
  <p><strong>A multiplatform benchmark designed to provide a holistic, detailed, and close-to-hardware view of memory system performance through bandwidth-latency curves.</strong></p>
  <p>
    <img src="https://img.shields.io/badge/Version-2.1.0-blue" alt="Version">
  </p>
</div>

> **Blind review submission.** This repository is the code artifact
> accompanying a submission under blind review. It is provided by the
> authors for review purposes only; see [LICENSE](LICENSE). Contact
> information is withheld for the duration of the review process.

## Table of Contents

- [Motivation](#motivation)
- [Tools Included](#tools-included)
- [Key Features](#key-features)
- [Architecture Support](#architecture-support)
  - [System Availability](#system-availability)
  - [Instruction Sets and GPUs](#instruction-sets-and-gpus)
- [Installation](#installation)
  - [Contents](#contents)
  - [Dependencies](#dependencies)
    - [Linux](#linux)
    - [macOS](#macos)
    - [Windows](#windows)
  - [Build](#build)
  - [Verification](#verification)
- [Quick Start](#quick-start)
- [Common Workflows](#common-workflows)
- [Mess Profiler](#mess-profiler)
- [Plotter-Parser](#plotter-parser)
- [Troubleshooting](#troubleshooting)

---

## Motivation

Traditional memory benchmarks report isolated metrics such as peak bandwidth or idle latency, which often fail to capture how memory systems behave under realistic workloads. **Mess** (Memory Stress) addresses this limitation by characterizing memory performance through **bandwidth-latency curves** that cover the full range of memory traffic intensity, from unloaded to fully saturated.

This approach reveals critical insights:

- Memory writes degrade performance significantly compared to reads
- Systems typically saturate at 70-90% of theoretical maximum bandwidth
- Latency ranges from 85-130ns when idle to 200-600ns+ under saturation

These ranges are illustrative; measured values depend on the system and memory configuration.

Mess provides a holistic, close-to-hardware view of memory system behavior, enabling researchers and engineers to understand real-world performance characteristics that standard benchmarks miss.

---

## Tools Included

Mess provides an integrated workflow for memory system characterization, from benchmarking to application profiling:

- **Mess Benchmark**: Characterizes your memory system by generating bandwidth-latency curves that reveal how it behaves under varying load.
- **Mess Profiler**: Automates counter discovery and runs profiling tools (`perf`, `likwid`, etc.) with the correct configuration, ensuring application measurements align with benchmark data.
- **Plotter-Parser**: Generates publication-quality plots as well as CSV and JSON files containing the parsed bandwidth-latency curves.
- **Traffic Generator**: The low-level engine that generates precise memory traffic patterns at the assembly level. Can also be used independently for custom microbenchmarks.

---

## Key Features

| Feature | Description | Options |
| --- | --- | --- |
| Bandwidth-latency curves | Full characterization from idle to saturation for any read/write mix, with adaptive point selection | `--ratio`, `--tier`, `--point-count` |
| Traffic patterns | MultiSequential and Random traffic, measured independently | `--multiseq`, `--random` |
| Mixed traffic (Flex) | Splits the traffic cores, or GPU SMs, between MultiSequential and Random traffic, for one split or a full sweep | `--flex` |
| CPU and GPU support | x86-64, ARM, Power and RISC-V CPUs, and NVIDIA GPUs with configurable access policies | `--gpu`, `--gpu-seq`, `--gpu-rand` |
| Power and energy | CPU, memory and system power and energy for every measured point (Linux) | `--power` |
| Latency measurement | Pointer chasing, or hardware instruction sampling with Intel PEBS and Arm SPE | `--inst-lat` |
| Memory placement | NUMA binding and core selection to compare local, remote, HBM and CXL memory | `--bind`, `--cores`, `--total-cores` |
| Counter backends | `perf`, LIKWID, Intel PCM, VTune, AMD uProf and Apple IOReport, with optional extra counters | `--measurer`, `--add-counters` |
| Application profiling | Profiles applications with the same counters, so their behavior can be placed on the curves | `mess-profiler` |
| Plots and data | Publication-quality figures and CSV/JSON curves, including power and Flex comparisons | `utils/plotter.py` |

The complete list of options is available with `./build/bin/mess --help`.

---

## Architecture Support

Mess can characterize memory systems in consumer laptops and desktops, workstations,
and servers. Availability depends on both the operating system and access to
bandwidth counters for the processor. ISA support alone does not guarantee that a
complete bandwidth-latency curve can be measured.

### System Availability

| System | Availability | Bandwidth backend / requirements |
| --- | --- | --- |
| Linux PCs, workstations and servers | Available on supported CPUs | `perf`, LIKWID, Intel PCM or VTune; requires accessible counters for the CPU and memory system |
| Apple Silicon Macs (M-series) | Available | IOReport reads Apple memory-controller counters; Xcode Command Line Tools required |
| Intel Macs running macOS | Unavailable for bandwidth-latency curves | No macOS bandwidth-counter backend for Intel CPUs |
| Windows PCs and workstations (Intel/AMD x86-64) | Available with vendor tools | Intel VTune or the Intel client IMC backend, or AMD uProf; Administrator access required |
| Linux RISC-V systems | Partial / WIP | Kernel generation and latency support are implemented; bandwidth measurement remains pending |

Platform-specific limits:

- **Linux**: Instruction-latency sampling requires a supported PEBS/SPE CPU and
  access to its sampling events. NUMA memory binding uses `--bind`. Power
  measurement (`--power`) reads powercap/RAPL, hwmon, lm-sensors, IPMI or perf
  energy events, whichever the system exposes.
- **macOS**: `--bind`, `--inst-lat`, `--add-counters` and `--power` are unavailable.
- **Windows**: `--bind`, `--inst-lat`, `--add-counters` and `--power` are unavailable.
  Backends are implemented, but native Windows driver and curve validation
  remains pending.

### Instruction Sets and GPUs

Available modes depend on the hardware.

| Architecture | ISA / API | Notes |
| --- | --- | --- |
| x86-64 CPUs | SCALAR, SSE2, AVX, AVX2, AVX-512 | Intel and AMD; vector modes require the corresponding CPU features |
| ARM CPUs | SCALAR, NEON, SVE | Apple Silicon, Neoverse, Graviton, A64FX and other supported ARM systems; SVE modes require SVE-capable hardware |
| Power-PC CPUs | VSX, VMX | Power8 and newer on Linux |
| RISC-V CPUs | SCALAR, RVV | Partial / WIP; bandwidth measurement is not yet available |
| CUDA-capable NVIDIA GPUs | CUDA | Run with `--gpu`; requires the NVIDIA driver and CUDA Toolkit 12.6+ (`nvcc`, CUPTI) |
| Other GPU vendors | — | Backend support is not yet available |

---

## Installation

### Contents

This artifact contains the complete Mess source tree. No submodules or
additional downloads are required to build it.

For the desktop interface and installer information, see the notes provided
with the submission. The instructions below cover building and running the CLI.

### Dependencies

#### Linux

Core requirements:

- **C++17 compiler**: GCC 9+ (recommended), Clang 10+, Intel OneAPI (ICX), AOCC
- **numactl**: Required for NUMA memory binding
- **taskset**: Core pinning (preferred, part of `util-linux`)
- **perf**: Recommended counter backend (`linux-tools-common`)
- **CMake 3.21+**: Required for CMake builds; the Linux `make` build does not need it
- **Python 3**: Plotting utilities

To run the NVIDIA GPU benchmark with `--gpu`, install the NVIDIA driver, CUDA
Toolkit 12.6 or newer (including `nvcc` and CUPTI). Mess compiles the GPU
kernels at runtime and reads DRAM counters in-process through CUPTI. GPUs before
Volta (including Pascal GTX 10-series) use the legacy CUPTI Event/Metric APIs;
Volta and newer use the CUPTI range profiler. For pre-Volta GPUs, use CUDA 12.6–12.9,
since CUDA 13 removes the legacy APIs. Extra counters on these GPUs use legacy
metric or event names, such as `dram_read_bytes` or `dram_read_transactions`;
list them with `nvprof --query-metrics` or `nvprof --query-events`.

GPU performance counters require administrator access unless the NVIDIA driver
is configured with `NVreg_RestrictProfilingToAdminUsers=0`.

GPU workload definition 2 uses line-coalesced, dependent Sequential loads. Set
`--gpu-seq=sector:independent` to select sector accesses with independent loads;
append `:full` to a sector policy to write all 32 bytes per thread. Workload
version, access granularity, load dependency and store width are saved in
`plotter.txt`, so curves made with different policies can be identified. Use a
fresh `--folder` when changing policies or comparing with older GPU results;
Mess rejects relabelling an existing dataset with a different workload.
Random defaults to sector accesses with independent loads. `--gpu-rand` accepts
the same policy syntax. For example:

```bash
./build/bin/mess --gpu --flex=0,16 --ratio=100 --gpu-seq=sector:dependent --gpu-rand=line:dependent
```

Older GPU curves used different defaults; compare the recorded policies rather
than treating the directory name as a complete workload description.

Ensure perf access:

```bash
cat /proc/sys/kernel/perf_event_paranoid
echo 0 | sudo tee /proc/sys/kernel/perf_event_paranoid
```

Huge pages are recommended for more accurate measurements:

```bash
echo 1024 | sudo tee /proc/sys/vm/nr_hugepages
```

> Even without huge pages, Mess automatically compensates for page walk latency.

#### macOS

Core requirements:

- **Apple Silicon**: M-series Mac required; bandwidth is read from the Apple memory controller through IOReport, and Intel Macs have no counter backend
- **Xcode Command Line Tools**: Apple Clang (C++17) plus the CoreFoundation and IOKit frameworks
- **CMake 3.21+**: Only for the `macos-cmake` preset, the `make` build does not need it
- **Python 3**: Plotting utilities

```bash
xcode-select --install
brew install cmake python3
```

No counter setup is needed: Mess reads `/usr/lib/libIOReport.dylib` directly, so
there is no driver to install and no elevated prompt to open.

#### Windows

Core requirements:

- **MSYS2**: UCRT64 toolchain ([msys2.org](https://www.msys2.org/))
- **CMake 3.21+**: Required by CMake and the Make compatibility commands
- **Python 3**: Plotting utilities
- **Ninja**: Generator used by that preset
- **Intel VTune, AMD uProf, or the Intel PCM driver**: Counter backend (see below)

Install the toolchain from an MSYS2 shell:

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake ninja
```

Windows exposes no memory-bandwidth counter to normal programs, so Mess reads
one through a vendor tool and its kernel driver. **Install the tool for your CPU,
then always run Mess from an Administrator prompt**.

| Your CPU | Tool to install |
| --- | --- |
| AMD | [AMD uProf](https://www.amd.com/en/developer/uprof.html), with bandwidth collection support for your CPU |
| Intel | [Intel VTune Profiler](https://www.intel.com/content/www/us/en/developer/tools/oneapi/vtune-profiler-download.html), where memory-bandwidth counters are supported |
| Intel client CPUs (IMC fallback) | [Intel PCM](https://github.com/intel/pcm) `msr.sys` driver with physical-memory mapping support; Mess uses `--measurer=imc` |

Mess automatically selects the available backend with `--measurer=auto`.
The Intel client IMC backend does not support Xeon/server memory controllers.
The `--measurer=pcm` CLI backend is unavailable on Windows.

### Build

#### Linux & macOS

```bash
make
make install
```

Binaries are generated in `build/bin/`:

- `mess` — Core benchmark
- `mess-profiler` — Memory bandwidth profiler
- `generate_code` — Kernel generator; `make install` runs it to emit the traffic generator

Generated traffic-generator binaries are placed alongside `mess` in `build/bin/`:

- `traffic_gen_multiseq.x` — Standalone traffic generation tool
- `traffic_gen_rand.x` — Random-access traffic generation tool

Optional PATH setup:

```bash
export PATH=$PATH:$(pwd)/build/bin
```

#### Windows

```powershell
$env:PATH="C:\msys64\ucrt64\bin;$env:PATH"
cmake --preset windows-mingw
cmake --build --preset windows-mingw
build\cmake\windows-mingw\bin\Release\generate_code.exe
```

With this preset, binaries are generated in `build/cmake/windows-mingw/bin/Release/`:

- `mess.exe` — Core benchmark
- `mess-profiler.exe` — Memory bandwidth profiler
- `generate_code.exe` — Kernel generator; run it as shown above to emit the traffic generator

Keep `C:\msys64\ucrt64\bin` first on `PATH`. `--bind`, `--inst-lat`
and `--add-counters` are unavailable on Windows.

### Verification

Linux and macOS (`make` build):

```bash
./build/bin/mess --version
./build/bin/mess --dry-run --verbose=2
```

Windows (PowerShell, CMake preset):

```powershell
.\build\cmake\windows-mingw\bin\Release\mess.exe --version
.\build\cmake\windows-mingw\bin\Release\mess.exe --dry-run --verbose=2
```

---

## Quick Start

The examples below use the Linux/macOS `make` build. On Windows, use
`.\build\cmake\windows-mingw\bin\Release\mess.exe` with the same supported options.
See [System Availability](#system-availability) for platform limits.

A default run characterizes the memory system with both MultiSequential and Random
traffic and saves the measurements under `measuring/` (or `--folder=DIR`). Use
`--no-profile` to discard them after the run.

```bash
./build/bin/mess --dry-run --verbose=2
./build/bin/mess
./build/bin/mess --tier=lite
./build/bin/mess --gpu
```

### Common Options

| Option | Description | Example |
| --- | --- | --- |
| `--ratio=N[,N...]` | Issued read ratio(s) in % | `--ratio=100,75,50` |
| `--tier=TIER` | Adaptive point discovery preset (`lite`, `standard`, `detailed`) | `--tier=lite` |
| `--repetitions=N` | Repetitions per point (default: 3) | `--repetitions=5` |
| `--multiseq`, `--random` | Run a single traffic pattern | `--random` |
| `--flex[=LIST]` | MultiSequential/Random core split(s) | `--flex=8` |
| `--gpu` | Run the NVIDIA GPU benchmark (CUDA Toolkit 12.6+) | `--gpu` |
| `--power[=SOURCES]` | Linux: measure CPU, memory and system power | `--power=cpu,mem` |
| `--inst-lat` | Linux: measure latency with PEBS/SPE instruction sampling | `--inst-lat` |
| `--measurer=TYPE` | Counter backend (`auto`, `perf`, `likwid`, `pcm`, `vtune`, `ioreport`, `imc`, `uprof`) | `--measurer=perf` |
| `--bind=LIST` | Linux: NUMA memory-node binding | `--bind=0` |
| `--cores=LIST`, `--total-cores=N` | Traffic-generator cores | `--total-cores=16` |
| `--folder=DIR` | Output folder (default: `measuring`) | `--folder=run1` |

The complete list is available with `./build/bin/mess --help`.

---

## Common Workflows

### Single-Point Sanity Check

Verifies counters and traffic generation at full load before a long run.

```bash
./build/bin/mess --ratio=100 --pause=0 --repetitions=1 --verbose=3
```

### Adaptive Curve Discovery

Measures complete curves with more or fewer points per read ratio.

```bash
./build/bin/mess --tier=standard
./build/bin/mess --point-count=75
```

### Mixed Traffic with Flex

Assigns N cores, or GPU SMs, to MultiSequential traffic and the rest to Random. One core
or SM is reserved for pointer chasing. Without a value, every split is measured.

```bash
./build/bin/mess --flex=8 --ratio=100
./build/bin/mess --flex --ratio=100
python3 utils/plotter.py measuring/flex --flex
```

### Power Measurement

Records CPU, memory and system power and energy for every point on Linux, using the best
source available (powercap/RAPL, hwmon, lm-sensors, IPMI or `perf` energy events).

```bash
./build/bin/mess --power --tier=lite
```

### Instruction-Latency Sampling

Measures latency with hardware sampling on CPUs with supported PEBS/SPE events (Linux).

```bash
./build/bin/mess --inst-lat --tier=lite
```

---

## Mess Profiler

`mess-profiler` reuses the Mess counter discovery to profile applications, so their
bandwidth can be placed on the measured curves.

```bash
./build/bin/mess-profiler --dry-run
./build/bin/mess-profiler -s 100ms -o app_profile.csv ./my_app
```

---

## Plotter-Parser

The visualization utilities in `utils/` generate figures and processed CSV/JSON data:

- `plotter.py`: bandwidth-latency, power and energy plots, and processed curves
- `app_plotter.py`: overlays application profiles on the curves

```bash
python3 -m venv venv
source venv/bin/activate
pip install -r utils/requirements.txt

python3 utils/plotter.py measuring
python3 utils/plotter.py measuring --ratio=0,50,100
python3 utils/plotter.py measuring/flex --flex
```

The plotter accepts measurement folders, parent folders or globs, and combines several
datasets into a single comparison.

| Option | Description |
| --- | --- |
| `--ratio=N[,N...]` | Plot only the given read ratios; processed data keeps all of them |
| `--flex` | Compare Flex splits and write one chart per read ratio |
| `--perkernel` | Group curves by issued instead of measured read ratio |
| `--json-power` | Add power and energy to `processed/memory_curves.json` |
| `--smooth`, `--dots` | Smooth the curves, or plot raw points |

---

## Troubleshooting

- Permission errors on counters: set `perf_event_paranoid` to `0`
- Missing counters/backend mismatch: check `./build/bin/mess-profiler --dry-run`
- Unstable measurements: increase `--repetitions` and use `--verbose=3`
- Windows: no bandwidth counters — run as Administrator and install the vendor tool for your CPU (see [Windows](#windows))
- macOS: bandwidth measurement requires Apple Silicon; `--bind`, `--inst-lat` and `--add-counters` are not supported (see [macOS](#macos))

<p align="center">
  <sub>Copyright (c) 2026, The Authors. Provided for review purposes only.</sub>
</p>
