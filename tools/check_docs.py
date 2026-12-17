#!/usr/bin/env python3
"""Check source documentation coverage and Markdown links."""

import argparse
import re
import subprocess
import sys
import unicodedata
from pathlib import Path
from urllib.parse import unquote, urlsplit


SOURCE_ROOTS = (
    "kernel/src",
    "kernel/include",
    "kernel/arch",
    "os",
    "fs",
    "drivers",
    "lib",
    "boards",
    "mk",
)
SOURCE_SUFFIXES = {
    ".c",
    ".cc",
    ".cpp",
    ".cxx",
    ".h",
    ".hh",
    ".hpp",
    ".hxx",
    ".inc",
    ".ld",
    ".lds",
    ".mk",
    ".s",
    ".S",
    ".asm",
}
HEADING_RE = re.compile(r"^ {0,3}(#{1,6})\s+(.+?)\s*#*\s*$", re.MULTILINE)
INLINE_LINK_RE = re.compile(
    r"!?\[[^\]]*\]\(\s*(<[^>]+>|(?:\\.|[^\s()]|\([^)]*\))+)"
)
REFERENCE_RE = re.compile(
    r"^ {0,3}\[[^\]]+\]:\s*(<[^>]+>|(?:\\.|[^\s()]|\([^)]*\))+)",
    re.MULTILINE,
)
FENCE_RE = re.compile(r"^ {0,3}(`{3,}|~{3,})")
INLINE_CODE_RE = re.compile(r"(`+).*?\1", re.DOTALL)
MARKDOWN_ESCAPE_RE = re.compile(r"\\([!#$%&'()*+,\-./:;<=>?@\[\\\]^_`{|}~])")


def repository_root() -> Path:
    """Return the root directory containing this script."""
    return Path(__file__).resolve().parents[1]


def tracked_sources(root: Path) -> list[str]:
    """Return tracked code and build-source paths in the requested roots."""
    result = subprocess.run(
        ["git", "ls-files", "--recurse-submodules", "-z"],
        cwd=root,
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    tracked = result.stdout.decode("utf-8", errors="replace").split("\0")
    return sorted(
        path
        for path in tracked
        if path
        and Path(path).suffix in SOURCE_SUFFIXES
        and any(path.startswith(f"{source_root}/") for source_root in SOURCE_ROOTS)
    )


def markdown_files(root: Path) -> list[Path]:
    """Return Markdown files in docs/ and component READMEs."""
    files = [
        path
        for directory in (root / "docs",)
        if directory.is_dir()
        for path in directory.rglob("*.md")
        if path.is_file()
    ]
    for pattern in (
        "README.md",
        "kernel/readme.md",
        "kernel/README.md",
        "os/README.md",
        "drivers/*/README.md",
        "fs/*/README.md",
        "lib/*/README.md",
        "boards/README.md",
        "boards/*/README.md",
    ):
        for path in root.glob(pattern):
            if path.is_file() and path not in files:
                files.append(path)
    return sorted(files)


def strip_code_blocks(text: str) -> str:
    """Remove fenced and inline code before scanning Markdown links."""
    lines = []
    fence_char = None
    fence_size = 0
    for line in text.splitlines():
        match = FENCE_RE.match(line)
        if fence_char is None and match:
            fence_char = match.group(1)[0]
            fence_size = len(match.group(1))
            lines.append("")
            continue
        if fence_char is not None:
            if (
                match
                and match.group(1)[0] == fence_char
                and len(match.group(1)) >= fence_size
            ):
                fence_char = None
            lines.append("")
            continue
        lines.append(line)
    return INLINE_CODE_RE.sub("", "\n".join(lines))


def markdown_destinations(text: str) -> list[tuple[str, int]]:
    """Find inline, image, and reference-definition Markdown destinations."""
    clean_text = strip_code_blocks(text)
    destinations = [
        (match.group(1), clean_text.count("\n", 0, match.start()) + 1)
        for pattern in (INLINE_LINK_RE, REFERENCE_RE)
        for match in pattern.finditer(clean_text)
    ]
    return destinations


def heading_slug(heading: str) -> str:
    """Build the anchor used for a Markdown heading."""
    heading = re.sub(r"<[^>]*>", "", heading)
    heading = re.sub(r"`([^`]*)`", r"\1", heading)
    heading = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", heading)
    normalized = unicodedata.normalize("NFKC", heading).lower()
    slug = "".join(char for char in normalized if char.isalnum() or char in " _-")
    return re.sub(r"\s+", "-", slug).strip("-")


def glossary_headings(path: Path) -> set[str]:
    """Return GitHub-style heading anchors for the glossary."""
    headings = set()
    counts: dict[str, int] = {}
    text = path.read_text(encoding="utf-8", errors="replace")
    for match in HEADING_RE.finditer(text):
        slug = heading_slug(match.group(2))
        count = counts.get(slug, 0)
        counts[slug] = count + 1
        headings.add(slug if count == 0 else f"{slug}-{count}")
    return headings


def resolve_destination(
    destination: str, markdown_path: Path, root: Path
) -> tuple[Path, str, str] | None:
    """Resolve a local Markdown destination to a path and fragment."""
    destination = destination.strip()
    if destination.startswith("<") and destination.endswith(">"):
        destination = destination[1:-1]
    destination = MARKDOWN_ESCAPE_RE.sub(r"\1", destination)
    parsed = urlsplit(destination)
    if parsed.scheme or parsed.netloc:
        return None

    relative_path = unquote(parsed.path)
    if not relative_path:
        target = markdown_path
    elif relative_path.startswith("/"):
        target = root / relative_path.lstrip("/")
    else:
        target = markdown_path.parent / relative_path
    return target.resolve(), unquote(parsed.fragment), parsed.path


def source_documentation_errors(root: Path, files: list[Path]) -> list[str]:
    """Report source files whose exact paths are absent from documentation."""
    documentation = "\n".join(
        path.read_text(encoding="utf-8", errors="replace") for path in files
    )
    return [
        f"source file is not named in docs/: {source}"
        for source in tracked_sources(root)
        if source not in documentation
    ]


def link_errors(root: Path, files: list[Path]) -> list[str]:
    """Report broken relative links and glossary anchors."""
    errors = []
    heading_cache: dict[Path, set[str]] = {}
    for markdown_path in files:
        text = markdown_path.read_text(encoding="utf-8", errors="replace")
        for destination, line in markdown_destinations(text):
            resolved = resolve_destination(destination, markdown_path, root)
            if resolved is None:
                continue
            target, fragment, raw_path = resolved
            location = f"{markdown_path.relative_to(root)}:{line}"
            if not target.exists():
                errors.append(
                    f"{location}: relative link target does not exist: {destination}"
                )
                continue
            if Path(unquote(urlsplit(destination).path)).name.lower() != "glossary.md":
                continue
            if not fragment:
                errors.append(
                    f"{location}: glossary link has no heading anchor: {destination}"
                )
                continue
            if target not in heading_cache:
                heading_cache[target] = glossary_headings(target)
            if fragment not in heading_cache[target]:
                errors.append(
                    f"{location}: glossary heading does not exist: #{fragment} ({raw_path})"
                )
    return errors


def changed_files(root: Path, base: str) -> list[str]:
    """Return paths changed from the pull request base."""
    result = subprocess.run(
        ["git", "diff", "--name-only", f"{base}...HEAD"],
        cwd=root,
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    paths = result.stdout.splitlines()
    if "kernel" not in paths:
        return paths

    revisions = []
    for revision in (base, "HEAD"):
        tree = subprocess.run(
            ["git", "ls-tree", revision, "--", "kernel"],
            cwd=root,
            check=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        entries = tree.stdout.split()
        revisions.append(entries[2] if len(entries) >= 3 else "")
    if not all(revisions) or revisions[0] == revisions[1]:
        return paths

    try:
        submodule_diff = subprocess.run(
            ["git", "diff", "--name-only", revisions[0], revisions[1]],
            cwd=root / "kernel",
            check=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
    except subprocess.CalledProcessError:
        return paths
    return [path for path in paths if path != "kernel"] + [
        f"kernel/{path}" for path in submodule_diff.stdout.splitlines()
    ]


def is_source_path(path: str) -> bool:
    """Check whether a changed path is one of the source files monitored here."""
    return (
        path == "kernel"
        or (
            Path(path).suffix in SOURCE_SUFFIXES
            and any(path.startswith(f"{source_root}/") for source_root in SOURCE_ROOTS)
        )
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--base",
        help="Git base ref; warn if source files changed without documentation changes",
    )
    args = parser.parse_args()
    root = repository_root()
    files = markdown_files(root)

    try:
        errors = source_documentation_errors(root, files) + link_errors(root, files)
    except (OSError, subprocess.CalledProcessError) as error:
        print(f"ERROR: documentation checks could not complete: {error}", file=sys.stderr)
        return 1

    for error in errors:
        print(f"ERROR: {error}")

    if args.base:
        try:
            changed = changed_files(root, args.base)
        except subprocess.CalledProcessError as error:
            print(
                f"ERROR: could not compare changes with base {args.base}: {error}",
                file=sys.stderr,
            )
            return 1
        changed_source = any(is_source_path(path) for path in changed)
        changed_docs = any(
            path == "README.md"
            or path == "kernel/readme.md"
            or (
                (path.startswith("docs/") or path.startswith("kernel/docs/"))
                and Path(path).suffix.lower() == ".md"
            )
            for path in changed
        )
        if changed_source and not changed_docs:
            print("WARNING: source changes detected without documentation changes.")

    if errors:
        return 1
    print(f"Documentation checks passed for {len(files)} Markdown files.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
