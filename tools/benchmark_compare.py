#!/usr/bin/env python3
"""Run KokoOS benchmarks and compare their medians with host libc."""

from __future__ import annotations

import argparse
import re
import subprocess
from pathlib import Path

KOKOOS_LINE = re.compile(
    r"^\s*(\S+)\s+med=\s*(\d+(?:\.\d+)?)\s+min="
)
PLATFORM_LINE = re.compile(r"^(\S+)\t(\d+(?:\.\d+)?)$")
METRICS = (
    "os_memcpy_64B_aligned",
    "os_memset_64B_aligned",
    "os_memcmp_64B_aligned",
    "os_memmove_64B_overlap",
    "os_memcpy_512B_aligned",
    "os_memset_512B_aligned",
    "os_memcmp_512B_aligned",
    "os_memmove_512B_overlap",
    "os_memcpy_4096B_aligned",
    "os_memset_4096B_aligned",
    "os_memcmp_4096B_aligned",
    "os_memmove_4096B_overlap",
)


def run(command: list[str]) -> str:
    return subprocess.run(command, check=True, text=True, capture_output=True).stdout


def parse_kokoos(output: str) -> dict[str, float]:
    return {
        match.group(1): float(match.group(2))
        for line in output.splitlines()
        if (match := KOKOOS_LINE.match(line))
    }


def parse_platform(output: str) -> dict[str, float]:
    return {
        match.group(1): float(match.group(2))
        for line in output.splitlines()
        if (match := PLATFORM_LINE.match(line))
    }


def render_report(kokoos: dict[str, float], platform: dict[str, float]) -> str:
    lines = [
        "# KokoOS performance comparison",
        "",
        "| Operation | KokoOS | Host libc | KokoOS / libc |",
        "|---|---:|---:|---:|",
    ]
    for metric in METRICS:
        if metric not in kokoos or metric not in platform:
            raise RuntimeError(f"missing benchmark result: {metric}")
        kokoos_ns = kokoos[metric]
        platform_ns = platform[metric]
        ratio = kokoos_ns / platform_ns
        lines.append(
            f"| `{metric}` | {kokoos_ns:.2f} ns/op | "
            f"{platform_ns:.2f} ns/op | {ratio:.2f}x |"
        )
    lines.extend(
        (
            "",
            "A ratio below `1.00x` means KokoOS was faster. "
            "Results are median latency from 25 samples on the GitHub Actions "
            "runner and are not a cross-machine performance guarantee.",
            "",
        )
    )
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("build/host/performance.md"),
    )
    args = parser.parse_args()

    kokoos = parse_kokoos(run(["make", "bench"]))
    platform = parse_platform(run(["build/host/bench_platform"]))
    report = render_report(kokoos, platform)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(report, encoding="utf-8")
    print(report)


if __name__ == "__main__":
    main()
