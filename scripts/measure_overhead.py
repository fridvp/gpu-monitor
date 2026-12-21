#!/usr/bin/env python3
"""
Measures CPU (%) and RAM (RSS in MB) overhead of a target process.
Used for Chapter 6 (Overhead analysis & comparative benchmarks).
Requires: pip install psutil
"""

import argparse
import csv
import statistics
import sys
import time
import psutil


def find_process_by_name(name: str) -> psutil.Process | None:
    target = name.lower()
    for proc in psutil.process_iter(["pid", "name"]):
        try:
            if proc.info["name"] and target in proc.info["name"].lower():
                return proc
        except (psutil.NoSuchProcess, psutil.AccessDenied):
            continue
    return None


def main():
    parser = argparse.ArgumentParser(description="Measure CPU and RAM overhead of a process.")
    parser.add_argument("--name", type=str, help="Process name substring (e.g. GpuMonitor)")
    parser.add_argument("--pid", type=int, help="Exact PID of the process")
    parser.add_argument("--duration", type=int, default=60, help="Measurement duration in seconds (default: 60)")
    parser.add_argument("--interval", type=float, default=1.0, help="Sampling interval in seconds (default: 1.0)")
    parser.add_argument("--out", type=str, default="overhead_results.csv", help="Output CSV path")
    args = parser.parse_args()

    if args.pid:
        proc = psutil.Process(args.pid)
    elif args.name:
        proc = find_process_by_name(args.name)
        if not proc:
            print(f"Error: process matching '{args.name}' not found.", file=sys.stderr)
            sys.exit(1)
    else:
        print("Error: specify either --name or --pid.", file=sys.stderr)
        sys.exit(1)

    num_cores = psutil.cpu_count(logical=True) or 1
    print(f"Monitoring '{proc.name()}' (PID {proc.pid}) for {args.duration}s...")

    # Prime cpu_percent (first call always returns 0.0)
    proc.cpu_percent(interval=None)
    time.sleep(args.interval)

    cpu_samples = []
    ram_samples = []
    rows = []

    start_time = time.monotonic()
    while (time.monotonic() - start_time) < args.duration:
        try:
            # Normalize CPU% to total system capacity (0-100% across all logical cores)
            cpu_raw = proc.cpu_percent(interval=None)
            cpu_norm = cpu_raw / num_cores
            ram_mb = proc.memory_info().rss / (1024 * 1024)
            elapsed = time.monotonic() - start_time

            cpu_samples.append(cpu_norm)
            ram_samples.append(ram_mb)
            rows.append((round(elapsed, 2), round(cpu_norm, 3), round(ram_mb, 2)))

            print(f"[{elapsed:5.1f}s] CPU: {cpu_norm:5.2f}% | RAM: {ram_mb:6.2f} MB")
            time.sleep(args.interval)
        except psutil.NoSuchProcess:
            print("Target process exited early.")
            break

    if not rows:
        sys.exit(1)

    with open(args.out, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["elapsed_sec", "cpu_percent_total", "ram_rss_mb"])
        writer.writerows(rows)

    print("\n--- Summary ---")
    print(f"CPU (%) -> Avg: {statistics.mean(cpu_samples):.2f}% | Max: {max(cpu_samples):.2f}% | Min: {min(cpu_samples):.2f}%")
    print(f"RAM (MB)-> Avg: {statistics.mean(ram_samples):.2f} MB | Max: {max(ram_samples):.2f} MB")
    print(f"Saved detailed log to: {args.out}")


if __name__ == "__main__":
    main()
