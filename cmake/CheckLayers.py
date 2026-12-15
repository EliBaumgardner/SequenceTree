"""Report direct include dependencies between SequenceTree source directories."""

import argparse
from collections import defaultdict
import json
import os
from pathlib import Path, PurePosixPath
import posixpath
import re
import sys


SOURCE_SUFFIXES = {".h", ".cpp", ".mm"}
TOKENS = re.compile(
    r'(?P<comment>//[^\n]*|/\*[\s\S]*?(?:\*/|\Z))'
    r'|(?P<raw>R"(?P<delimiter>[^()\\\s]{0,16})\([\s\S]*?\)(?P=delimiter)")'
    r'|(?P<angle_prefix>\binclude(?:[^\S\n]|/\*[^\n]*?\*/)*)<[^>\n]+>'
    r'|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\''
)
INCLUDE = re.compile(r'^[^\S\n]*#[^\S\n]*include[^\S\n]*(?:"([^"\n]+)"|<([^>\n]+)>)')


def load_ranks(path):
    try:
        rows = json.loads(path.read_text(encoding="utf-8"))
    except (ValueError, RecursionError) as error:
        raise ValueError(f"{path}: {error}") from error

    if not isinstance(rows, list) or not rows:
        raise ValueError(f"{path}: expected a non-empty array of ranks")
    ranks = {}
    for rank, row in enumerate(rows):
        if not isinstance(row, list) or not row:
            raise ValueError(f"{path}: rank {rank + 1} must be a non-empty array")
        for name in row:
            if not isinstance(name, str) or not name or not name.isprintable():
                raise ValueError(f"{path}: invalid directory at rank {rank + 1}: {name!r}")
            parts = name.split("/")
            if name != "." and (any(part in {"", ".", ".."} for part in parts) or "\\" in name or ":" in name):
                raise ValueError(f"{path}: directory must use exact source-relative spelling: {name!r}")
            if name in ranks:
                raise ValueError(f"{path}: duplicate directory: {name}")
            ranks[name] = rank
    return ranks


def discover_files(root):
    if not root.is_dir():
        raise ValueError(f"{root}: source directory does not exist or is not a directory")

    def raise_walk_error(error):
        raise error

    files = set()
    for directory, _, names in os.walk(root, onerror=raise_walk_error):
        for name in names:
            path = Path(directory) / name
            if path.is_file():
                files.add(path.relative_to(root).as_posix())
            elif path.suffix in SOURCE_SUFFIXES:
                raise ValueError(f"{path}: source file is unavailable or is not a regular file")
    return files


def logical_lines(source):
    lines = []
    line_numbers = []
    parts = []
    physical_lines = source.split("\n")
    for line_number, line in enumerate(physical_lines, 1):
        if not parts:
            line_numbers.append(line_number)
        if line.endswith("\\") and line_number < len(physical_lines):
            parts.append(line[:-1])
            continue
        parts.append(line)
        lines.append("".join(parts))
        parts.clear()
    return "\n".join(lines), line_numbers


def mask_token(match):
    token = match.group()
    if match.group("comment") is not None:
        return re.sub(r"[^\n]", " ", token)
    if match.group("raw") is not None:
        return re.sub(r"[^\n]", "x", token)
    prefix = match.group("angle_prefix")
    if prefix is not None:
        masked = re.sub(r"/\*.*?\*/", " ", prefix)
        return masked + token[len(prefix):]
    return token


def include_directives(source):
    logical_source, line_numbers = logical_lines(source)
    clean_source = TOKENS.sub(mask_token, logical_source)
    for line, line_number in zip(clean_source.split("\n"), line_numbers):
        match = INCLUDE.match(line)
        if match:
            quoted, angled = match.groups()
            yield line_number, quoted or angled, quoted is not None


def resolve_include(name, quoted, directory, files):
    candidates = [posixpath.normpath(name)]
    if quoted:
        candidates.insert(0, posixpath.normpath(posixpath.join(directory, name)))
    for candidate in candidates:
        if candidate in files:
            return candidate
    return None


def project_include_names(files, directories):
    prefixes = set()
    basenames = set()
    for directory in directories:
        prefixes.update(parent.as_posix() for parent in PurePosixPath(directory).parents)
        prefixes.add(directory)
    for path in files:
        basenames.add(posixpath.basename(path))
    prefixes.discard(".")
    return prefixes, basenames


def scan_includes(root, files, ranks):
    sources = sorted(path for path in files if PurePosixPath(path).suffix in SOURCE_SUFFIXES)
    directories = {posixpath.dirname(path) or "." for path in sources}
    prefixes, basenames = project_include_names(files, directories | ranks.keys())
    internal = []
    unresolved = []
    for source in sources:
        path = root / source
        try:
            contents = path.read_text(encoding="utf-8-sig")
        except UnicodeError as error:
            raise ValueError(f"{path}: {error}") from error
        directory = posixpath.dirname(source) or "."
        for line, name, quoted in include_directives(contents):
            target = resolve_include(name, quoted, directory, files)
            if target is not None:
                internal.append({"source": source, "line": line, "target": target})
                directories.add(posixpath.dirname(target) or ".")
                continue

            normalized = posixpath.normpath(name)
            top_level = normalized.split("/", 1)[0]
            local_prefix = posixpath.normpath(posixpath.join(directory, top_level))
            if (name.startswith(("./", "../"))
                    or top_level in prefixes
                    or ("/" not in name and name in basenames)
                    or (quoted and "/" in name and local_prefix in prefixes)):
                unresolved.append({"source": source, "line": line, "target": name})
    return len(sources), directories, internal, unresolved


def directory_edges(includes):
    edges = defaultdict(list)
    for site in includes:
        source = posixpath.dirname(site["source"]) or "."
        target = posixpath.dirname(site["target"]) or "."
        if source != target:
            edges[source, target].append(site)
    return edges


def finish_order(graph):
    order = []
    visited = set()
    for start in sorted(graph):
        if start in visited:
            continue
        visiting = [(start, iter(graph[start]))]
        visited.add(start)
        while visiting:
            node, neighbours = visiting[-1]
            neighbour = next(neighbours, None)
            if neighbour is None:
                order.append(node)
                visiting.pop()
            elif neighbour not in visited:
                visited.add(neighbour)
                visiting.append((neighbour, iter(graph[neighbour])))
    return order


def cyclic_groups(directories, edges):
    graph = {directory: [] for directory in directories}
    reverse = {directory: [] for directory in directories}
    for source, target in sorted(edges):
        graph[source].append(target)
        reverse[target].append(source)

    groups = []
    remaining = set(directories)
    for start in reversed(finish_order(graph)):
        if start not in remaining:
            continue
        component = []
        pending = [start]
        remaining.remove(start)
        while pending:
            node = pending.pop()
            component.append(node)
            for neighbour in reverse[node]:
                if neighbour in remaining:
                    remaining.remove(neighbour)
                    pending.append(neighbour)
        if len(component) > 1:
            groups.append(sorted(component))
    reports = []
    for group in sorted(groups):
        members = set(group)
        reports.append({
            "directories": group,
            "edges": [
                {"source": source, "target": target, "sites": edges[source, target]}
                for source in group
                for target in graph[source]
                if target in members
            ],
        })
    return reports


def rank_violations(ranks, edges):
    violations = []
    for (source, target), sites in edges.items():
        if source not in ranks or target not in ranks or ranks[source] < ranks[target]:
            continue
        kind = "upward"
        if ranks[source] == ranks[target]:
            kind = "peer"
        violations.extend({**site, "kind": kind} for site in sites)
    return sorted(violations, key=lambda site: (site["source"], site["line"], site["target"]))


def scan(root, ranks):
    files = discover_files(root)
    file_count, directories, includes, unresolved = scan_includes(root, files, ranks)
    edges = directory_edges(includes)
    return {
        "counts": {
            "files": file_count,
            "directories": len(directories),
            "internal_includes": len(includes),
            "cross_directory_edges": len(edges),
        },
        "cyclic_groups": cyclic_groups(directories, edges),
        "rank_violations": rank_violations(ranks, edges),
        "undeclared_directories": sorted(directories - ranks.keys()),
        "unresolved_includes": unresolved,
    }


def print_report(report):
    for label, value in report["counts"].items():
        print(f"{label.replace('_', ' ').capitalize()}: {value}")

    groups = report["cyclic_groups"]
    print(f"Cyclic groups: {len(groups)}")
    for group in groups:
        print("  " + ", ".join(group["directories"]))
        for edge in group["edges"]:
            print(f"    {edge['source']} -> {edge['target']}")
            for site in edge["sites"]:
                print(f"      {site['source']}:{site['line']} -> {site['target']}")

    violations = report["rank_violations"]
    print(f"Rank violations: {len(violations)}")
    for site in violations:
        print(f"  {site['source']}:{site['line']} -> {site['target']} ({site['kind']})")

    undeclared = report["undeclared_directories"]
    print(f"Undeclared directories: {len(undeclared)}")
    for directory in undeclared:
        print(f"  {directory}")

    unresolved = report["unresolved_includes"]
    print(f"Unresolved project includes: {len(unresolved)}")
    for site in unresolved:
        print(f"  {site['source']}:{site['line']} -> {site['target']}")


def main():
    location = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=location.parent / "Source")
    parser.add_argument("--layers", type=Path, default=location / "layers.json")
    parser.add_argument("--json", action="store_true", help="write a machine-readable report")
    parser.add_argument("--check", action="store_true", help="exit 1 if the scan finds violations")
    options = parser.parse_args()
    try:
        ranks = load_ranks(options.layers)
        report = scan(options.source, ranks)
    except (OSError, ValueError) as error:
        print(f"CheckLayers: {error}", file=sys.stderr)
        return 2

    if options.json:
        print(json.dumps(report, indent=2))
    else:
        print_report(report)

    if options.check and any(report[key] for key in (
        "cyclic_groups", "rank_violations", "undeclared_directories", "unresolved_includes",
    )):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
