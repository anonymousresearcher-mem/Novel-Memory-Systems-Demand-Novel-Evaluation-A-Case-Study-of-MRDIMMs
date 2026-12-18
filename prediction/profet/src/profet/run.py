#!/usr/bin/env python3

################################################################################
# Copyright (c) 2023, Barcelona Supercomputing Center
#                     Contact: mariana.carmin [at] bsc [dot] es
# All rights reserved.

# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are met:

#     * Redistributions of source code must retain the above copyright notice,
#       this list of conditions and the following disclaimer.

#     * Redistributions in binary form must reproduce the above copyright
#       notice, this list of conditions and the following disclaimer in the
#       documentation and/or other materials provided with the distribution.

#     * Neither the name of the copyright holder nor the names
#       of its contributors may be used to endorse or promote products
#       derived from this software without specific prior written permission.

# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
# ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
# WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
# DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
# FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
# DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
# SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
# CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
# OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
################################################################################

import argparse
import os
import sys
import warnings
import json
import pandas as pd
import numpy as np

sys.path.append(os.path.dirname(os.path.realpath(__file__)))

from profet import utils, visualization as viz
from profet import estimate_performance
from profet.metrics import Bandwidth, Latency, Frequency
from profet.curves import Curves, OvershootError
from profet.app_profile import AppProfile

def latencies_cycles_warning() -> None:
    warn = 'DRAM configuration file not provided, plotting latencies in cycles instead of ns.'
    warnings.warn(warn)

def custom_dir(p: str) -> str:
    if not os.path.exists(p):
        raise Exception(f'The specified "{p}" directory does not exist.')
    return p

def custom_json(p: str) -> str:
    if not os.path.exists(p):
        raise Exception(f'The specified "{p}" configuration file does not exist.')
    if not p.endswith('.json'):
        raise Exception(f'The specified "{p}" configuration file must be a JSON file.')
    return p

def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Estimate system performance using two memory configurations.",
                                     epilog="All paths have to exist. For the details on the format of input files/directories, please check the documentation.")
    # Required parameters
    parser.add_argument('app_profiling', type=custom_dir, help='Directory containing application profiling files.')
    parser.add_argument('cpu_config', type=custom_json, help='CPU configuration file.')
    parser.add_argument('mem_base', type=custom_dir, help='Directory containing bandwith-latency dependencies for the baseline system.')

    # Optional parameters
    parser.add_argument('--mem-target', type=custom_dir, help='Optional: Directory containing bandwith-latency dependencies for the target system.')
    parser.add_argument('--app_target', type=custom_dir, help='Optional: Directory containing application profiling files for tge target system.')
    parser.add_argument('--dram-config', type=custom_json, help='Optional: DRAM configuration file.')
    parser.add_argument('-b', '--benchmarking', action='store_true', help='Optional: Application profiling directory expected to contain subdirectories with the benchmarking app profilings.')
    parser.add_argument('--order', type=str, help='Optional: Text file with one benchmark subdirectory name per line, giving the order in which benchmarks are run and plotted.')
    parser.add_argument('-p', '--plot-to-pdf', metavar='FILE', type=str, help='Optional: Specify the location for storing the PDF plot.')
    parser.add_argument('-w', '--ignore-warnings', action='store_true', help='Optional: Ignore warning messages.')
    
    if len(sys.argv) < 4:
        parser.print_help(sys.stderr)
        sys.exit(1)

    return parser.parse_args()

def get_dram_freq(dram_config_path: str) -> Frequency:
    """
    Returns the DRAM frequency from the given configuration file.

    Args:
        dram_config_path (str): path to the DRAM configuration file.

    Returns:
        Frequency object with the DRAM frequency.
    """
    if not dram_config_path.endswith('.json'):
        raise Exception(f'The specified "{dram_config_path}" DRAM configuration file must be a JSON file.')
    with open(dram_config_path) as f:
        dram_config = json.load(f)
    return Frequency(dram_config['Freq_MHz'], 'MHz')

def get_bws_lats(bws: list[Bandwidth], read_ratios: list[float], cvs: Curves) -> tuple[list[Bandwidth], list[Latency]]:
    """
    Returns the bandwidths and latencies for the given application profiling and curves.

    Args:
        bws (list[Bandwidth]): list of measured bandwidths.
        read_ratios (list[float]): list of read ratios.
        cvs (Curves): Curves class for the memory system.

    Returns:
        tuple containing the bandwidths (GB/s) and latencies (CPU cycles).
    """
    # Calculate latencies
    lats_cyc = []
    bws_gbs = []
    for bw, rr in zip(bws, read_ratios):
        try:
            lats_cyc.append(cvs.get_lat(rr * 100, bw))
            bws_gbs.append(bw.as_unit('GBps'))
        except OvershootError:
            pass
    return bws_gbs, lats_cyc

def print_results(results: dict) -> None:
    """
    Prints the summary of the results of the performance estimation.

    Args:
        results (dict): dictionary containing the results of the performance estimation.

    Returns:
        None
    """
    for key, val in results.items():
        if key != 'Target.BWs':
            name = key.replace('.', ' ')
            if 'avg' in key:
                print(f'{name}: {round(val, 3)}%')
            else:
                print(f'{name}: {round(val, 3)}')

def run_single_curves(args: argparse.Namespace) -> None:
    """
    Allow visualization of the curves of a single memory system.

    Args:
        args (argparse.Namespace): command-line arguments.

    Returns:
        None
    """
    if not args.plot_to_pdf:
        raise ValueError('When indicating a single curves file, please specify the location for storing the PDF plot. '\
                         'This can be done with the -p option. '\
                         'If the intention was to compare two curves, please provide two curves files instead of one. '\
                         'See --help for more information.')
    display_warnings = not args.ignore_warnings
    baseline_curves = Curves(args.mem_base, display_warnings)
    # TODO this could be optimized by only reading the bandwidth values in the app profiling
    app_profile = AppProfile(args.app_profiling)
    # Measured bandwidths and the corresponding latencies
    bws_mbs = []
    read_ratios = []
    for sample in app_profile:
        bws_mbs.append(sample.bw)
        read_ratios.append(sample.read_ratio)
    bws_gbs, lats_cyc = get_bws_lats(bws_mbs, read_ratios, baseline_curves)
    # viz.plot_curves(baseline_curves, bw_units='GB/s', lat_units='cycles',
    if args.dram_config:
        freq = get_dram_freq(args.dram_config)
        lat_unit = 'ns'
    else:
        freq = None
        lat_unit = 'cycles'
    viz.plot_curves(baseline_curves, bw_unit='GBps', lat_unit=lat_unit, bws=bws_gbs, lats=lats_cyc,
                    freq=freq, color='Blues', gradient=True, filepath=args.plot_to_pdf)

def run_baseline_and_target_curves(args: argparse.Namespace, benchmark_name: str = '') -> None:
    """
    Predict memory performance when changing memory system from baseline to target.
    Optionally, allow visualization of the curves of two memory systems and estimation of the performance difference.

    Args:
        args (argparse.Namespace): command-line arguments.
        benchmark_name (str): name of the benchmark.

    Returns:
        None
    """
    if benchmark_name:
        bench_path = os.path.join(args.app_profiling, benchmark_name)
        if not os.path.exists(bench_path):
            # Mess profiler trace, <benchmark>.csv
            bench_path += '.csv'
        app_profile = AppProfile(bench_path, benchmark_name)
    else:
        # Name the profile after its directory (or Mess trace file) so it matches the target's average_cpi.csv
        benchmark_name = os.path.basename(os.path.normpath(args.app_profiling))
        if AppProfile.is_mess_trace(args.app_profiling):
            benchmark_name = os.path.splitext(benchmark_name)[0]
        app_profile = AppProfile(args.app_profiling, benchmark_name)
        
  
    display_warnings = not args.ignore_warnings
    baseline_curves = Curves(args.mem_base, display_warnings)
    target_curves = Curves(args.mem_target, display_warnings)
    if args.app_target: 
        cpi_target = utils.load_cpi(args.app_target)
        
    else: 
        cpi_target=[]
 
    results = estimate_performance(
        app_profile,
        args.cpu_config,
        baseline_curves,
        target_curves,
        display_warnings,
        cpi_target
    )
    print_results(results)

    if args.plot_to_pdf:
        if not args.dram_config and display_warnings:
            latencies_cycles_warning()
        # Baseline: measured bandwidths and the corresponding latencies
        baseline_bws_mbs = []
        read_ratios = []
        for sample in app_profile: 
            baseline_bws_mbs.append(sample.bw)
            read_ratios.append(sample.read_ratio)
        baseline_bws_gbs, baseline_lats = get_bws_lats(baseline_bws_mbs, read_ratios, baseline_curves)
        # Target: predicted bandwidths and the corresponding latencies
        target_bws_gbs, target_lats = get_bws_lats(results['Target.BWs'], read_ratios, target_curves)
        
        if baseline_bws_gbs:
            lost_points_ratio = (len(baseline_bws_gbs) - len(target_bws_gbs)) / len(baseline_bws_gbs)
            print(f'Lost points: {(lost_points_ratio * 100):.2f}%')

            if args.dram_config:
                freq = get_dram_freq(args.dram_config)
                lat_unit = 'ns'
            else:
                freq = None
                lat_unit = 'cycles'
            if args.benchmarking:
                curves_dir = (os.path.join(args.plot_to_pdf, 'curves')
                              if os.path.isdir(args.plot_to_pdf)
                              else os.path.dirname(os.path.abspath(args.plot_to_pdf)))
                os.makedirs(curves_dir, exist_ok=True)
                plot_path, default_name = curves_dir, f'{benchmark_name}.pdf'
            else:
                plot_path, default_name = args.plot_to_pdf, 'baseline_and_target_curves.pdf'
            # TODO add baseline and target memory names in plot curves? (e.g. DDR4 and MCDRAM)
            viz.plot_baseline_and_target_curves(baseline_curves, target_curves, bw_unit='GBps', lat_unit=lat_unit,
                                                baseline_bws=baseline_bws_gbs, baseline_lats=baseline_lats, freq=freq,
                                                target_bws=target_bws_gbs, target_lats=target_lats,
                                                gradient=True, filepath=plot_path, default_name=default_name)
    return results

def main():
    # Parse the command-line arguments
    args = parse_arguments()

    if args.benchmarking and args.mem_target is None:
        raise ValueError('When benchmarking, please specify the target memory system. '\
                         'This can be done with the --mem-target option. '\
                         'See --help for more information.')


    # Run with single or two curves
    if args.mem_target is None:
        run_single_curves(args)
    elif args.benchmarking:
        benchmarks = [d for d in os.listdir(args.app_profiling) if os.path.isdir(os.path.join(args.app_profiling, d))]
        # Mess profiler traces, one <benchmark>.csv per benchmark
        benchmarks += [os.path.splitext(f)[0] for f in os.listdir(args.app_profiling)
                       if AppProfile.is_mess_trace(os.path.join(args.app_profiling, f))]
        if args.order:
            # Names may have trailing spaces (e.g. "Intel mlc "), so only strip the newline
            with open(args.order) as f:
                order = [line.rstrip('\n') for line in f if line.strip()]
            missing = [b for b in order if b not in benchmarks]
            if missing:
                raise ValueError(f'Benchmarks in the order file not found in {args.app_profiling}: {missing}')
            unlisted = sorted(set(benchmarks) - set(order))
            if unlisted:
                print(f'WARNING: benchmarks not in the order file are run last: {unlisted}')
            benchmarks = order + unlisted

        if len(benchmarks) == 0:
            raise ValueError('When benchmarking, the application profiling directory must contain subdirectories with ' \
                             'the benchmarking application profilings. See --help for more information.')

        all_results = {}
        for bench_name in benchmarks:
            print(bench_name)
            print('---------------------')
            results = run_baseline_and_target_curves(args, bench_name)

            all_results[bench_name] = results
            print()

        if args.plot_to_pdf:
            all_results_df = pd.DataFrame(all_results).T.reset_index().rename(columns={'index': 'benchmark'})
            viz.plot_benchmark_results(all_results_df, 'IPC', args.plot_to_pdf)
            viz.plot_benchmark_results(all_results_df, 'CPI', args.plot_to_pdf)

            # Same values as the IPC plot: IPC change vs. the baseline [%]. The sweep error bar is
            # asymmetric (min/max), so we store half of its total span.
            # Measured/estimation-error columns only exist with a target profiling (--app_target)
            ipc_df = pd.DataFrame({
                'benchmark': all_results_df['benchmark'],
                'IPC.change.measured': all_results_df.get('IPC.change.measured', np.nan),
                'IPC.change.predicted': all_results_df['IPC.change.avg'],
                'IPC.change.error_bar': (all_results_df['IPC.change.min'] + all_results_df['IPC.change.max']) / 2.,
                'IPC.change.estimation_error': all_results_df.get('IPC.change.estimation_error', np.nan),
            })
            if os.path.isdir(args.plot_to_pdf):
                csv_path = os.path.join(args.plot_to_pdf, 'results_IPC.csv')
            else:
                csv_path = os.path.splitext(args.plot_to_pdf)[0] + '_results_IPC.csv'
            ipc_df.to_csv(csv_path, index=False)
        ipc_errors = [result['IPC.change.estimation_error'] for result in all_results.values()
                      if 'IPC.change.estimation_error' in result]
        cpi_errors = [result['CPI.change.estimation_error'] for result in all_results.values()
                      if 'CPI.change.estimation_error' in result]

        # Compute the mean and geometric mean estimation error (only possible against a measured target)
        if ipc_errors:
            mean_ipc_error = np.nanmean(ipc_errors)
            mean_cpi_error = np.nanmean(cpi_errors)
            pos_ipc = [e for e in ipc_errors if np.isfinite(e) and e > 0]
            pos_cpi = [e for e in cpi_errors if np.isfinite(e) and e > 0]

            print(f"Mean IPC Estimation Error: {mean_ipc_error:.2f}%")
            if pos_ipc:
                print(f"Geomean IPC Estimation Error: {np.exp(np.mean(np.log(pos_ipc))):.2f}%")
            print(f"Mean CPI Estimation Error: {mean_cpi_error:.2f}%")
            if pos_cpi:
                print(f"Geomean CPI Estimation Error: {np.exp(np.mean(np.log(pos_cpi))):.2f}%")
    else:

        run_baseline_and_target_curves(args)

if __name__ == "__main__":
    main()
