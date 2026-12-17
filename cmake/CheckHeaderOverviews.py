"""Check the opening documentation block of each first-party C++ header and module interface (.cppm)."""
import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
TOKEN = re.compile(
    r'R"(?P<tag>[^\s()\\]{0,16})\(.*?\)(?P=tag)"|'
    r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|'
    r'(?P<comment>//[^\n]*|/\*.*?(?:\*/|\Z))', re.S
)
INCLUDE = re.compile(r'^\s*#\s*include\b')
PREAMBLE = re.compile(r'^\s*(?:#|module\s*;|(?:export\s+)?module\s+[\w.:\s]+;|(?:export\s+)?import\s+[\w.:<>/"\s]+;)')
IMPORT = re.compile(r'^\s*import\b')


def overview(source):
    comments = [match for match in TOKEN.finditer(source) if match.group("comment")]
    if len(comments) != 1:
        raise ValueError(f"expected one overview, found {len(comments)} comments")

    block = comments[0]
    before = source[:block.start()]
    after = source[block.end():]
    if (before and not before.endswith("\n")) or (after and not after.startswith("\n")):
        raise ValueError("place both delimiters on lines of their own at the left margin")
    lines = block.group().splitlines()
    if lines[0] != "/*" or lines[-1] != "*/":
        raise ValueError("use a complete /* ... */ block with separate delimiter lines")
    body = "\n".join(lines[1:-1])
    if not body.strip():
        raise ValueError("the overview is empty")
    if any(line.strip() and not line.startswith("    ") for line in lines[1:-1]):
        raise ValueError("indent the overview text four spaces")

    for line in before.splitlines():
        if line.strip() and not PREAMBLE.match(line):
            raise ValueError("move the overview before the first declaration")
    for line in after.splitlines():
        if INCLUDE.match(line) or IMPORT.match(line):
            raise ValueError("move the overview after the leading includes and imports")
        if line.strip() and not line.lstrip().startswith("#"):
            break
    return body


def headers(paths):
    selected = set()
    for path in paths:
        if path.is_dir():
            selected.update(path.rglob("*.h"))
            selected.update(path.rglob("*.cppm"))
        elif path.suffix in (".h", ".cppm"):
            selected.add(path)
        elif path.suffix == ".cpp":
            selected.update(beside for beside in (path.with_suffix(".cppm"), path.with_suffix(".h")) if beside.is_file())
    return sorted(selected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stdin", action="store_true")
    parser.add_argument("paths", type=Path, nargs="*")
    args = parser.parse_args()
    paths = args.paths or [ROOT / "Modules", ROOT / "Tests"]
    if args.stdin:
        paths = [Path(line.strip()) for line in sys.stdin if line.strip()]
    failures = []
    selected = headers(paths)
    for path in selected:
        try:
            overview(path.read_text(encoding="utf-8-sig"))
        except (OSError, ValueError) as error:
            failures.append(f"{path}: {error}")
    if failures:
        print("\n".join(failures), file=sys.stderr)
        return 1
    if not args.stdin:
        print(f"Checked {len(selected)} header overviews")
    return 0


if __name__ == "__main__":
    sys.exit(main())
