"""Report direct dependencies between SequenceTree source directories.

A dependency is an include of a project header, an import of a partition of the same module
(import :GraphState;) or an import of another module (import SequenceTree.Core;), which points at
that module's primary interface. The roots in the layer file are scanned as one tree, so a
directory is named by its path under a root (Processor/Playback). A primary interface's own
re-exports (export import :Partition;) are the module's definition, not dependencies.
"""

import argparse
from collections import defaultdict
import json
import os
from pathlib import Path, PurePosixPath
import posixpath
import re
import sys


SOURCE_SUFFIXES = {".h", ".cpp", ".cppm", ".mm"}
TOKENS = re.compile(
    r'(?P<comment>//[^\n]*|/\*[\s\S]*?(?:\*/|\Z))'
    r'|(?P<raw>R"(?P<delimiter>[^()\\\s]{0,16})\([\s\S]*?\)(?P=delimiter)")'
    r'|(?P<angle_prefix>\binclude(?:[^\S\n]|/\*[^\n]*?\*/)*)<[^>\n]+>'
    r'|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\''
)
INCLUDE = re.compile(r'^[^\S\n]*#[^\S\n]*include[^\S\n]*(?:"([^"\n]+)"|<([^>\n]+)>)')
MODULE = re.compile(r'^[^\S\n]*(export[^\S\n]+)?module[^\S\n]+([\w.]+)(?:[^\S\n]*:[^\S\n]*(\w+))?[^\S\n]*;')
IMPORT = re.compile(r'^[^\S\n]*(export[^\S\n]+)?import[^\S\n]+(?:([\w.]+)|:[^\S\n]*(\w+))[^\S\n]*;')
EXPORTED_NAME = re.compile(r'\bexport[^\S\n]+(?:class|struct|union|enum(?:[^\S\n]+class)?|using|namespace)[^\S\n]+(\w+)\b(?![^\S\n]*;)')


def string_list(path, value, label):
    if not isinstance(value, list) or not all(isinstance(item, str) and item for item in value):
        raise ValueError(f"{path}: {label} must be an array of non-empty strings")
    return value


def load_layers(path):
    try:
        layers = json.loads(path.read_text(encoding="utf-8"))
    except (ValueError, RecursionError) as error:
        raise ValueError(f"{path}: {error}") from error

    if not isinstance(layers, dict):
        return load_ranks(path, layers), {}, {}, []
    if set(layers) - {"roots", "ranks", "external", "testOnly"}:
        raise ValueError(f"{path}: unknown keys {sorted(set(layers) - {'roots', 'ranks', 'external', 'testOnly'})}")
    roots = string_list(path, layers.get("roots", []), "roots") if "roots" in layers else []
    external = layers.get("external", {})
    testOnly = layers.get("testOnly", {})
    if not isinstance(external, dict) or not isinstance(testOnly, dict):
        raise ValueError(f"{path}: external and testOnly must be objects keyed by top-level directory")
    rules = {}
    for layer, rule in external.items():
        if not isinstance(rule, dict) or set(rule) - {"deny", "allow"} or "deny" not in rule:
            raise ValueError(f"{path}: external rule for {layer!r} needs deny and may have allow")
        rules[layer] = {
            "deny": string_list(path, rule["deny"], f"external {layer} deny"),
            "allow": set(string_list(path, rule.get("allow", []), f"external {layer} allow")),
        }
    partitions = {layer: set(string_list(path, names, f"testOnly {layer}")) for layer, names in testOnly.items()}
    return load_ranks(path, layers.get("ranks")), rules, partitions, roots


def load_ranks(path, rows):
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


def discover_files(roots):
    def raise_walk_error(error):
        raise error

    files = {}
    for root in roots:
        if not root.is_dir():
            raise ValueError(f"{root}: source directory does not exist or is not a directory")
        for directory, _, names in os.walk(root, onerror=raise_walk_error):
            for name in names:
                path = Path(directory) / name
                spelling = path.relative_to(root).as_posix()
                if path.is_file() and spelling in files and path.suffix in SOURCE_SUFFIXES:
                    raise ValueError(f"{path}: {spelling} is also {files[spelling]}")
                if path.is_file():
                    files[spelling] = path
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


def clean_lines(source):
    logical_source, line_numbers = logical_lines(source)
    clean_source = TOKENS.sub(mask_token, logical_source)
    return list(zip(clean_source.split("\n"), line_numbers))


def include_directives(lines):
    for line, line_number in lines:
        match = INCLUDE.match(line)
        if match:
            quoted, angled = match.groups()
            yield line_number, quoted or angled, quoted is not None


def module_declaration(lines):
    for line, _ in lines:
        match = MODULE.match(line)
        if match and match.group(2):
            return match.group(1) is not None, match.group(2), match.group(3)
    return None


def import_directives(lines):
    for line, line_number in lines:
        match = IMPORT.match(line)
        if match:
            exported, module, partition = match.groups()
            yield line_number, exported is not None, module, partition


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


def read_sources(files, sources):
    lines = {}
    for source in sources:
        path = files[source]
        try:
            lines[source] = clean_lines(path.read_text(encoding="utf-8-sig"))
        except UnicodeError as error:
            raise ValueError(f"{path}: {error}") from error
    return lines


def module_units(lines):
    units = {}
    primaries = {}
    partitions = {}
    for source, source_lines in lines.items():
        declaration = module_declaration(source_lines)
        if declaration is None:
            continue
        exported, module, partition = declaration
        units[source] = (exported, module, partition)
        if partition is not None:
            partitions[module, partition] = source
        elif exported:
            primaries[module] = source
    return units, primaries, partitions


def import_sites(source, source_lines, units, primaries, partitions):
    unit = units.get(source)
    is_primary = unit is not None and unit[0] and unit[2] is None
    for line, exported, module, partition in import_directives(source_lines):
        if partition is not None:
            if is_primary and exported:
                continue
            owner = unit[1] if unit is not None else None
            target = partitions.get((owner, partition))
            yield line, target, f":{partition}"
        else:
            yield line, primaries.get(module), module


def scan_includes(files, ranks):
    sources = sorted(path for path in files if PurePosixPath(path).suffix in SOURCE_SUFFIXES)
    directories = {posixpath.dirname(path) or "." for path in sources}
    prefixes, basenames = project_include_names(files, directories | ranks.keys())
    internal = []
    external = []
    unresolved = []
    lines = read_sources(files, sources)
    units, primaries, partitions = module_units(lines)
    for source in sources:
        directory = posixpath.dirname(source) or "."
        for line, target, name in import_sites(source, lines[source], units, primaries, partitions):
            if target is None:
                if name.startswith(":") or any(name.startswith(prefix) for prefix in project_modules(primaries)):
                    unresolved.append({"source": source, "line": line, "target": name})
                continue
            internal.append({"source": source, "line": line, "target": target})
            directories.add(posixpath.dirname(target) or ".")
        for line, name, quoted in include_directives(lines[source]):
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
            elif not quoted:
                external.append({"source": source, "line": line, "target": name})
    return len(sources), directories, internal, external, unresolved, lines, units, partitions


def project_modules(primaries):
    return {name.split(".", 1)[0] + "." for name in primaries} | set(primaries)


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


def top_directory(path):
    return path.split("/", 1)[0]


def external_violations(external, rules):
    violations = []
    for site in external:
        rule = rules.get(top_directory(site["source"]))
        if rule is None or site["target"] in rule["allow"]:
            continue
        if any(site["target"].startswith(prefix) for prefix in rule["deny"]):
            violations.append(site)
    return violations


def test_only_names(test_only, lines, units, partitions):
    names = {}
    for layer, stems in test_only.items():
        for stem in stems:
            matches = [source for (module, partition), source in partitions.items()
                       if partition == stem and top_directory(source) == layer]
            if not matches:
                raise ValueError(f"testOnly {layer}: no partition {stem}")
            for line, _ in lines[matches[0]]:
                for name in EXPORTED_NAME.findall(line):
                    names[name] = (layer, matches[0])
    return names


def test_only_uses(test_only, lines, units, partitions):
    names = test_only_names(test_only, lines, units, partitions)
    if not names:
        return []
    pattern = re.compile(r"\b(" + "|".join(sorted(map(re.escape, names))) + r")\b")
    violations = []
    for source, source_lines in sorted(lines.items()):
        for line, line_number in source_lines:
            for name in sorted(set(pattern.findall(line))):
                layer, partition = names[name]
                if top_directory(source) != layer:
                    violations.append({"source": source, "line": line_number, "target": name})
    return violations


def scan(roots, ranks, rules=None, test_only=None):
    files = discover_files(roots)
    file_count, directories, includes, external, unresolved, lines, units, partitions = scan_includes(files, ranks)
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
        "external_violations": external_violations(external, rules or {}),
        "test_only_uses": test_only_uses(test_only or {}, lines, units, partitions),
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

    external = report["external_violations"]
    print(f"Denied library includes: {len(external)}")
    for site in external:
        print(f"  {site['source']}:{site['line']} -> <{site['target']}>")

    uses = report["test_only_uses"]
    print(f"Uses of declarations exported only for tests: {len(uses)}")
    for site in uses:
        print(f"  {site['source']}:{site['line']} -> {site['target']}")


def main():
    location = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, action="append", help="an include root to scan; repeat for several (default: the roots in the layer file)")
    parser.add_argument("--layers", type=Path, default=location / "layers.json")
    parser.add_argument("--json", action="store_true", help="write a machine-readable report")
    parser.add_argument("--check", action="store_true", help="exit 1 if the scan finds violations")
    options = parser.parse_args()
    try:
        ranks, rules, test_only, roots = load_layers(options.layers)
        sources = options.source or [location.parent / root for root in roots] or [location.parent / "Source"]
        report = scan(sources, ranks, rules, test_only)
    except (OSError, ValueError) as error:
        print(f"CheckLayers: {error}", file=sys.stderr)
        return 2

    if options.json:
        print(json.dumps(report, indent=2))
    else:
        print_report(report)

    if options.check and any(report[key] for key in (
        "cyclic_groups", "rank_violations", "undeclared_directories", "unresolved_includes",
        "external_violations", "test_only_uses",
    )):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
