#!/usr/bin/env python3
"""
Static stack-usage and callgraph analyzer for KokoOS.

Parses GCC `-fstack-usage` (.su) and `-fcallgraph-info=su` (.ci) outputs,
computes worst-case static call-chain stack bounds per entry/root, suggests
a padded stack size (>= 512 B, 16-byte aligned), and emits explicit [WARN]
diagnostics wherever static analysis can underestimate real stack usage.
"""

from __future__ import annotations

import argparse
import os
import re
import sys
from dataclasses import dataclass, field


NODE_RE = re.compile(r'^node:\s*\{\s*title:\s*"([^"]+)"\s+label:\s*"((?:[^"\\]|\\.)*)"')
EDGE_RE = re.compile(r'^edge:\s*\{\s*sourcename:\s*"([^"]+)"\s+targetname:\s*"([^"]+)"(?:\s+label:\s*"([^"]+)")?')
SU_LABEL_RE = re.compile(r'^(\d+)\s+bytes\s+\(([^)]+)\)$')


@dataclass
class FuncInfo:
    title: str
    name: str
    loc: str
    bytes: int | None = None
    qual: str = "external"
    edges: list[tuple[str, str]] = field(default_factory=list)


def parse_su_files(root: str) -> dict[str, tuple[int, str, str]]:
    """Fallback/supplement map from function name -> (bytes, qual, loc)."""
    out: dict[str, tuple[int, str, str]] = {}
    for dirpath, _, filenames in os.walk(root):
        for fn in filenames:
            if not fn.endswith(".su"):
                continue
            path = os.path.join(dirpath, fn)
            with open(path, "r", encoding="utf-8", errors="replace") as f:
                for line in f:
                    parts = line.rstrip("\n").split("\t")
                    if len(parts) < 3:
                        continue
                    loc_func, size_s, qual = parts[0], parts[1], parts[2]
                    idx = loc_func.rfind(":")
                    if idx == -1:
                        continue
                    loc = loc_func[:idx]
                    func = loc_func[idx + 1:]
                    try:
                        out[func] = (int(size_s), qual, loc)
                    except ValueError:
                        pass
    return out


def parse_ci_files(root: str) -> dict[str, FuncInfo]:
    """Parses all `.ci` VCG callgraph files under `root`."""
    funcs: dict[str, FuncInfo] = {}
    for dirpath, _, filenames in os.walk(root):
        for fn in filenames:
            if not fn.endswith(".ci"):
                continue
            path = os.path.join(dirpath, fn)
            with open(path, "r", encoding="utf-8", errors="replace") as f:
                for raw in f:
                    line = raw.strip()
                    m = NODE_RE.match(line)
                    if m:
                        title = m.group(1)
                        label_lines = m.group(2).replace("\\n", "\n").split("\n")
                        name = label_lines[0] if label_lines else title
                        loc = label_lines[1] if len(label_lines) > 1 else ""
                        fbytes: int | None = None
                        qual = "external"
                        if len(label_lines) > 2:
                            sm = SU_LABEL_RE.match(label_lines[2].strip())
                            if sm:
                                fbytes = int(sm.group(1))
                                qual = sm.group(2)
                        existing = funcs.get(title)
                        if existing is None or (existing.bytes is None and fbytes is not None):
                            funcs[title] = FuncInfo(
                                title=title,
                                name=name,
                                loc=loc,
                                bytes=fbytes,
                                qual=qual,
                                edges=existing.edges if existing else [],
                            )
                        continue

                    em = EDGE_RE.match(line)
                    if em:
                        src, dst, eloc = em.group(1), em.group(2), em.group(3) or ""
                        if src not in funcs:
                            funcs[src] = FuncInfo(title=src, name=src, loc="")
                        funcs[src].edges.append((dst, eloc))
    return funcs


def resolve_target(
    dst: str,
    funcs: dict[str, FuncInfo],
    global_by_name: dict[str, str],
) -> str:
    if dst in funcs and funcs[dst].bytes is not None:
        return dst
    if dst in global_by_name:
        return global_by_name[dst]
    return dst


def analyze_root(
    root_title: str,
    funcs: dict[str, FuncInfo],
    global_by_name: dict[str, str],
) -> tuple[int, list[str], list[str]]:
    """
    Returns (max_static_bytes, worst_chain, warnings) for `root_title`.
    """
    warnings: set[str] = set()
    memo: dict[str, tuple[int, list[str]]] = {}
    visiting: set[str] = set()

    def dfs(node: str) -> tuple[int, list[str]]:
        if node == "__indirect_call":
            return 0, []
        if node in visiting:
            warnings.add(f"RECURSION: cycle involving {node}")
            return 0, [f"{node}(cycle)"]
        if node in memo:
            return memo[node]

        info = funcs.get(node)
        if info is None or info.bytes is None:
            if node not in ("__stack_chk_fail",):
                warnings.add(f"EXTERNAL: no .su data for '{node}'")
            return 0, [f"{node}(ext)"]

        visiting.add(node)
        self_bytes = info.bytes
        if "dynamic" in info.qual or "unbounded" in info.qual:
            warnings.add(f"DYNAMIC_FRAME: {info.name} ({info.qual}) at {info.loc}")

        best_child_bytes = 0
        best_child_chain: list[str] = []

        for raw_dst, eloc in info.edges:
            if raw_dst == "__indirect_call":
                warnings.add(f"INDIRECT_CALL: inside {info.name} at {eloc or info.loc}")
                continue
            dst = resolve_target(raw_dst, funcs, global_by_name)
            cbytes, cchain = dfs(dst)
            if cbytes > best_child_bytes or (cbytes == best_child_bytes and not best_child_chain and cchain):
                best_child_bytes = cbytes
                best_child_chain = cchain

        visiting.remove(node)
        total = self_bytes + best_child_bytes
        chain = [f"{info.name}({self_bytes})"] + best_child_chain
        memo[node] = (total, chain)
        return total, chain

    total, chain = dfs(root_title)
    return total, chain, sorted(warnings)


def align_up(val: int, align: int) -> int:
    return ((val + align - 1) // align) * align


def main() -> int:
    ap = argparse.ArgumentParser(description="Analyze KokoOS GCC stack usage and callgraphs.")
    ap.add_argument("build_su_dir", help="Directory containing .su and .ci files")
    ap.add_argument("--target", default="host", help="Target name (host vs MCU)")
    ap.add_argument("--isr-margin", type=int, default=64, help="Extra bytes for IRQ/context frame")
    ap.add_argument("--pad-pct", type=int, default=25, help="Safety padding percentage")
    ap.add_argument("--min-stack", type=int, default=512, help="Minimum allowed stack_bytes")
    ap.add_argument("--all", action="store_true", help="Include all uncalled public API functions")
    args = ap.parse_args()

    funcs = parse_ci_files(args.build_su_dir)
    su_fallback = parse_su_files(args.build_su_dir)

    if not funcs and not su_fallback:
        print(f"No .ci or .su files found under {args.build_su_dir}", file=sys.stderr)
        return 1

    # Prefer definitions with known byte sizes for global symbol resolution
    global_by_name: dict[str, str] = {}
    for title, info in funcs.items():
        if info.bytes is not None and ":" not in title:
            global_by_name[info.name] = title
    for title, info in funcs.items():
        if info.bytes is not None and info.name not in global_by_name:
            global_by_name[info.name] = title

    # Find entry roots: functions not called statically by any other function,
    # plus known RTOS entry roots (main/os_boot/idle_entry/*_main/*_worker/*_cmd)
    called: set[str] = set()
    for info in funcs.values():
        for raw_dst, _ in info.edges:
            called.add(resolve_target(raw_dst, funcs, global_by_name))

    entry_suffixes = ("_main", "_worker", "_cmd", "_entry", "_on_init", "_on_exit", "_on_event", "_on_sleep", "_on_wake")
    entry_names = ("os_boot", "idle_entry", "main", "SysTick_Handler", "PendSV_Handler", "Reset_Handler")

    roots = [
        t for t, info in funcs.items()
        if info.bytes is not None and (
            info.name in entry_names
            or info.name.endswith(entry_suffixes)
            or (args.all and t not in called)
        )
    ]
    if not roots:
        roots = [t for t, info in funcs.items() if info.bytes is not None and t not in called]
    roots.sort(key=lambda t: (funcs[t].loc, funcs[t].name))

    print(f"=== KokoOS Static Stack Analysis (target={args.target}, isr_margin={args.isr_margin}B, pad={args.pad_pct}%) ===")
    if args.target == "host":
        print("[NOTE] TARGET=host uses glibc + ucontext_t frames; host binaries require much larger stacks (e.g. 8192-65536 B) than MCU targets.")

    any_warnings = 0
    for r in roots:
        raw_bytes, chain, warns = analyze_root(r, funcs, global_by_name)
        if args.target == "host":
            warns.append("HOST_GLIBC: ucontext/printf stack usage is not bounded by bare-metal -fstack-usage")
        padded = int((raw_bytes + args.isr_margin) * (100 + args.pad_pct) / 100)
        rec = align_up(max(args.min_stack, padded), 16)
        info = funcs[r]
        status = "WARN" if warns else "OK"
        print(f"\n[{status}] {info.name} ({info.loc})")
        print(f"  Static call-chain max : {raw_bytes} B")
        print(f"  Recommended (>=512)   : {rec} B  (raw {raw_bytes} + isr {args.isr_margin} + {args.pad_pct}% pad, 16B aligned)")
        print(f"  Critical path         : {' -> '.join(chain)}")
        for w in warns:
            any_warnings += 1
            print(f"  [WARN] {w}")

    print(f"\nSummary: analyzed {len(roots)} root(s), {any_warnings} warning(s) emitted where static sizing may underestimate.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
