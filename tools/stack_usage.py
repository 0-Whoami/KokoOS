#!/usr/bin/env python3
"""
Static stack-usage and callgraph analyzer for KokoOS.

Parses GCC `-fstack-usage` (.su) and `-fcallgraph-info=su` (.ci) outputs,
computes worst-case static call-chain stack bounds per entry/root, suggests
a padded stack size (>= 512 B, 16-byte aligned or 32-byte aligned when HAS_MPU=1),
auto-scales the ISR margin for lazy FP stacking when HAS_FPU=1 (136 B vs 64 B),
and emits [WARN] diagnostics wherever static analysis can underestimate stack usage.

Verification modes (default exits 0 for non-breaking reports):
  --check   Exit non-zero if any ELF `.apps` entry's `stack_size` is smaller
            than its recommended bound (uses `--elf`, or auto-probes
            `<build_dir>/os.elf` / `<build_dir>/os` when present).
  --strict  Exit non-zero if any analyzed root reports `INDIRECT_CALL`,
            `DYNAMIC_FRAME`, or `RECURSION` warnings.
"""

from __future__ import annotations

import argparse
import os
import re
import struct
import sys
from dataclasses import dataclass, field


NODE_RE = re.compile(r'^node:\s*\{\s*title:\s*"([^"]+)"\s+label:\s*"((?:[^"\\]|\\.)*)"')
EDGE_RE = re.compile(r'^edge:\s*\{\s*sourcename:\s*"([^"]+)"\s+targetname:\s*"([^"]+)"(?:\s+label:\s*"([^"]+)")?')
SU_LABEL_RE = re.compile(r'^(\d+)\s+bytes\s+\(([^)]+)\)$')
DEFINE_RE = re.compile(r'^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+(0x[0-9A-Fa-f]+|\d+)\b')

STRICT_WARN_PREFIXES = ("INDIRECT_CALL:", "DYNAMIC_FRAME:", "RECURSION:")
EM_ARM = 40


@dataclass
class FuncInfo:
    title: str
    name: str
    loc: str
    bytes: int | None = None
    qual: str = "external"
    edges: list[tuple[str, str]] = field(default_factory=list)


def parse_config_h(path: str) -> dict[str, int]:
    """Parses integer `#define KEY VAL` entries from a generated `config.h`."""
    cfg: dict[str, int] = {}
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = DEFINE_RE.match(line)
            if m:
                cfg[m.group(1)] = int(m.group(2), 0)
    return cfg


def parse_su_files(
    root: str,
) -> tuple[dict[tuple[str, str], tuple[int, str, str]], dict[str, tuple[int, str, str]]]:
    """Parses `.su` files into exact `(loc, func)` and fallback `func` maps."""
    by_loc: dict[tuple[str, str], tuple[int, str, str]] = {}
    by_name: dict[str, tuple[int, str, str]] = {}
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
                        rec = (int(size_s), qual, loc)
                    except ValueError:
                        continue
                    by_loc[(loc, func)] = rec
                    by_name[func] = rec
    return by_loc, by_name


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


def apply_su_fallback(
    funcs: dict[str, FuncInfo],
    su_by_loc: dict[tuple[str, str], tuple[int, str, str]],
    su_by_name: dict[str, tuple[int, str, str]],
) -> None:
    """Fills missing `.ci` node byte sizes from `.su` data and registers `.su`-only functions."""
    known_loc_name: set[tuple[str, str]] = set()
    for info in funcs.values():
        if info.bytes is None:
            rec = su_by_loc.get((info.loc, info.name)) or su_by_name.get(info.name)
            if rec is not None:
                info.bytes, info.qual, su_loc = rec
                if not info.loc:
                    info.loc = su_loc
        if info.bytes is not None:
            known_loc_name.add((info.loc, info.name))

    for func, (su_bytes, su_qual, su_loc) in su_by_name.items():
        if func not in funcs and (su_loc, func) not in known_loc_name:
            funcs[func] = FuncInfo(
                title=func,
                name=func,
                loc=su_loc,
                bytes=su_bytes,
                qual=su_qual,
            )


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
    """Returns `(max_static_bytes, worst_chain, warnings)` for `root_title`."""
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


def _cstr(blob: bytes, off: int) -> str:
    if off < 0 or off >= len(blob):
        return ""
    end = blob.find(b"\x00", off)
    if end == -1:
        end = len(blob)
    return blob[off:end].decode("utf-8", errors="replace")


def parse_elf_apps(elf_path: str) -> list[tuple[str, str, int]]:
    """
    Extracts `(app_name, entry_fn_name, stack_size)` tuples from ELF `.apps`.

    Supports 32-bit and 64-bit ELF executables/shared objects, including PIE
    binaries using `SHT_RELA` relative relocations.
    """
    with open(elf_path, "rb") as f:
        data = f.read()
    if len(data) < 52 or data[:4] != b"\x7fELF":
        raise ValueError(f"Not an ELF binary: {elf_path}")

    ei_class = data[4]
    ei_data = data[5]
    if ei_class not in (1, 2) or ei_data not in (1, 2):
        raise ValueError(f"Unsupported ELF class/endianness in {elf_path}")

    endian = "<" if ei_data == 1 else ">"
    e_machine = struct.unpack_from(endian + "H", data, 18)[0]

    if ei_class == 1:
        e_shoff, _, _, _, _, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from(
            endian + "IIHHHHHH", data, 32
        )
        sh_fmt = endian + "IIIIIIIIII"
        ptr_fmt, ptr_size = "I", 4
    else:
        e_shoff, _, _, _, _, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from(
            endian + "QIHHHHHH", data, 40
        )
        sh_fmt = endian + "IIQQQQIIQQ"
        ptr_fmt, ptr_size = "Q", 8

    sections = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sections.append(struct.unpack_from(sh_fmt, data, off))

    if e_shstrndx >= len(sections):
        raise ValueError(f"Invalid shstrndx in {elf_path}")
    shstr_off, shstr_size = sections[e_shstrndx][4], sections[e_shstrndx][5]
    shstrtab = data[shstr_off:shstr_off + shstr_size]

    by_name: dict[str, tuple[int, ...]] = {}
    for sh in sections:
        by_name[_cstr(shstrtab, sh[0])] = sh

    apps_sh = by_name.get(".apps")
    if apps_sh is None:
        return []

    apps_addr, apps_off, apps_size = apps_sh[3], apps_sh[4], apps_sh[5]
    apps_bytes = data[apps_off:apps_off + apps_size]

    # Collect SHT_RELA addends targeting `.apps` (handles PIE host binaries).
    rela_addends: dict[int, int] = {}
    rela_fmt = endian + ("IIi" if ei_class == 1 else "QQq")
    rela_sz = struct.calcsize(rela_fmt)
    for sh in sections:
        if sh[1] == 4:  # SHT_RELA
            r_off, r_size, r_entsz = sh[4], sh[5], sh[9] or rela_sz
            for pos in range(r_off, r_off + r_size - rela_sz + 1, r_entsz):
                r_offset, _, r_addend = struct.unpack_from(rela_fmt, data, pos)
                if apps_addr <= r_offset < apps_addr + apps_size and r_addend > 0:
                    rela_addends[r_offset] = r_addend

    # Map function virtual addresses -> symbol names from .symtab (or .dynsym).
    func_by_addr: dict[int, str] = {}
    sym_sh = by_name.get(".symtab") or by_name.get(".dynsym")
    if sym_sh is not None and sym_sh[6] < len(sections):
        str_sh = sections[sym_sh[6]]
        strtab = data[str_sh[4]:str_sh[4] + str_sh[5]]
        sym_fmt = endian + ("IIIBBH" if ei_class == 1 else "IBBHQQ")
        sym_sz = struct.calcsize(sym_fmt)
        sym_entsz = sym_sh[9] or sym_sz
        for pos in range(sym_sh[4], sym_sh[4] + sym_sh[5] - sym_sz + 1, sym_entsz):
            fields = struct.unpack_from(sym_fmt, data, pos)
            if ei_class == 1:
                st_name, st_value, _, st_info, _, st_shndx = fields
            else:
                st_name, st_info, _, st_shndx, st_value, _ = fields
            if (st_info & 0xF) == 2 and st_value != 0 and st_shndx != 0:
                addr = (st_value & ~1) if e_machine == EM_ARM else st_value
                func_by_addr[addr] = _cstr(strtab, st_name)

    def read_vaddr_cstr(vaddr: int) -> str:
        if vaddr == 0:
            return ""
        for sh in sections:
            if sh[1] == 1 and sh[3] <= vaddr < sh[3] + sh[5]:  # SHT_PROGBITS
                return _cstr(data, sh[4] + (vaddr - sh[3]))
        return ""

    entry_size = 4 * ptr_size + 8
    entries: list[tuple[str, str, int]] = []
    for off in range(0, len(apps_bytes) - entry_size + 1, entry_size):
        entry_vaddr = apps_addr + off
        name_ptr, fn_ptr, _, _, stack_size = struct.unpack_from(
            endian + ptr_fmt * 4 + "I", apps_bytes, off
        )
        name_ptr = rela_addends.get(entry_vaddr, name_ptr)
        fn_ptr = rela_addends.get(entry_vaddr + ptr_size, fn_ptr)
        if fn_ptr == 0:
            continue
        if e_machine == EM_ARM:
            fn_ptr &= ~1
        fn_name = func_by_addr.get(fn_ptr, "")
        app_name = read_vaddr_cstr(name_ptr) or fn_name or f"0x{entry_vaddr:x}"
        entries.append((app_name, fn_name, stack_size))
    return entries


def main() -> int:
    ap = argparse.ArgumentParser(description="Analyze KokoOS GCC stack usage and callgraphs.")
    ap.add_argument("build_su_dir", help="Directory containing .su and .ci files")
    ap.add_argument("--target", default="host", help="Target name (host vs MCU)")
    ap.add_argument("--config", default=None, help="Path to generated config.h (auto-probed if omitted)")
    ap.add_argument("--elf", default=None, help="Path to linked ELF binary for `.apps` stack_size verification")
    ap.add_argument("--fpu", action=argparse.BooleanOptionalAction, default=None,
                    help="Override HAS_FPU (default: read from config.h; sets default ISR margin to 136 B)")
    ap.add_argument("--mpu", action=argparse.BooleanOptionalAction, default=None,
                    help="Override HAS_MPU (default: read from config.h; aligns bounds to 32 B)")
    ap.add_argument("--isr-margin", type=int, default=None,
                    help="Extra bytes for IRQ/context frame (default: 136 with FPU, else 64)")
    ap.add_argument("--pad-pct", type=int, default=25, help="Safety padding percentage")
    ap.add_argument("--min-stack", type=int, default=512, help="Minimum allowed stack_bytes")
    ap.add_argument("--all", action="store_true", help="Include all uncalled public API functions")
    ap.add_argument("--check", action="store_true",
                    help="Fail (exit 1) if any ELF `.apps` entry stack_size < recommended bound")
    ap.add_argument("--strict", action="store_true",
                    help="Fail (exit 1) on INDIRECT_CALL, DYNAMIC_FRAME, or RECURSION warnings")
    args = ap.parse_args()

    build_dir = os.path.dirname(os.path.abspath(args.build_su_dir))
    cfg_path = args.config
    if cfg_path is None:
        probe = os.path.join(build_dir, "config_include", "config.h")
        if os.path.isfile(probe):
            cfg_path = probe
    elif not os.path.isfile(cfg_path):
        print(f"Config file not found: {cfg_path}", file=sys.stderr)
        return 1

    cfg = parse_config_h(cfg_path) if cfg_path else {}
    has_fpu = args.fpu if args.fpu is not None else (cfg.get("HAS_FPU", 0) != 0)
    has_mpu = args.mpu if args.mpu is not None else (cfg.get("HAS_MPU", 0) != 0)
    isr_margin = args.isr_margin if args.isr_margin is not None else (136 if has_fpu else 64)
    align = 32 if has_mpu else 16

    elf_path = args.elf
    if elf_path is not None and not os.path.isfile(elf_path):
        print(f"ELF binary not found: {elf_path}", file=sys.stderr)
        return 1
    if elf_path is None and args.check:
        for cand in ("os.elf", "os"):
            probe = os.path.join(build_dir, cand)
            if os.path.isfile(probe):
                elf_path = probe
                break

    elf_apps: list[tuple[str, str, int]] = []
    if elf_path is not None:
        try:
            elf_apps = parse_elf_apps(elf_path)
        except (OSError, ValueError, struct.error) as exc:
            print(f"Failed to parse ELF {elf_path}: {exc}", file=sys.stderr)
            return 1

    funcs = parse_ci_files(args.build_su_dir)
    su_by_loc, su_by_name = parse_su_files(args.build_su_dir)
    apply_su_fallback(funcs, su_by_loc, su_by_name)

    if not funcs:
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
    # plus known RTOS entry roots and any entry functions registered in ELF `.apps`.
    called: set[str] = set()
    for info in funcs.values():
        for raw_dst, _ in info.edges:
            called.add(resolve_target(raw_dst, funcs, global_by_name))

    entry_suffixes = ("_main", "_worker", "_cmd", "_entry", "_on_init", "_on_exit", "_on_event", "_on_sleep", "_on_wake")
    entry_names = {"os_boot", "idle_entry", "main", "SysTick_Handler", "PendSV_Handler", "Reset_Handler"}
    entry_names.update(fn_name for _, fn_name, _ in elf_apps if fn_name)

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

    print(
        f"=== KokoOS Static Stack Analysis (target={args.target}, fpu={int(has_fpu)}, "
        f"mpu={int(has_mpu)}, isr_margin={isr_margin}B, pad={args.pad_pct}%, align={align}B) ==="
    )
    if args.target == "host":
        print("[NOTE] TARGET=host uses glibc + ucontext_t frames; host binaries require much larger stacks (e.g. 8192-65536 B) than MCU targets.")

    any_warnings = 0
    strict_failures = 0
    rec_by_name: dict[str, int] = {}

    for r in roots:
        raw_bytes, chain, warns = analyze_root(r, funcs, global_by_name)
        if args.target == "host":
            warns.append("HOST_GLIBC: ucontext/printf stack usage is not bounded by bare-metal -fstack-usage")
        padded = int((raw_bytes + isr_margin) * (100 + args.pad_pct) / 100)
        rec = align_up(max(args.min_stack, padded), align)
        info = funcs[r]
        rec_by_name[info.name] = max(rec_by_name.get(info.name, 0), rec)

        status = "WARN" if warns else "OK"
        print(f"\n[{status}] {info.name} ({info.loc})")
        print(f"  Static call-chain max : {raw_bytes} B")
        print(f"  Recommended (>={args.min_stack})   : {rec} B  (raw {raw_bytes} + isr {isr_margin} + {args.pad_pct}% pad, {align}B aligned)")
        print(f"  Critical path         : {' -> '.join(chain)}")
        for w in warns:
            any_warnings += 1
            if w.startswith(STRICT_WARN_PREFIXES):
                strict_failures += 1
            print(f"  [WARN] {w}")

    check_failures = 0
    if elf_apps:
        print(f"\n=== ELF `.apps` Stack Check ({elf_path}) ===")
        for app_name, fn_name, stack_size in elf_apps:
            rec = rec_by_name.get(fn_name)
            if rec is None:
                print(f"  [WARN] '{app_name}' ({fn_name or 'unknown'}): not found in .su/.ci data (ELF stack_size={stack_size} B)")
                if args.check:
                    check_failures += 1
            elif rec > stack_size:
                print(f"  [FAIL] '{app_name}' ({fn_name}): recommended {rec} B > ELF stack_size {stack_size} B")
                check_failures += 1
            else:
                print(f"  [PASS] '{app_name}' ({fn_name}): recommended {rec} B <= ELF stack_size {stack_size} B")
    elif args.check and elf_path is not None:
        print(f"\n[WARN] No `.apps` entries found in {elf_path}")

    print(f"\nSummary: analyzed {len(roots)} root(s), {any_warnings} warning(s) emitted where static sizing may underestimate.")
    if args.check and check_failures:
        print(f"[FAIL] --check failed: {check_failures} `.apps` stack check failure(s).", file=sys.stderr)
        return 1
    if args.strict and strict_failures:
        print(f"[FAIL] --strict failed: {strict_failures} indirect/dynamic/recursion hazard(s).", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
