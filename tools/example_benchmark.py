#!/usr/bin/env python3
"""Build and compare KokoOS, FreeRTOS, and Zephyr on QEMU MPS2-AN386."""

from __future__ import annotations

import argparse
import os
import re
import selectors
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
BENCHMARK_DIR = ROOT / "apps/example/benchmark"
SAMPLE_COUNT = 64
DEFAULT_ICOUNT = "shift=0,align=off"
METRICS = ("queue_pingpong_roundtrip", "mutex_lock_unlock")
RESULT_PATTERN = re.compile(
    r"RTOSBENCH os=(\S+) metric=([a-z0-9_]+) median_cycles=(\d+) "
    r"p95_cycles=(\d+) samples=(\d+)"
)


@dataclass(frozen=True)
class Metric:
    median: int
    p95: int


@dataclass(frozen=True)
class Result:
    name: str
    text: int
    data: int
    bss: int
    binary: int
    metrics: dict[str, Metric]


def command(args: list[str], cwd: Path, env: dict[str, str] | None = None) -> None:
    print("+", " ".join(args), flush=True)
    subprocess.run(args, cwd=cwd, env=env, check=True)


def check_prerequisites(
    args: argparse.Namespace,
) -> tuple[str, str, str, Path, Path]:
    missing: list[str] = []
    tools: dict[str, str] = {}
    for name in (
        args.qemu,
        args.arm_prefix + "gcc",
        args.arm_prefix + "size",
        args.arm_prefix + "objcopy",
        "make",
        "west",
    ):
        path = shutil.which(name)
        if path is None:
            missing.append(name)
        else:
            tools[name] = path

    freertos_path: Path | None = None
    if not args.freertos_kernel_path:
        missing.append("FREERTOS_KERNEL_PATH (unset)")
    else:
        freertos_path = Path(args.freertos_kernel_path).resolve()
        if not (freertos_path / "tasks.c").is_file():
            missing.append(f"FREERTOS_KERNEL_PATH ({freertos_path}: missing tasks.c)")

    zephyr_base: Path | None = None
    if not args.zephyr_base:
        missing.append("ZEPHYR_BASE (unset)")
    else:
        zephyr_base = Path(args.zephyr_base).resolve()
        if not (zephyr_base / "west.yml").is_file():
            missing.append(f"ZEPHYR_BASE ({zephyr_base}: missing west.yml)")

    if missing:
        raise RuntimeError(
            "Missing benchmark prerequisites:\n  - " + "\n  - ".join(missing)
        )
    assert freertos_path is not None and zephyr_base is not None
    return (
        tools[args.qemu],
        tools[args.arm_prefix + "gcc"],
        tools[args.arm_prefix + "size"],
        freertos_path,
        zephyr_base,
    )


def tool_version(tool: str) -> str:
    output = subprocess.run(
        [tool, "--version"], check=True, capture_output=True, text=True
    ).stdout
    return output.splitlines()[0]


def source_revision(path: Path) -> str:
    return subprocess.run(
        ["git", "-C", str(path), "describe", "--tags", "--always", "--dirty"],
        check=True, capture_output=True, text=True,
    ).stdout.strip()


def build_qemu_cmd(
    qemu: str, image: Path, icount: str | None = DEFAULT_ICOUNT
) -> list[str]:
    args = [
        qemu,
        "-M", "mps2-an386",
        "-cpu", "cortex-m4",
        "-display", "none",
        "-serial", "stdio",
        "-monitor", "none",
        "-d", "guest_errors",
        "-D", "/dev/stderr",
        "-semihosting-config", "enable=on,target=native",
    ]
    if icount:
        args.extend(["-icount", icount])
    args.extend(["-kernel", str(image)])
    return args


def run_qemu(
    qemu: str, image: Path, timeout: float, icount: str | None = DEFAULT_ICOUNT
) -> str:
    args = build_qemu_cmd(qemu, image, icount=icount)
    print("+", " ".join(args), flush=True)
    process = subprocess.Popen(
        args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
    )
    assert process.stdout is not None
    output = bytearray()
    selector = selectors.DefaultSelector()
    selector.register(process.stdout, selectors.EVENT_READ)
    deadline = time.monotonic() + timeout

    try:
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError(
                    f"QEMU did not finish in {timeout:g}s:\n"
                    f"{output.decode(errors='replace')}"
                )
            if not selector.select(remaining):
                if process.poll() is not None:
                    break
                continue
            chunk = os.read(process.stdout.fileno(), 4096)
            if not chunk:
                selector.unregister(process.stdout)
                if process.poll() is not None:
                    break
                continue
            output.extend(chunk)
            decoded = output.decode(errors="replace")
            if "RTOSBENCH ERROR " in decoded:
                raise RuntimeError(decoded)
            if "RTOSBENCH complete" in decoded:
                return decoded
    finally:
        selector.close()
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        process.stdout.close()

    decoded = output.decode(errors="replace")
    if process.returncode not in (0, -15):
        raise RuntimeError(f"QEMU exited with status {process.returncode}:\n{decoded}")
    raise RuntimeError(f"QEMU exited before the benchmark completed:\n{decoded}")


def parse_metrics(output: str, expected_os: str) -> dict[str, Metric]:
    metrics: dict[str, Metric] = {}
    for os_name, metric_name, median, p95, samples in RESULT_PATTERN.findall(output):
        if os_name != expected_os:
            raise RuntimeError(f"Expected OS '{expected_os}', received '{os_name}'")
        if int(samples) != SAMPLE_COUNT:
            raise RuntimeError(
                f"{expected_os} {metric_name} reported {samples} samples, "
                f"expected {SAMPLE_COUNT}"
            )
        metrics[metric_name] = Metric(int(median), int(p95))
    missing = set(METRICS) - metrics.keys()
    if missing:
        raise RuntimeError(f"{expected_os} missing benchmark metrics: {sorted(missing)}")
    return metrics


def elf_size(size_tool: str, elf: Path) -> tuple[int, int, int]:
    output = subprocess.run(
        [size_tool, "--format=berkeley", str(elf)],
        check=True, capture_output=True, text=True,
    ).stdout
    for line in output.splitlines()[1:]:
        fields = line.split()
        if len(fields) >= 6 and all(field.isdigit() for field in fields[:3]):
            return int(fields[0]), int(fields[1]), int(fields[2])
    raise RuntimeError(f"Could not parse ELF section sizes from {elf}:\n{output}")


def collect_result(
    name: str, elf: Path, binary: Path, output: str, size_tool: str
) -> Result:
    if not elf.is_file() or not binary.is_file():
        raise RuntimeError(f"Missing benchmark image: {elf} or {binary}")
    text, data, bss = elf_size(size_tool, elf)
    return Result(
        name=name,
        text=text,
        data=data,
        bss=bss,
        binary=binary.stat().st_size,
        metrics=parse_metrics(output, name),
    )


def build_and_run(
    args: argparse.Namespace,
) -> tuple[list[Result], dict[str, str]]:
    qemu, compiler, size_tool, freertos_path, zephyr_base = check_prerequisites(args)
    metadata = {
        "QEMU": tool_version(qemu),
        "ARM GCC": tool_version(compiler),
        "KokoOS": source_revision(ROOT),
        "FreeRTOS-Kernel": source_revision(freertos_path),
        "Zephyr": source_revision(zephyr_base),
    }

    output_dir = Path(args.build_dir).resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["ZEPHYR_BASE"] = str(zephyr_base)
    env["FREERTOS_KERNEL_PATH"] = str(freertos_path)
    env["CC"] = compiler
    env["OBJCOPY"] = args.arm_prefix + "objcopy"
    env["SIZE"] = size_tool

    koko_options = [
        "TARGET=armv7em_qemu",
        "TOOLCHAIN=gcc",
        "BUILD=release",
        "APPS=example",
        "EXAMPLE_BENCHMARK=1",
        "KERNEL_MODULES=sync",
        "DRIVERS=tty",
        "FILESYSTEMS=devfs",
        "LIBS=libc",
    ]
    icount = None if args.no_icount else args.icount
    command(["make", *koko_options, "firmware"], ROOT, env)
    koko_elf = ROOT / "build/armv7em_qemu/gcc/release/os.elf"
    koko_bin = ROOT / "build/armv7em_qemu/gcc/release/os.bin"
    koko_output = run_qemu(qemu, koko_elf, args.timeout, icount=icount)

    freertos_dir = BENCHMARK_DIR / "ports/freertos"
    freertos_build = output_dir / "freertos"
    command([
        "make", "-C", str(freertos_dir),
        f"FREERTOS_KERNEL_PATH={freertos_path}",
        f"BUILD_DIR={freertos_build}",
        f"CC={compiler}",
        f"OBJCOPY={args.arm_prefix}objcopy",
        f"SIZE={size_tool}",
        "all",
    ], ROOT, env)
    freertos_elf = freertos_build / "freertos.elf"
    freertos_bin = freertos_build / "freertos.bin"
    freertos_output = run_qemu(qemu, freertos_elf, args.timeout, icount=icount)

    zephyr_dir = BENCHMARK_DIR / "ports/zephyr"
    zephyr_build = output_dir / "zephyr"
    pristine = "always" if args.pristine else "auto"
    command([
        "west", "build", f"--pristine={pristine}", "-b", "mps2/an386",
        "-d", str(zephyr_build), "-s", str(zephyr_dir),
    ], zephyr_base, env)
    zephyr_elf = zephyr_build / "zephyr/zephyr.elf"
    zephyr_bin = zephyr_build / "zephyr/zephyr.bin"
    zephyr_output = run_qemu(qemu, zephyr_elf, args.timeout, icount=icount)

    results = [
        collect_result("KokoOS", koko_elf, koko_bin, koko_output, size_tool),
        collect_result("FreeRTOS", freertos_elf, freertos_bin,
                       freertos_output, size_tool),
        collect_result("Zephyr", zephyr_elf, zephyr_bin, zephyr_output, size_tool),
    ]
    return results, metadata


def render_report(results: list[Result], metadata: dict[str, str]) -> str:
    highlight = len(results) > 1

    def fmt(value: int, best: int | None) -> str:
        formatted = f"{value:,}"
        return f"**{formatted}**" if highlight and value == best else formatted

    mins = (
        min(r.text for r in results),
        min(r.data for r in results),
        min(r.bss for r in results),
        min(r.text + r.data for r in results),
        min(r.data + r.bss for r in results),
        min(r.binary for r in results),
        min(r.metrics["queue_pingpong_roundtrip"].median for r in results),
        min(r.metrics["queue_pingpong_roundtrip"].p95 for r in results),
        min(r.metrics["mutex_lock_unlock"].median for r in results),
        min(r.metrics["mutex_lock_unlock"].p95 for r in results),
    ) if highlight else (None,) * 10
    rows = []
    for result in results:
        queue = result.metrics["queue_pingpong_roundtrip"]
        mutex = result.metrics["mutex_lock_unlock"]
        rows.append(
            f"| {result.name} | {fmt(result.text, mins[0])} | "
            f"{fmt(result.data, mins[1])} | {fmt(result.bss, mins[2])} | "
            f"{fmt(result.text + result.data, mins[3])} | "
            f"{fmt(result.data + result.bss, mins[4])} | "
            f"{fmt(result.binary, mins[5])} | "
            f"{fmt(queue.median, mins[6])} / {fmt(queue.p95, mins[7])} | "
            f"{fmt(mutex.median, mins[8])} / {fmt(mutex.p95, mins[9])} |"
        )
    return "\n".join([
        "### Latest RTOS comparison — QEMU MPS2-AN386",
        "",
        "Shared example-app workload; Cortex-M4, `-Os`, statically "
        "allocated 2 KiB main/worker stacks, and 64 measured samples after "
        "8 warm-ups. Queue latency is one blocking request/response round-trip. "
        "Mutex latency is one uncontended lock/unlock pair.",
        "",
        *(f"- {name}: `{version}`" for name, version in metadata.items()),
        "- Common compiler flags: `-mcpu=cortex-m4 -mthumb "
        "-mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os`.",
        "",
        "| RTOS | ELF text+rodata (B) | .data (B) | .bss (B) | "
        "Flash load (text+data, B) | Static SRAM (.data+.bss, B) | "
        "Raw .bin (B) | Queue median / p95 (cycles) | "
        "Mutex median / p95 (cycles) |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---:|",
        *rows,
        "",
        "Cycle counts use the Cortex-M SysTick down-counter and wrap within "
        "one tick; measured operations must finish in less than one tick. "
        "QEMU cycle counts are emulator-specific, not physical hardware "
        "timing or power measurements. ELF sizes include each RTOS's "
        "required boot and runtime code; `.bss` includes statically reserved "
        "task stacks and other static storage. Raw `.bin` size includes any "
        "flash image gaps, while `Flash load` is the summed ELF text and "
        "initialized data.",
        "",
    ])


def update_readme(readme_path: Path, report: str) -> None:
    content = readme_path.read_bytes()
    start_marker = b"<!-- RTOS_BENCHMARK_RESULTS_START -->"
    end_marker = b"<!-- RTOS_BENCHMARK_RESULTS_END -->"
    if content.count(start_marker) != 1 or content.count(end_marker) != 1:
        raise RuntimeError("README must contain exactly one benchmark marker pair")

    start = content.index(start_marker) + len(start_marker)
    end = content.index(end_marker)
    if end < start:
        raise RuntimeError("README benchmark markers are out of order")

    newline = b"\r\n" if b"\r\n" in content else b"\n"
    report_bytes = report.strip().replace("\r\n", "\n").encode("utf-8")
    report_bytes = report_bytes.replace(b"\n", newline)
    updated = content[:start] + newline + report_bytes + newline + content[end:]
    if updated != content:
        readme_path.write_bytes(updated)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--freertos-kernel-path",
        default=os.environ.get("FREERTOS_KERNEL_PATH"),
        help="FreeRTOS-Kernel checkout path (or FREERTOS_KERNEL_PATH)",
    )
    parser.add_argument(
        "--zephyr-base", default=os.environ.get("ZEPHYR_BASE"),
        help="Zephyr workspace base (or ZEPHYR_BASE)",
    )
    parser.add_argument("--qemu", default="qemu-system-arm")
    parser.add_argument("--arm-prefix", default="arm-none-eabi-")
    parser.add_argument("--timeout", type=float, default=30.0)
    parser.add_argument("--build-dir", default="build/rtos-benchmark")
    parser.add_argument(
        "--report", default="build/rtos-benchmark/report.md",
        help="Markdown report destination",
    )
    parser.add_argument(
        "--update-readme-from",
        help="Replace the README benchmark block from an existing report",
    )
    parser.add_argument(
        "--pristine",
        action="store_true",
        help="Force a clean Zephyr rebuild (--pristine=always)",
    )
    parser.add_argument(
        "--icount",
        nargs="?",
        const=DEFAULT_ICOUNT,
        default=DEFAULT_ICOUNT,
        help=f"QEMU -icount option for deterministic cycles (default: {DEFAULT_ICOUNT})",
    )
    parser.add_argument(
        "--no-icount",
        action="store_true",
        help="Disable QEMU -icount flag",
    )
    args = parser.parse_args()
    if args.update_readme_from:
        try:
            report = Path(args.update_readme_from).read_text(encoding="utf-8")
            update_readme(ROOT / "README.md", report)
        except (OSError, RuntimeError) as error:
            print(f"README benchmark update failed: {error}", file=sys.stderr)
            return 1
        print("Updated README benchmark results")
        return 0

    if args.timeout <= 0:
        parser.error("--timeout must be positive")

    try:
        results, metadata = build_and_run(args)
        report = render_report(results, metadata)
        report_path = Path(args.report).resolve()
        report_path.parent.mkdir(parents=True, exist_ok=True)
        report_path.write_text(report, encoding="utf-8")
        print(report, end="")
        print(f"Report written to {report_path}")
    except (OSError, RuntimeError, subprocess.CalledProcessError,
            subprocess.TimeoutExpired) as error:
        print(f"RTOS benchmark failed: {error}", file=sys.stderr)
        try:
            report_path = Path(args.report).resolve()
            report_path.parent.mkdir(parents=True, exist_ok=True)
            report_path.write_text(
                f"# RTOS comparison failed\n\n{error}\n",
                encoding="utf-8",
            )
        except OSError as report_error:
            print(f"Could not write failure report: {report_error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
