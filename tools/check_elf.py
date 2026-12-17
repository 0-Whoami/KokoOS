#!/usr/bin/env python3
"""Verify KokoOS ELF structural invariants using Python stdlib only."""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

EI_CLASS_32 = 1
EI_CLASS_64 = 2
ET_EXEC = 2
EM_ARM = 40
SHT_SYMTAB = 2
SHT_NOBITS = 8
SHF_ALLOC = 0x2


class ElfError(RuntimeError):
    pass


def read_cstr(buf: bytes, off: int) -> str:
    if off < 0 or off >= len(buf):
        return ""
    end = buf.find(b"\x00", off)
    if end < 0:
        end = len(buf)
    return buf[off:end].decode("utf-8", errors="replace")


def parse_elf(data: bytes) -> dict:
    if len(data) < 52 or data[:4] != b"\x7fELF":
        raise ElfError("not a valid ELF binary")
    ei_class = data[4]
    ei_data = data[5]
    if ei_data != 1:
        raise ElfError("only little-endian ELF binaries are supported")

    if ei_class == EI_CLASS_32:
        e_type, e_machine, _, _, _, e_shoff, _, _, _, _, e_shentsize, e_shnum, e_shstrndx = (
            struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
        )
        sh_fmt = "<IIIIIIIIII"
        sym_fmt = "<IIIBBH"
        ptr_fmt = "<I"
        is_64 = False
    elif ei_class == EI_CLASS_64:
        e_type, e_machine, _, _, _, e_shoff, _, _, _, _, e_shentsize, e_shnum, e_shstrndx = (
            struct.unpack_from("<HHIQQQIHHHHHH", data, 16)
        )
        sh_fmt = "<IIQQQQIIQQ"
        sym_fmt = "<IBBHQQ"
        ptr_fmt = "<Q"
        is_64 = True
    else:
        raise ElfError(f"unsupported ELF class {ei_class}")

    sections = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        fields = struct.unpack_from(sh_fmt, data, off)
        sections.append({
            "name_off": fields[0],
            "type": fields[1],
            "flags": fields[2],
            "addr": fields[3],
            "offset": fields[4],
            "size": fields[5],
            "link": fields[6],
            "info": fields[7],
            "addralign": fields[8],
            "entsize": fields[9],
        })

    shstr = data[sections[e_shstrndx]["offset"] : sections[e_shstrndx]["offset"] + sections[e_shstrndx]["size"]]
    for s in sections:
        s["name"] = read_cstr(shstr, s["name_off"])

    symbols: dict[str, int] = {}
    for s in sections:
        if s["type"] == SHT_SYMTAB and s["entsize"] > 0:
            strsec = sections[s["link"]]
            strtab = data[strsec["offset"] : strsec["offset"] + strsec["size"]]
            count = s["size"] // s["entsize"]
            for i in range(count):
                sym_off = s["offset"] + i * s["entsize"]
                if is_64:
                    st_name, _, _, _, st_value, _ = struct.unpack_from(sym_fmt, data, sym_off)
                else:
                    st_name, st_value, _, _, _, _ = struct.unpack_from(sym_fmt, data, sym_off)
                if st_name:
                    name = read_cstr(strtab, st_name)
                    if name:
                        symbols[name] = st_value

    return {
        "is_64": is_64,
        "e_type": e_type,
        "e_machine": e_machine,
        "ptr_fmt": ptr_fmt,
        "ptr_size": 8 if is_64 else 4,
        "sections": sections,
        "symbols": symbols,
    }


def va_to_file_offset(sections: list[dict], va: int) -> int | None:
    for s in sections:
        if s["type"] == SHT_NOBITS or (s["flags"] & SHF_ALLOC) == 0:
            continue
        start = s["addr"]
        end = start + s["size"]
        if start <= va < end:
            return s["offset"] + (va - start)
    return None


def section_span_bytes(data: bytes, elf: dict, start_sym: str, stop_sym: str, entry_size: int) -> bytes:
    syms = elf["symbols"]
    if start_sym not in syms or stop_sym not in syms:
        return b""
    start = syms[start_sym]
    stop = syms[stop_sym]
    if stop < start:
        raise ElfError(f"{stop_sym} (0x{stop:x}) < {start_sym} (0x{start:x})")
    span = stop - start
    if span == 0:
        return b""
    if entry_size and (span % entry_size) != 0:
        raise ElfError(f"section [{start_sym}, {stop_sym}) size {span} not multiple of {entry_size}")
    off = va_to_file_offset(elf["sections"], start)
    if off is None or off + span > len(data):
        return b""
    return data[off : off + span]


def check_elf(path: Path, max_flash: int | None, max_bss: int | None) -> None:
    data = path.read_bytes()
    elf = parse_elf(data)
    syms = elf["symbols"]

    for req in ("__start_tcbs", "__start_tcbs_0", "__stop_tcbs_0", "__stop_tcbs"):
        if req not in syms:
            raise ElfError(f"missing TCB linker symbol: {req}")

    tcb_size = syms["__stop_tcbs_0"] - syms["__start_tcbs_0"]
    total_tcbs = syms["__stop_tcbs"] - syms["__start_tcbs"]
    if tcb_size <= 0:
        raise ElfError("empty .bss.tcbs.0 idle TCB")
    if total_tcbs % tcb_size != 0:
        raise ElfError(f"TCB array stride mismatch: total={total_tcbs}, idle={tcb_size}")
    if total_tcbs > 32 * tcb_size:
        raise ElfError(f"total tasks ({total_tcbs // tcb_size}) exceed 32-task limit")

    # Budget checks if requested
    flash_bytes = sum(
        s["size"]
        for s in elf["sections"]
        if (s["flags"] & SHF_ALLOC) and s["type"] != SHT_NOBITS and s["name"].startswith((".text", ".rodata", ".data", ".kokoos_ro"))
    )
    bss_bytes = sum(
        s["size"]
        for s in elf["sections"]
        if (s["flags"] & SHF_ALLOC) and s["type"] == SHT_NOBITS
    )
    if max_flash is not None and flash_bytes > max_flash:
        raise ElfError(f"flash footprint {flash_bytes} B exceeds budget {max_flash} B")
    if max_bss is not None and bss_bytes > max_bss:
        raise ElfError(f".bss footprint {bss_bytes} B exceeds budget {max_bss} B")

    # Direct VA inspection on statically linked ARM ET_EXEC firmware
    if elf["e_machine"] == EM_ARM and elf["e_type"] == ET_EXEC:
        apps_raw = section_span_bytes(data, elf, "__start_apps", "__stop_apps", 24)
        app_names: set[str] = set()
        for off in range(0, len(apps_raw), 24):
            name_va, entry_va, tcb_va, stk_va, stk_sz, roles, _, prio, _ = struct.unpack_from("<IIIIIBBBB", apps_raw, off)
            if name_va == 0:
                raise ElfError("app entry has NULL name")
            name_off = va_to_file_offset(elf["sections"], name_va)
            name = read_cstr(data, name_off) if name_off is not None else ""
            if not name:
                raise ElfError(f"app entry at offset {off} has empty name")
            if name in app_names:
                raise ElfError(f"duplicate app name: {name}")
            app_names.add(name)
            if entry_va != 0 and (entry_va & 1) == 0:
                raise ElfError(f"app '{name}' entry 0x{entry_va:x} missing ARM Thumb bit")
            if stk_sz and (stk_va & 7) != 0:
                raise ElfError(f"app '{name}' stack 0x{stk_va:x} not 8-byte aligned")

        devs_raw = section_span_bytes(data, elf, "__start_devices", "__stop_devices", 12)
        dev_names: set[str] = set()
        for off in range(0, len(devs_raw), 12):
            name_va, ops_va, _ = struct.unpack_from("<III", devs_raw, off)
            if name_va == 0 or ops_va == 0:
                raise ElfError("device entry has NULL name or ops")
            name_off = va_to_file_offset(elf["sections"], name_va)
            name = read_cstr(data, name_off) if name_off is not None else ""
            if not name:
                raise ElfError(f"device entry at offset {off} has empty name")
            if name in dev_names:
                raise ElfError(f"duplicate device name: {name}")
            dev_names.add(name)

    print(f"  ELF OK ({path}: tcbs={total_tcbs // tcb_size}x{tcb_size}B, alloc_ro_rw={flash_bytes}B, nobits={bss_bytes}B)")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path, help="Path to linked ELF binary")
    parser.add_argument("--max-flash", type=int, default=None, help="Optional flash budget in bytes")
    parser.add_argument("--max-bss", type=int, default=None, help="Optional BSS budget in bytes")
    args = parser.parse_args()

    try:
        check_elf(args.elf, args.max_flash, args.max_bss)
    except (OSError, ElfError, struct.error) as err:
        print(f"ELF CHECK FAILED ({args.elf}): {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
