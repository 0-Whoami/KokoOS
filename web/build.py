#!/usr/bin/env python3
"""Zero-dependency static site and documentation compiler for KokoOS.

Compiles Markdown documentation from ``docs/`` and ``kernel/`` into themed,
depth-relative HTML pages under ``web/dist/``, copies static web assets,
bundles Doxygen output (or generates a themed fallback), and emits a
client-side ``search-index.json``.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import html
import json
import os
from pathlib import Path
import re
import shutil
import sys


REPO_URL = "https://github.com/0-Whoami/KokoOS"
REPO_BLOB_BASE = f"{REPO_URL}/blob/master/"

GITHUB_ALERTS = {
    "NOTE": ("note", "Note"),
    "TIP": ("tip", "Tip"),
    "IMPORTANT": ("important", "Important"),
    "WARNING": ("warning", "Warning"),
    "CAUTION": ("caution", "Caution"),
}

THEME_INIT_SCRIPT = """<script>
(function () {
  try {
    var t = localStorage.getItem("kokoos-theme");
    document.documentElement.dataset.theme = t === "blueprint" ? "blueprint" : "obsidian";
  } catch (e) {
    document.documentElement.dataset.theme = "obsidian";
  }
})();
</script>"""

GOOGLE_FONTS_HTML = """<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&family=JetBrains+Mono:wght@400;500;600&family=Space+Grotesk:wght@500;600;700&display=swap" rel="stylesheet">"""


@dataclass(frozen=True)
class DocSpec:
    """Metadata and routing specification for one compiled Markdown page."""

    src_rel: str
    out_dir_rel: str
    nav_title: str
    section: str
    order: int


@dataclass
class HeadingInfo:
    """Heading entry extracted for TOC and search indexing."""

    level: int
    id: str
    text: str


@dataclass
class CompiledPage:
    """Rendered documentation page ready for HTML template assembly."""

    spec: DocSpec
    title: str
    body_html: str
    headings: list[HeadingInfo] = field(default_factory=list)
    plain_text: str = ""
    excerpt: str = ""
    has_h1: bool = False


def slugify_kebab(name: str) -> str:
    """Convert a filename stem into a lowercase kebab-case route slug."""
    stem = Path(name).stem
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1-\2", stem)
    s = re.sub(r"[^a-zA-Z0-9]+", "-", s).strip("-").lower()
    return s or "page"


def slugify_heading(text: str, seen: dict[str, int]) -> str:
    """Generate a deterministic, unique GitHub-style heading anchor ID."""
    base = text.strip().lower()
    base = re.sub(r"[^\w\s-]", "", base)
    base = re.sub(r"\s+", "-", base).strip("-")
    if not base:
        base = "section"
    count = seen.get(base, 0)
    seen[base] = count + 1
    return base if count == 0 else f"{base}-{count + 1}"


def strip_markdown_inline(text: str) -> str:
    """Strip inline Markdown/HTML syntax to obtain readable plain text."""
    s = re.sub(r"`+([^`]+)`+", r"\1", text)
    s = re.sub(r"!\[([^\]]*)\]\([^)]+\)", r"\1", s)
    s = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", s)
    s = re.sub(r"<[^>]+>", "", s)
    s = re.sub(r"(\*\*|__|~~|\*|_)", "", s)
    s = html.unescape(s)
    return re.sub(r"\s+", " ", s).strip()


def split_fragment(url: str) -> tuple[str, str]:
    """Split a URL into (path_part, fragment_without_hash)."""
    if "#" in url:
        path_part, frag = url.split("#", 1)
        return path_part, frag
    return url, ""


def rel_url(from_dir: str, to_path: str, is_dir: bool = False) -> str:
    """Compute a clean POSIX relative URL from ``from_dir`` to ``to_path``."""
    from_norm = from_dir.strip("/") or "."
    to_norm = to_path.strip("/") or "."
    rel = os.path.relpath(to_norm, start=from_norm).replace(os.sep, "/")
    if is_dir:
        if rel == ".":
            return "./"
        return rel.rstrip("/") + "/"
    return rel


def build_doc_manifest(repo_root: Path) -> tuple[list[DocSpec], dict[str, str]]:
    """Discover all Markdown docs and asset files in book reading order."""
    curated: list[tuple[str, str, str, str]] = [
        ("docs/README.md", "docs", "Documentation Home", "Overview"),
        ("docs/guide/Getting-Started.md", "docs/guide/getting-started", "Getting Started", "Part I — Guide"),
        ("docs/guide/App-Development.md", "docs/guide/app-development", "App Development", "Part I — Guide"),
        ("docs/guide/Reading-Guide.md", "docs/guide/reading-guide", "Codebase Reading Guide", "Part I — Guide"),
        ("docs/reference/Build-and-Config.md", "docs/reference/build-and-config", "Build & Configuration", "Part II — Reference"),
        ("docs/reference/OS-API-Reference.md", "docs/reference/os-api-reference", "OS API & Driver Reference", "Part II — Reference"),
        ("docs/internals/Architecture.md", "docs/internals/architecture", "Architecture & Boot Flow", "Part III — Internals"),
        ("docs/internals/Porting-and-Hardware-Accel.md", "docs/internals/porting-and-hardware-accel", "Porting & Hardware Accel", "Part III — Internals"),
        ("kernel/readme.md", "docs/kernel/readme", "Kernel README", "Kernel Submodule"),
        ("kernel/docs/architecture.md", "docs/kernel/architecture", "Kernel Architecture", "Kernel Submodule"),
        ("kernel/docs/scheduler-and-sync.md", "docs/kernel/scheduler-and-sync", "Scheduler & Sync", "Kernel Submodule"),
        ("kernel/docs/arch-porting.md", "docs/kernel/arch-porting", "Arch Porting Guide", "Kernel Submodule"),
    ]

    specs: list[DocSpec] = []
    seen_srcs: set[str] = set()
    for src_rel, out_dir_rel, title, section in curated:
        if (repo_root / src_rel).is_file():
            specs.append(DocSpec(src_rel, out_dir_rel, title, section, len(specs)))
            seen_srcs.add(src_rel)

    discovery_groups = [
        ("docs/guide", "docs/guide", "Part I — Guide"),
        ("docs/reference", "docs/reference", "Part II — Reference"),
        ("docs/internals", "docs/internals", "Part III — Internals"),
        ("kernel/docs", "docs/kernel", "Kernel Submodule"),
    ]
    for src_dir_rel, out_prefix, section in discovery_groups:
        src_dir = repo_root / src_dir_rel
        if not src_dir.is_dir():
            continue
        for md_file in sorted(src_dir.glob("*.md")):
            rel_str = md_file.relative_to(repo_root).as_posix()
            if rel_str in seen_srcs:
                continue
            slug = slugify_kebab(md_file.name)
            nice_title = md_file.stem.replace("-", " ").replace("_", " ").title()
            specs.append(DocSpec(rel_str, f"{out_prefix}/{slug}", nice_title, section, len(specs)))
            seen_srcs.add(rel_str)

    asset_map: dict[str, str] = {}
    for src_root_rel, out_root_rel in (("docs", "docs"), ("kernel/docs", "docs/kernel")):
        src_root = repo_root / src_root_rel
        if not src_root.is_dir():
            continue
        for item in sorted(src_root.rglob("*")):
            if not item.is_file() or item.suffix.lower() == ".md":
                continue
            src_rel = item.relative_to(repo_root).as_posix()
            sub_rel = item.relative_to(src_root).as_posix()
            asset_map[src_rel] = f"{out_root_rel}/{sub_rel}"

    return specs, asset_map


class LinkRewriter:
    """Rewrites relative Markdown/HTML links and asset URLs for compiled HTML."""

    def __init__(
        self,
        repo_root: Path,
        src_rel: str,
        out_dir_rel: str,
        doc_routes: dict[str, str],
        asset_routes: dict[str, str],
    ) -> None:
        self.repo_root = repo_root
        self.src_path = (repo_root / src_rel).resolve()
        self.out_dir_rel = out_dir_rel
        self.doc_routes = doc_routes
        self.asset_routes = asset_routes

    def rewrite(self, raw_url: str) -> str:
        url = raw_url.strip()
        if not url or url.startswith(("#", "mailto:", "tel:", "javascript:", "data:")):
            return url
        if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*://", url):
            return url

        path_part, frag = split_fragment(url)
        if not path_part:
            return f"#{frag}" if frag else url

        candidate = (self.src_path.parent / path_part).resolve()
        if not candidate.exists() and not path_part.startswith("."):
            repo_candidate = (self.repo_root / path_part).resolve()
            if repo_candidate.exists():
                candidate = repo_candidate

        try:
            repo_rel = candidate.relative_to(self.repo_root.resolve()).as_posix()
        except ValueError:
            return url

        if repo_rel in self.doc_routes:
            target_dir = self.doc_routes[repo_rel]
            if target_dir == self.out_dir_rel and frag:
                return f"#{frag}"
            rewritten = rel_url(self.out_dir_rel, target_dir, is_dir=True)
            return f"{rewritten}#{frag}" if frag else rewritten

        if repo_rel in self.asset_routes:
            rewritten = rel_url(self.out_dir_rel, self.asset_routes[repo_rel], is_dir=False)
            return f"{rewritten}#{frag}" if frag else rewritten

        clean_rel = repo_rel.rstrip("/")
        suffix = f"#{frag}" if frag else ""
        return f"{REPO_BLOB_BASE}{clean_rel}{suffix}"


def find_closing_paren(text: str, start_idx: int) -> int:
    """Find matching closing parenthesis in a Markdown link/image destination."""
    depth = 1
    i = start_idx
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "\\":
            i += 2
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def find_closing_bracket(text: str, start_idx: int) -> int:
    """Find matching closing bracket in ``[label]`` allowing nested ``[...]``."""
    depth = 1
    i = start_idx
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "\\":
            i += 2
            continue
        if ch == "`":
            tick_end = i + 1
            while tick_end < n and text[tick_end] == "`":
                tick_end += 1
            close = text.find(text[i:tick_end], tick_end)
            if close != -1:
                i = close + (tick_end - i)
                continue
        if ch == "[":
            depth += 1
        elif ch == "]":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def parse_link_destination(raw_dest: str) -> tuple[str, str]:
    """Split ``url "optional title"`` inside ``(...)``."""
    s = raw_dest.strip()
    if s.startswith("<"):
        end_angle = s.find(">")
        if end_angle != -1:
            url = s[1:end_angle].strip()
            rest = s[end_angle + 1 :].strip()
            title = rest.strip("\"'") if rest else ""
            return url, title
    m = re.match(r'^(\S+?)(?:\s+["\'](.*)["\'])?$', s)
    if m:
        return m.group(1), m.group(2) or ""
    return s, ""


class MarkdownParser:
    """Pure-stdlib GFM-compatible Markdown parser with callouts, tables, and TOC."""

    def __init__(self, rewriter: LinkRewriter) -> None:
        self.rewriter = rewriter
        self.headings: list[HeadingInfo] = []
        self.seen_ids: dict[str, int] = {}

    def rewrite_html_attrs(self, raw_html: str) -> str:
        """Rewrite relative ``href`` and ``src`` attributes inside inline/block HTML."""

        def _repl(match: re.Match[str]) -> str:
            attr = match.group(1)
            quote = match.group(2)
            val = match.group(3)
            rewritten = self.rewriter.rewrite(val)
            return f"{attr}={quote}{html.escape(rewritten, quote=True)}{quote}"

        return re.sub(r'\b(href|src)\s*=\s*(["\'])([^"\']*)\2', _repl, raw_html)

    def render_inline(self, text: str) -> str:
        """Render inline Markdown formatting while preserving code spans and identifiers."""
        tokens: list[str] = []

        def stash(rendered: str) -> str:
            idx = len(tokens)
            tokens.append(rendered)
            return f"\x00T{idx}\x00"

        # 1. Extract inline code spans (`...` or ``...``)
        out_chars: list[str] = []
        i = 0
        n = len(text)
        while i < n:
            if text[i] == "\\" and i + 1 < n and text[i + 1] in "\\`*_{}[]()#+-.!|<>~":
                out_chars.append(html.escape(text[i + 1]))
                i += 2
                continue
            if text[i] == "`":
                j = i + 1
                while j < n and text[j] == "`":
                    j += 1
                fence = text[i:j]
                close = text.find(fence, j)
                if close != -1:
                    code_inner = text[j:close]
                    if len(code_inner) >= 2 and code_inner.startswith(" ") and code_inner.endswith(" ") and code_inner.strip():
                        code_inner = code_inner[1:-1]
                    out_chars.append(stash(f'<code class="code-inline">{html.escape(code_inner)}</code>'))
                    i = close + len(fence)
                    continue
            out_chars.append(text[i])
            i += 1
        s = "".join(out_chars)

        # 2. Extract autolinks <https://...>
        def _autolink(m: re.Match[str]) -> str:
            url = m.group(1)
            esc = html.escape(url, quote=True)
            return stash(f'<a href="{esc}" target="_blank" rel="noopener noreferrer">{html.escape(url)}</a>')

        s = re.sub(r"<(https?://[^>\s]+)>", _autolink, s)

        # 3. Extract inline HTML tags (<br>, <a>...</a>, <img>, <code>, <em>, <strong>, etc.)
        s = re.sub(
            r"</?[a-zA-Z][a-zA-Z0-9-]*(?:\s+[^<>]*)?/?>",
            lambda m: stash(self.rewrite_html_attrs(m.group(0))),
            s,
        )

        # 4. Extract Markdown images and links
        linked: list[str] = []
        i = 0
        n = len(s)
        while i < n:
            is_image = s[i] == "!" and i + 1 < n and s[i + 1] == "["
            if is_image or s[i] == "[":
                label_start = i + 2 if is_image else i + 1
                label_end = find_closing_bracket(s, label_start)
                if label_end != -1 and label_end + 1 < n and s[label_end + 1] == "(":
                    dest_end = find_closing_paren(s, label_end + 2)
                    if dest_end != -1:
                        label_raw = s[label_start:label_end]
                        dest_raw = s[label_end + 2 : dest_end]
                        url_raw, title_raw = parse_link_destination(dest_raw)
                        url = self.rewriter.rewrite(url_raw)
                        esc_url = html.escape(url, quote=True)
                        title_attr = f' title="{html.escape(title_raw, quote=True)}"' if title_raw else ""
                        if is_image:
                            alt = html.escape(strip_markdown_inline(label_raw), quote=True)
                            linked.append(stash(f'<img src="{esc_url}" alt="{alt}" loading="lazy"{title_attr}>'))
                        else:
                            label_html = self._format_inline_text(label_raw, tokens)
                            ext_attrs = ' target="_blank" rel="noopener noreferrer"' if url.startswith(("http://", "https://")) else ""
                            linked.append(stash(f'<a href="{esc_url}"{title_attr}{ext_attrs}>{label_html}</a>'))
                        i = dest_end + 1
                        continue
            linked.append(s[i])
            i += 1
        s = "".join(linked)

        return self._format_inline_text(s, tokens)

    def _format_inline_text(self, s: str, tokens: list[str]) -> str:
        """Escape plain text, apply emphasis/strikethrough, and restore tokens."""
        # Protect already-stashed placeholders before escaping
        parts = re.split(r"(\x00T\d+\x00)", s)
        escaped_parts: list[str] = []
        for part in parts:
            if part.startswith("\x00T") and part.endswith("\x00"):
                escaped_parts.append(part)
            else:
                escaped_parts.append(html.escape(part, quote=False))
        res = "".join(escaped_parts)

        # Bold (**...** or __...__)
        res = re.sub(r"\*\*(?=\S)(.+?)(?<=\S)\*\*", r"<strong>\1</strong>", res)
        res = re.sub(r"(?<![A-Za-z0-9_])__(?=\S)(.+?)(?<=\S)__(?![A-Za-z0-9_])", r"<strong>\1</strong>", res)

        # Strikethrough (~~...~~)
        res = re.sub(r"~~(?=\S)(.+?)(?<=\S)~~", r"<del>\1</del>", res)

        # Italic (*...* or _..._ bounded away from snake_case identifiers)
        res = re.sub(r"(?<!\*)\*(?=\S)(.+?)(?<=\S)\*(?!\*)", r"<em>\1</em>", res)
        res = re.sub(r"(?<![A-Za-z0-9_])_(?=\S)(.+?)(?<=\S)_(?![A-Za-z0-9_])", r"<em>\1</em>", res)

        # Restore stashed tokens (supporting nested tokens inside links)
        while "\x00T" in res:
            next_res = re.sub(r"\x00T(\d+)\x00", lambda m: tokens[int(m.group(1))], res)
            if next_res == res:
                break
            res = next_res
        return res

    @staticmethod
    def split_table_row(line: str) -> list[str]:
        """Split a GFM table row on unescaped ``|`` outside backticks."""
        s = line.strip()
        if s.startswith("|"):
            s = s[1:]
        if s.endswith("|") and not s.endswith("\\|"):
            s = s[:-1]

        cells: list[str] = []
        buf: list[str] = []
        in_ticks = 0
        i = 0
        n = len(s)
        while i < n:
            ch = s[i]
            if ch == "\\" and i + 1 < n and s[i + 1] == "|":
                buf.append("|")
                i += 2
                continue
            if ch == "`":
                j = i + 1
                while j < n and s[j] == "`":
                    j += 1
                tick_len = j - i
                if in_ticks == 0:
                    in_ticks = tick_len
                elif in_ticks == tick_len:
                    in_ticks = 0
                buf.append(s[i:j])
                i = j
                continue
            if ch == "|" and in_ticks == 0:
                cells.append("".join(buf).strip())
                buf.clear()
                i += 1
                continue
            buf.append(ch)
            i += 1
        cells.append("".join(buf).strip())
        return cells

    @staticmethod
    def is_table_separator(line: str) -> list[str] | None:
        """Return column alignments if ``line`` is a valid GFM table separator."""
        stripped = line.strip()
        if "|" not in stripped and "-" not in stripped:
            return None
        if not re.match(r"^\|?\s*:?-{1,}:?\s*(?:\|\s*:?-{1,}:?\s*)*\|?$", stripped):
            return None
        raw_cells = MarkdownParser.split_table_row(stripped)
        aligns: list[str] = []
        for cell in raw_cells:
            c = cell.strip()
            if not re.match(r"^:?-{1,}:?$", c):
                return None
            left = c.startswith(":")
            right = c.endswith(":")
            if left and right:
                aligns.append("center")
            elif right:
                aligns.append("right")
            elif left:
                aligns.append("left")
            else:
                aligns.append("")
        return aligns

    def render_code_block(self, lang: str, lines: list[str]) -> str:
        """Render a fenced code block with language badge and copy button."""
        clean_lang = re.sub(r"[^a-zA-Z0-9_+-]", "", lang.strip().split()[0]) if lang.strip() else "text"
        label = clean_lang.upper() if clean_lang else "TEXT"
        code_text = "\n".join(lines)
        escaped = html.escape(code_text)
        return (
            f'<div class="code-block" data-lang="{html.escape(clean_lang, quote=True)}">'
            f'<div class="code-block__header">'
            f'<span class="code-block__lang">{html.escape(label)}</span>'
            f'<button class="code-block__copy" type="button" data-copy-code aria-label="Copy {html.escape(label)} code">'
            f'Copy</button></div>'
            f'<pre class="code-block__pre"><code class="language-{html.escape(clean_lang, quote=True)}">{escaped}</code></pre>'
            f"</div>"
        )

    @staticmethod
    def is_block_boundary(lines: list[str], idx: int) -> bool:
        """Return True if ``lines[idx]`` starts a distinct Markdown block element."""
        line = lines[idx]
        if not line.strip():
            return True
        if re.match(r"^\s{0,3}(`{3,}|~{3,})", line):
            return True
        if re.match(r"^\s{0,3}#{1,6}\s+", line):
            return True
        if re.match(r"^\s{0,3}>\s?", line):
            return True
        if re.match(r"^\s{0,3}(?:(\*\s*){3,}|(-\s*){3,}|(_\s*){3,})$", line):
            return True
        if re.match(r"^\s{0,3}(?:[-*+]|\d+\.)\s+", line):
            return True
        if "|" in line and idx + 1 < len(lines) and MarkdownParser.is_table_separator(lines[idx + 1]) is not None:
            return True
        if re.match(r"^\s{0,3}<(?:img|p|div|table|details|summary|figure|figcaption|hr)\b", line, re.I):
            return True
        return False

    def parse_blocks(self, lines: list[str], top_level: bool = False) -> str:
        """Parse a sequence of Markdown lines into HTML blocks."""
        blocks: list[str] = []
        i = 0
        n = len(lines)

        while i < n:
            line = lines[i]
            if not line.strip():
                i += 1
                continue

            # 1. Fenced code block
            fence_m = re.match(r"^\s{0,3}(`{3,}|~{3,})(.*)$", line)
            if fence_m:
                fence_str = fence_m.group(1)
                fence_char = fence_str[0]
                fence_len = len(fence_str)
                lang = fence_m.group(2).strip()
                i += 1
                code_lines: list[str] = []
                close_re = re.compile(rf"^\s{{0,3}}{re.escape(fence_char)}{{{fence_len},}}\s*$")
                while i < n and not close_re.match(lines[i]):
                    code_lines.append(lines[i])
                    i += 1
                if i < n:
                    i += 1
                blocks.append(self.render_code_block(lang, code_lines))
                continue

            # 2. ATX heading
            head_m = re.match(r"^\s{0,3}(#{1,6})\s+(.*?)(?:\s+#+\s*)?$", line)
            if head_m:
                level = len(head_m.group(1))
                raw_text = head_m.group(2).strip()
                plain = strip_markdown_inline(raw_text)
                hid = slugify_heading(plain, self.seen_ids)
                if top_level and level in (1, 2, 3, 4):
                    self.headings.append(HeadingInfo(level=level, id=hid, text=plain))
                inner_html = self.render_inline(raw_text)
                anchor = (
                    f' <a class="heading-anchor" href="#{html.escape(hid, quote=True)}" '
                    f'aria-label="Link to section {html.escape(plain, quote=True)}">#</a>'
                    if level in (2, 3, 4)
                    else ""
                )
                cls = "doc-title" if level == 1 else f"doc-h{level}"
                blocks.append(f'<h{level} id="{html.escape(hid, quote=True)}" class="{cls}">{inner_html}{anchor}</h{level}>')
                i += 1
                continue

            # 3. Horizontal rule
            if re.match(r"^\s{0,3}(?:(\*\s*){3,}|(-\s*){3,}|(_\s*){3,})$", line):
                blocks.append('<hr class="doc-hr">')
                i += 1
                continue

            # 4. Blockquote / GitHub Alert Callout
            if re.match(r"^\s{0,3}>", line):
                quote_lines: list[str] = []
                while i < n:
                    qm = re.match(r"^\s{0,3}>\s?(.*)$", lines[i])
                    if qm:
                        quote_lines.append(qm.group(1))
                        i += 1
                    elif lines[i].strip() and not self.is_block_boundary(lines, i):
                        quote_lines.append(lines[i].strip())
                        i += 1
                    else:
                        break
                first_non_empty = next((idx for idx, ql in enumerate(quote_lines) if ql.strip()), -1)
                alert_m = (
                    re.match(r"^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*(.*)$", quote_lines[first_non_empty].strip(), re.I)
                    if first_non_empty != -1
                    else None
                )
                if alert_m:
                    kind_key = alert_m.group(1).upper()
                    cls_mod, label = GITHUB_ALERTS[kind_key]
                    rest_first = alert_m.group(2).strip()
                    body_lines = ([rest_first] if rest_first else []) + quote_lines[first_non_empty + 1 :]
                    body_html = self.parse_blocks(body_lines, top_level=False)
                    blocks.append(
                        f'<aside class="callout callout--{cls_mod}">'
                        f'<div class="callout__title">{label}</div>'
                        f'<div class="callout__body">{body_html}</div>'
                        f"</aside>"
                    )
                else:
                    body_html = self.parse_blocks(quote_lines, top_level=False)
                    blocks.append(f'<blockquote class="doc-blockquote">{body_html}</blockquote>')
                continue

            # 5. GFM Pipe Table
            if "|" in line and i + 1 < n:
                aligns = self.is_table_separator(lines[i + 1])
                if aligns is not None:
                    headers = self.split_table_row(line)
                    ncols = max(len(headers), len(aligns))
                    i += 2
                    body_rows: list[list[str]] = []
                    while i < n and lines[i].strip() and "|" in lines[i] and not re.match(r"^\s{0,3}(#{1,6}\s+|```|~~~|>)", lines[i]):
                        body_rows.append(self.split_table_row(lines[i]))
                        i += 1

                    thead_cells = []
                    for col in range(ncols):
                        val = headers[col] if col < len(headers) else ""
                        align = aligns[col] if col < len(aligns) else ""
                        style = f' style="text-align:{align}"' if align else ""
                        thead_cells.append(f"<th{style}>{self.render_inline(val)}</th>")

                    tbody_rows = []
                    for row in body_rows:
                        tds = []
                        for col in range(ncols):
                            val = row[col] if col < len(row) else ""
                            align = aligns[col] if col < len(aligns) else ""
                            style = f' style="text-align:{align}"' if align else ""
                            tds.append(f"<td{style}>{self.render_inline(val)}</td>")
                        tbody_rows.append(f"<tr>{''.join(tds)}</tr>")

                    blocks.append(
                        '<div class="table-wrap"><table class="doc-table">'
                        f"<thead><tr>{''.join(thead_cells)}</tr></thead>"
                        f"<tbody>{''.join(tbody_rows)}</tbody>"
                        "</table></div>"
                    )
                    continue

            # 6. Lists (ordered & unordered)
            list_m = re.match(r"^(\s{0,3})([-*+]|\d+\.)\s+(.*)$", line)
            if list_m:
                ordered = list_m.group(2)[0].isdigit()
                tag = "ol" if ordered else "ul"
                start_attr = ""
                if ordered and int(list_m.group(2)[:-1]) != 1:
                    start_attr = f' start="{int(list_m.group(2)[:-1])}"'
                base_indent = len(list_m.group(1))
                items_html: list[str] = []

                while i < n:
                    cur_m = re.match(r"^(\s{0,3})([-*+]|\d+\.)\s+(.*)$", lines[i])
                    if not cur_m:
                        break
                    cur_ordered = cur_m.group(2)[0].isdigit()
                    cur_indent = len(cur_m.group(1))
                    if cur_ordered != ordered or cur_indent != base_indent:
                        break

                    content_indent = cur_indent + len(cur_m.group(2)) + 1
                    item_lines = [cur_m.group(3)]
                    i += 1
                    in_fence = False
                    fence_char = ""
                    fence_len = 0

                    while i < n:
                        nxt = lines[i]
                        if not nxt.strip():
                            # Keep blank line if followed by an indented continuation line
                            j = i + 1
                            while j < n and not lines[j].strip():
                                j += 1
                            if j < n and (len(lines[j]) - len(lines[j].lstrip(" "))) >= min(content_indent, base_indent + 2):
                                item_lines.append("")
                                i += 1
                                continue
                            if in_fence:
                                item_lines.append("")
                                i += 1
                                continue
                            break

                        nxt_indent = len(nxt) - len(nxt.lstrip(" "))
                        if in_fence:
                            dedented = nxt[min(nxt_indent, content_indent) :]
                            item_lines.append(dedented)
                            if re.match(rf"^\s{{0,3}}{re.escape(fence_char)}{{{fence_len},}}\s*$", dedented):
                                in_fence = False
                            i += 1
                            continue

                        if nxt_indent >= min(content_indent, base_indent + 2):
                            dedented = nxt[min(nxt_indent, content_indent) :]
                            fm = re.match(r"^\s{0,3}(`{3,}|~{3,})", dedented)
                            if fm:
                                in_fence = True
                                fence_char = fm.group(1)[0]
                                fence_len = len(fm.group(1))
                            item_lines.append(dedented)
                            i += 1
                            continue

                        # Lazy continuation line (non-empty, not a new list item or block boundary)
                        if not self.is_block_boundary(lines, i):
                            item_lines.append(nxt.strip())
                            i += 1
                            continue
                        break

                    # Consume blank lines between list items if next item continues the list
                    while i < n and not lines[i].strip():
                        j = i + 1
                        while j < n and not lines[j].strip():
                            j += 1
                        if j < n:
                            nxt_item = re.match(r"^(\s{0,3})([-*+]|\d+\.)\s+", lines[j])
                            if nxt_item and nxt_item.group(2)[0].isdigit() == ordered and len(nxt_item.group(1)) == base_indent:
                                i = j
                                break
                        break

                    rendered_item = self.parse_blocks(item_lines, top_level=False)
                    # Unwrap single <p>...</p> for clean compact list items
                    single_p = re.fullmatch(r"<p>(.*)</p>", rendered_item, re.S)
                    if single_p:
                        rendered_item = single_p.group(1)
                    items_html.append(f"<li>{rendered_item}</li>")

                blocks.append(f"<{tag}{start_attr}>{''.join(items_html)}</{tag}>")
                continue

            # 7. Raw HTML block (<img ...>, <p align="center">...</p>, etc.)
            html_m = re.match(r"^\s{0,3}<(img|p|div|table|details|summary|figure|figcaption|hr)\b", line, re.I)
            if html_m:
                tag_name = html_m.group(1).lower()
                raw_lines = [line]
                i += 1
                if tag_name not in ("img", "hr") and f"</{tag_name}>" not in line.lower():
                    while i < n:
                        raw_lines.append(lines[i])
                        if f"</{tag_name}>" in lines[i].lower():
                            i += 1
                            break
                        i += 1
                raw_block = self.rewrite_html_attrs("\n".join(raw_lines))
                blocks.append(f'<div class="doc-html-block">{raw_block}</div>')
                continue

            # 8. Paragraph
            para_lines: list[str] = []
            while i < n and lines[i].strip() and not self.is_block_boundary(lines, i):
                para_lines.append(lines[i])
                i += 1
            joined = ""
            for idx_p, pl in enumerate(para_lines):
                if idx_p > 0:
                    joined += "<br>" if para_lines[idx_p - 1].endswith("  ") else " "
                joined += pl.strip()
            blocks.append(f"<p>{self.render_inline(joined)}</p>")

        return "\n".join(blocks)


def compile_markdown_doc(
    repo_root: Path,
    spec: DocSpec,
    doc_routes: dict[str, str],
    asset_routes: dict[str, str],
) -> CompiledPage:
    """Read, parse, and extract metadata/search text for one Markdown document."""
    raw = (repo_root / spec.src_rel).read_text(encoding="utf-8")
    normalized = raw.replace("\r\n", "\n").replace("\r", "\n")
    lines = normalized.split("\n")

    rewriter = LinkRewriter(repo_root, spec.src_rel, spec.out_dir_rel, doc_routes, asset_routes)
    parser = MarkdownParser(rewriter)
    body_html = parser.parse_blocks(lines, top_level=True)

    h1_headings = [h for h in parser.headings if h.level == 1]
    has_h1 = len(h1_headings) > 0
    title = h1_headings[0].text if has_h1 else spec.nav_title
    toc_headings = [h for h in parser.headings if h.level in (2, 3, 4)]

    # Build clean plain text for search index
    text_no_tags = re.sub(r"<[^>]+>", " ", body_html)
    plain_text = re.sub(r"\s+", " ", html.unescape(text_no_tags)).strip()
    excerpt_src = plain_text
    if has_h1 and excerpt_src.startswith(title):
        excerpt_src = excerpt_src[len(title) :].strip()
    excerpt = excerpt_src[:190].rsplit(" ", 1)[0] + ("..." if len(excerpt_src) > 190 else "")

    return CompiledPage(
        spec=spec,
        title=title,
        body_html=body_html,
        headings=toc_headings,
        plain_text=plain_text,
        excerpt=excerpt,
        has_h1=has_h1,
    )


def render_hud_header(root_rel: str, active_nav: str, include_search: bool = True) -> str:
    """Render the shared Obsidian/Blueprint HUD header and mobile drawer."""
    story_curr = ' aria-current="page"' if active_nav == "story" else ""
    docs_curr = ' aria-current="page"' if active_nav == "docs" else ""
    api_curr = ' aria-current="page"' if active_nav == "api" else ""

    search_btn = (
        '<button class="docs-search-trigger" type="button" data-open-search aria-label="Search documentation">'
        '<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">'
        '<circle cx="11" cy="11" r="7"></circle><path d="m20 20-3.5-3.5"></path></svg>'
        '<span>Search</span><kbd class="kbd">/</kbd></button>'
        if include_search
        else ""
    )
    mobile_search = (
        '<button class="pill-btn pill-btn--ghost" type="button" data-open-search>Search Docs (/)</button>'
        if include_search
        else ""
    )

    return f"""<header class="hud-header">
  <div class="container hud-header__inner">
    <a class="hud-brand" href="{root_rel}index.html" aria-label="KokoOS Home">
      <img class="hud-brand__icon" src="{root_rel}assets/icon.svg" alt="" width="28" height="28">
      <img class="hud-brand__wordmark" src="{root_rel}assets/name.svg" alt="KokoOS" height="20">
    </a>
    <nav class="hud-nav" aria-label="Primary">
      <a class="hud-nav__link" href="{root_rel}index.html"{story_curr}>Story</a>
      <a class="hud-nav__link" href="{root_rel}docs/"{docs_curr}>Docs</a>
      <a class="hud-nav__link" href="{root_rel}api/"{api_curr}>API</a>
      <a class="hud-nav__link" href="{REPO_URL}" target="_blank" rel="noopener noreferrer">GitHub</a>
    </nav>
    <div class="hud-actions">
      {search_btn}
      <button class="theme-toggle" type="button" data-theme-toggle aria-pressed="false">
        <span class="theme-toggle__dot" aria-hidden="true"></span>
        <span data-theme-label>Obsidian</span>
      </button>
      <a class="pill-btn pill-btn--sm pill-btn--primary" href="{root_rel}docs/guide/getting-started/">Get KokoOS</a>
      <button class="hud-menu-btn" type="button" data-hud-menu-btn aria-expanded="false" aria-controls="hud-mobile-drawer" aria-label="Toggle navigation menu">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
          <path d="M4 7h16M4 12h16M4 17h16"></path>
        </svg>
      </button>
    </div>
  </div>
</header>
<div class="hud-mobile-drawer" id="hud-mobile-drawer" data-open="false">
  <a class="hud-nav__link" href="{root_rel}index.html"{story_curr}>Story</a>
  <a class="hud-nav__link" href="{root_rel}docs/"{docs_curr}>Docs</a>
  <a class="hud-nav__link" href="{root_rel}api/"{api_curr}>API</a>
  <a class="hud-nav__link" href="{REPO_URL}" target="_blank" rel="noopener noreferrer">GitHub</a>
  {mobile_search}
  <a class="pill-btn pill-btn--primary" href="{root_rel}docs/guide/getting-started/">Get KokoOS</a>
</div>"""


def render_site_footer(root_rel: str) -> str:
    """Render the shared site footer."""
    return f"""<footer class="site-footer">
  <div class="container site-footer__inner">
    <div class="site-footer__meta">
      <div class="site-footer__copy">KokoOS — Minimal, deterministic Unix/Linux-style RTOS</div>
      <div class="site-footer__copy">Static RAM · Linker-Section Packing · Zero-Overhead Compile-Time Config</div>
    </div>
    <div class="site-footer__links">
      <a class="site-footer__link" href="{root_rel}index.html">Story</a>
      <a class="site-footer__link" href="{root_rel}docs/">Docs</a>
      <a class="site-footer__link" href="{root_rel}api/">API</a>
      <a class="site-footer__link" href="{REPO_URL}" target="_blank" rel="noopener noreferrer">GitHub</a>
    </div>
  </div>
</footer>"""


def render_sidebar(specs: list[DocSpec], current: DocSpec, root_rel: str) -> str:
    """Render the book-structured left sidebar navigation."""
    grouped: dict[str, list[DocSpec]] = {}
    for sp in specs:
        grouped.setdefault(sp.section, []).append(sp)

    parts: list[str] = [
        '<div class="docs-sidebar__top">',
        '  <button class="docs-sidebar__search" type="button" data-open-search>',
        '    <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">',
        '      <circle cx="11" cy="11" r="7"></circle><path d="m20 20-3.5-3.5"></path></svg>',
        '    <span>Search docs...</span><kbd class="kbd">Ctrl K</kbd>',
        '  </button>',
        '  <button class="docs-sidebar__close" type="button" data-docs-sidebar-close aria-label="Close sidebar">✕</button>',
        '</div>',
        '<nav class="docs-nav" aria-label="Documentation book">',
    ]

    for section, items in grouped.items():
        parts.append(f'<div class="docs-nav__group"><div class="docs-nav__heading">{html.escape(section)}</div><ul class="docs-nav__list">')
        for item in items:
            href = rel_url(current.out_dir_rel, item.out_dir_rel, is_dir=True)
            is_active = item.src_rel == current.src_rel
            cls = "docs-nav__link is-active" if is_active else "docs-nav__link"
            aria = ' aria-current="page"' if is_active else ""
            parts.append(f'<li><a class="{cls}" href="{href}"{aria}>{html.escape(item.nav_title)}</a></li>')
        parts.append("</ul></div>")

    parts.append(
        '<div class="docs-nav__group">'
        '<div class="docs-nav__heading">External</div>'
        '<ul class="docs-nav__list">'
        f'<li><a class="docs-nav__link" href="{root_rel}api/">Doxygen API Reference</a></li>'
        f'<li><a class="docs-nav__link" href="{REPO_URL}" target="_blank" rel="noopener noreferrer">GitHub Repo ↗</a></li>'
        "</ul></div>"
    )
    parts.append("</nav>")
    return "\n".join(parts)


def render_toc(headings: list[HeadingInfo]) -> str:
    """Render the right-hand On-This-Page table of contents."""
    if not headings:
        return '<div class="docs-toc__inner"><div class="docs-toc__title">On This Page</div><p class="docs-toc__empty">Overview page</p></div>'
    items = []
    for h in headings:
        items.append(
            f'<li class="docs-toc__item docs-toc__item--h{h.level}">'
            f'<a class="docs-toc__link" href="#{html.escape(h.id, quote=True)}">{html.escape(h.text)}</a>'
            f"</li>"
        )
    return (
        '<div class="docs-toc__inner">'
        '<div class="docs-toc__title">On This Page</div>'
        f'<ul class="docs-toc__list">{"".join(items)}</ul>'
        "</div>"
    )


def render_pager(pages: list[CompiledPage], idx: int, current_out_dir: str) -> str:
    """Render Prev / Next book navigation cards."""
    prev_page = pages[idx - 1] if idx > 0 else None
    next_page = pages[idx + 1] if idx + 1 < len(pages) else None

    if prev_page:
        prev_href = rel_url(current_out_dir, prev_page.spec.out_dir_rel, is_dir=True)
        prev_html = (
            f'<a class="doc-pager__card doc-pager__card--prev" href="{prev_href}">'
            f'<span class="doc-pager__dir">← Previous</span>'
            f'<span class="doc-pager__title">{html.escape(prev_page.spec.nav_title)}</span>'
            f'<span class="doc-pager__section">{html.escape(prev_page.spec.section)}</span>'
            f"</a>"
        )
    else:
        prev_html = '<div class="doc-pager__spacer"></div>'

    if next_page:
        next_href = rel_url(current_out_dir, next_page.spec.out_dir_rel, is_dir=True)
        next_html = (
            f'<a class="doc-pager__card doc-pager__card--next" href="{next_href}">'
            f'<span class="doc-pager__dir">Next →</span>'
            f'<span class="doc-pager__title">{html.escape(next_page.spec.nav_title)}</span>'
            f'<span class="doc-pager__section">{html.escape(next_page.spec.section)}</span>'
            f"</a>"
        )
    else:
        next_html = '<div class="doc-pager__spacer"></div>'

    return f'<nav class="doc-pager" aria-label="Book chapter navigation">{prev_html}{next_html}</nav>'


def render_search_modal() -> str:
    """Render the client-side search command palette modal."""
    return """<div class="search-modal" id="docs-search-modal" role="dialog" aria-modal="true" aria-labelledby="docs-search-label" hidden>
  <div class="search-modal__backdrop" data-close-search></div>
  <div class="search-modal__panel">
    <div class="search-modal__bar">
      <label id="docs-search-label" class="sr-only" for="docs-search-input">Search KokoOS documentation</label>
      <svg class="search-modal__icon" width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
        <circle cx="11" cy="11" r="7"></circle><path d="m20 20-3.5-3.5"></path>
      </svg>
      <input id="docs-search-input" class="search-modal__input" type="search" placeholder="Search guides, config keys, kernel APIs..." autocomplete="off" spellcheck="false">
      <button class="search-modal__esc" type="button" data-close-search><kbd class="kbd">Esc</kbd></button>
    </div>
    <div class="search-modal__results" id="docs-search-results" role="listbox" aria-label="Search results"></div>
    <div class="search-modal__footer">
      <span><kbd class="kbd">↑</kbd> <kbd class="kbd">↓</kbd> Navigate</span>
      <span><kbd class="kbd">Enter</kbd> Open</span>
      <span><kbd class="kbd">Esc</kbd> Close</span>
    </div>
  </div>
</div>"""


def render_doc_html(
    page: CompiledPage,
    all_pages: list[CompiledPage],
    idx: int,
    base_url: str,
) -> str:
    """Assemble the complete themed HTML document for a compiled Markdown page."""
    out_dir = page.spec.out_dir_rel
    root_rel = rel_url(out_dir, ".", is_dir=True)
    if root_rel == "./":
        root_rel = ""
    docs_root_rel = rel_url(out_dir, "docs", is_dir=True)

    specs = [p.spec for p in all_pages]
    sidebar_html = render_sidebar(specs, page.spec, root_rel)
    toc_html = render_toc(page.headings)
    pager_html = render_pager(all_pages, idx, out_dir)
    header_html = render_hud_header(root_rel, active_nav="docs", include_search=True)
    footer_html = render_site_footer(root_rel)
    modal_html = render_search_modal()

    canonical_tag = ""
    if base_url:
        route = out_dir.strip("/")
        canonical_tag = f'\n<link rel="canonical" href="{html.escape(base_url.rstrip("/") + "/" + route + "/", quote=True)}">'

    fallback_h1 = ""
    if not page.has_h1:
        fallback_h1 = f'<h1 class="doc-title">{html.escape(page.title)}</h1>'

    source_github_url = f"{REPO_BLOB_BASE}{page.spec.src_rel}"
    page_title = f"{page.title} — KokoOS Docs" if page.spec.src_rel != "docs/README.md" else "KokoOS Documentation"

    return f"""<!DOCTYPE html>
<html lang="en" data-theme="obsidian" data-docs-root="{html.escape(docs_root_rel, quote=True)}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>{html.escape(page_title)}</title>
<meta name="description" content="{html.escape(page.excerpt or 'KokoOS RTOS technical documentation', quote=True)}">{canonical_tag}
<link rel="icon" type="image/svg+xml" href="{root_rel}assets/icon.svg">
{THEME_INIT_SCRIPT}
{GOOGLE_FONTS_HTML}
<link rel="stylesheet" href="{root_rel}css/tokens.css">
<link rel="stylesheet" href="{root_rel}css/base.css">
<link rel="stylesheet" href="{root_rel}css/docs.css">
</head>
<body class="docs-body">
{header_html}

<div class="docs-mobile-bar">
  <div class="container docs-mobile-bar__inner">
    <button class="pill-btn pill-btn--sm pill-btn--ghost" type="button" data-docs-sidebar-toggle aria-controls="docs-sidebar" aria-expanded="false">
      <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
        <path d="M4 6h16M4 12h10M4 18h16"></path>
      </svg>
      Chapters
    </button>
    <span class="docs-mobile-bar__crumb">{html.escape(page.spec.section)}</span>
    <button class="pill-btn pill-btn--sm pill-btn--ghost" type="button" data-open-search>Search</button>
  </div>
</div>

<div class="docs-backdrop" data-docs-sidebar-close hidden></div>

<div class="container docs-shell">
  <aside class="docs-sidebar" id="docs-sidebar" aria-label="Documentation navigation">
    {sidebar_html}
  </aside>

  <main class="docs-main">
    <div class="doc-meta-bar">
      <div class="doc-breadcrumb">
        <a href="{docs_root_rel}">Docs</a>
        <span aria-hidden="true">/</span>
        <span>{html.escape(page.spec.section)}</span>
        <span aria-hidden="true">/</span>
        <span class="doc-breadcrumb__current">{html.escape(page.spec.nav_title)}</span>
      </div>
      <a class="doc-source-link" href="{html.escape(source_github_url, quote=True)}" target="_blank" rel="noopener noreferrer">View source ↗</a>
    </div>

    <article class="doc-prose">
      {fallback_h1}
      {page.body_html}
    </article>

    {pager_html}
  </main>

  <aside class="docs-toc" aria-label="Table of contents">
    {toc_html}
  </aside>
</div>

{footer_html}
{modal_html}
<script type="module" src="{root_rel}js/docs-app.js"></script>
</body>
</html>
"""


def render_api_fallback_html(base_url: str) -> str:
    """Generate a themed fallback page when Doxygen HTML has not been built."""
    root_rel = "../"
    canonical_tag = (
        f'\n<link rel="canonical" href="{html.escape(base_url.rstrip("/") + "/api/", quote=True)}">'
        if base_url
        else ""
    )
    header_html = render_hud_header(root_rel, active_nav="api", include_search=True)
    footer_html = render_site_footer(root_rel)
    modal_html = render_search_modal()

    return f"""<!DOCTYPE html>
<html lang="en" data-theme="obsidian" data-docs-root="../docs/">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>API Reference — KokoOS</title>
<meta name="description" content="Instructions for generating the KokoOS Doxygen API reference locally.">{canonical_tag}
<link rel="icon" type="image/svg+xml" href="../assets/icon.svg">
{THEME_INIT_SCRIPT}
{GOOGLE_FONTS_HTML}
<link rel="stylesheet" href="../css/tokens.css">
<link rel="stylesheet" href="../css/base.css">
<link rel="stylesheet" href="../css/docs.css">
</head>
<body class="docs-body">
{header_html}

<main class="container api-fallback">
  <div class="api-fallback__card">
    <div class="hud-badge"><span class="hud-badge__dot" aria-hidden="true"></span>Doxygen API Reference</div>
    <h1 class="doc-title">Doxygen HTML Not Yet Generated</h1>
    <p class="api-fallback__lead">
      The generated C/C++23 API reference from <code class="code-inline">Doxyfile</code> is not present in
      <code class="code-inline">build/docs/html/</code> for this local build.
    </p>
    <div class="code-block" data-lang="sh">
      <div class="code-block__header">
        <span class="code-block__lang">SH</span>
        <button class="code-block__copy" type="button" data-copy-code aria-label="Copy shell commands">Copy</button>
      </div>
      <pre class="code-block__pre"><code class="language-sh">sudo apt-get install -y doxygen   # or brew install doxygen
make docs
python3 web/build.py</code></pre>
    </div>
    <p class="api-fallback__note">
      Once <code class="code-inline">build/docs/html/index.html</code> exists, <code class="code-inline">web/build.py</code>
      automatically bundles it into <code class="code-inline">web/dist/api/</code>. In CI, GitHub Pages builds Doxygen automatically.
    </p>
    <div class="api-fallback__actions">
      <a class="pill-btn pill-btn--primary" href="../docs/">Browse Handbook Docs</a>
      <a class="pill-btn pill-btn--ghost" href="../docs/reference/os-api-reference/">OS API &amp; Driver Reference</a>
    </div>
  </div>
</main>

{footer_html}
{modal_html}
<script type="module" src="../js/docs-app.js"></script>
</body>
</html>
"""


def copy_static_web_assets(web_dir: Path, out_dir: Path) -> None:
    """Copy static site HTML, CSS, JS, and SVG assets from ``web/`` to ``out_dir``."""
    for folder in ("css", "js", "assets"):
        src_folder = web_dir / folder
        if src_folder.is_dir():
            shutil.copytree(src_folder, out_dir / folder, dirs_exist_ok=True)

    for item in web_dir.iterdir():
        if not item.is_file():
            continue
        if item.name in ("build.py",) or item.suffix == ".pyc":
            continue
        shutil.copy2(item, out_dir / item.name)


def build_site(repo_root: Path, out_dir: Path, base_url: str) -> None:
    """Compile the full KokoOS static site, docs, search index, and API bundle."""
    web_dir = repo_root / "web"
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    copy_static_web_assets(web_dir, out_dir)

    specs, asset_routes = build_doc_manifest(repo_root)
    doc_routes = {sp.src_rel: sp.out_dir_rel for sp in specs}

    # Copy non-Markdown documentation assets (e.g. kernel/docs/name.svg)
    for src_rel, out_rel in asset_routes.items():
        dst = out_dir / out_rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(repo_root / src_rel, dst)

    compiled_pages = [compile_markdown_doc(repo_root, sp, doc_routes, asset_routes) for sp in specs]

    search_entries = []
    for idx, page in enumerate(compiled_pages):
        html_out = render_doc_html(page, compiled_pages, idx, base_url)
        target_html = out_dir / page.spec.out_dir_rel / "index.html"
        target_html.parent.mkdir(parents=True, exist_ok=True)
        target_html.write_text(html_out, encoding="utf-8")

        url_rel = rel_url("docs", page.spec.out_dir_rel, is_dir=True)
        search_entries.append(
            {
                "title": page.title,
                "navTitle": page.spec.nav_title,
                "section": page.spec.section,
                "url": url_rel,
                "headings": [{"id": h.id, "text": h.text, "level": h.level} for h in page.headings],
                "excerpt": page.excerpt,
                "text": page.plain_text,
            }
        )

    search_path = out_dir / "docs" / "search-index.json"
    search_path.parent.mkdir(parents=True, exist_ok=True)
    search_path.write_text(json.dumps(search_entries, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")

    # Doxygen API bundle or themed fallback
    doxygen_dir = repo_root / "build" / "docs" / "html"
    api_out = out_dir / "api"
    if doxygen_dir.is_dir() and (doxygen_dir / "index.html").is_file():
        shutil.copytree(doxygen_dir, api_out, dirs_exist_ok=True)
    else:
        api_out.mkdir(parents=True, exist_ok=True)
        (api_out / "index.html").write_text(render_api_fallback_html(base_url), encoding="utf-8")

    print(f"Built {len(compiled_pages)} docs pages + search index -> {out_dir}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Compile KokoOS static website and Markdown documentation.")
    parser.add_argument("--out", default="web/dist", help="Output directory (default: web/dist)")
    parser.add_argument("--base-url", default="", help="Optional site base URL prefix for canonical metadata (e.g. /KokoOS)")
    args = parser.parse_args(argv)

    repo_root = Path(__file__).resolve().parent.parent
    out_dir = Path(args.out)
    if not out_dir.is_absolute():
        out_dir = (repo_root / out_dir).resolve()

    build_site(repo_root, out_dir, args.base_url)
    return 0


if __name__ == "__main__":
    sys.exit(main())
