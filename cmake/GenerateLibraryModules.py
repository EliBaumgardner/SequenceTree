"""Generate the module wrappers that let SequenceTree's modules import JUCE and ArsNovaUI.

Each wrapper includes a library's headers once, in its global module fragment, and exports the
library's namespace-scope names with using-declarations. A partition imports the wrapper instead
of including the headers, so the library is parsed once rather than copied into every partition's
module file. Clang's modules documentation describes the cost of those copies under "Reduce
duplications" and this layout under "export-using style".

The names are read with libclang from the headers as they compile for this build, once with the
Debug defines and once with the Release ones, and a wrapper exports only the names both declare,
so one wrapper serves both configurations: JUCE declares some names, such as its debug link check
and LiveConstantEditor, in one only. Run the script after configuring and again after moving JUCE
or ArsNovaUI. It writes Modules/Libraries/ by
default; --check compares instead and exits 1 when a wrapper is out of date.
"""

import argparse
import ctypes
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile
import textwrap

import clang.cindex as cindex


ROOT = Path(__file__).resolve().parent.parent
LIBCLANG_CANDIDATES = [
    "/opt/homebrew/opt/llvm/lib/libclang.dylib",
    "/usr/local/opt/llvm/lib/libclang.dylib",
]
DEBUG_DEFINES = ["-DDEBUG=1", "-D_DEBUG=1"]
RELEASE_DEFINES = ["-DNDEBUG=1", "-D_NDEBUG=1", "-DNDEBUG"]
STANDARD_ALWAYS = {
    "operator==", "operator!=", "operator<", "operator>", "operator<=", "operator>=", "operator<=>", "operator+",
    "operator-", "type_info", "initializer_list", "strong_ordering", "weak_ordering", "partial_ordering",
    "tuple_size", "tuple_element", "get", "align_val_t",
}
STANDARD_USE = re.compile(r"\bstd((?:::[A-Za-z_]\w*)+)")
PLATFORM_FILE_MARKERS = ("/native/", "_mac", "_ios", "_android", "_linux", "_windows", "_win32", "_bsd", "_wasm")
EXPORTED_KINDS = {
    cindex.CursorKind.CLASS_DECL,
    cindex.CursorKind.STRUCT_DECL,
    cindex.CursorKind.UNION_DECL,
    cindex.CursorKind.ENUM_DECL,
    cindex.CursorKind.CLASS_TEMPLATE,
    cindex.CursorKind.FUNCTION_DECL,
    cindex.CursorKind.FUNCTION_TEMPLATE,
    cindex.CursorKind.TYPEDEF_DECL,
    cindex.CursorKind.TYPE_ALIAS_DECL,
    cindex.CursorKind.TYPE_ALIAS_TEMPLATE_DECL,
    cindex.CursorKind.VAR_DECL,
    cindex.CursorKind.CONCEPT_DECL,
}

STANDARD_HEADERS = [
    "algorithm", "array", "atomic", "bit", "charconv", "chrono", "cmath", "compare", "concepts",
    "cstddef", "cstdint", "cstdio", "cstdlib", "cstring", "deque", "exception", "functional",
    "initializer_list", "iterator", "latch", "limits", "map", "memory", "new", "optional", "ranges", "set",
    "span", "sstream", "string", "string_view", "thread", "type_traits", "typeinfo", "unordered_map",
    "unordered_set", "utility", "vector",
]

LIBRARIES = {
    "SequenceTree.Standard": {
        "path": "Libraries/Standard/Standard.cppm",
        "unit": "Modules/Core/Core.cppm",
        "imports": [],
        "headers": [f"<{header}>" for header in STANDARD_HEADERS],
        "sources": ["c++/v1/"],
        "namespaces": ["std"],
        "standardLibrary": True,
        "globals": ["operator new", "operator delete", "operator new[]", "operator delete[]"],
        "libraryOnly": [
            ("__GLIBCXX__", "__gnu_cxx", ["operator==", "operator<=>", "operator+", "operator-"]),
            ("_LIBCPP_VERSION", "std::ranges", ["operator|"]),
        ],
        "overview": [
            "SequenceTree.Standard exports the C++ standard library names SequenceTree's code names, "
            "so a unit imports this module instead of including their headers. A name declared in an "
            "imported module's global module fragment is never visible to the importer, so without "
            "it every unit would repeat its own standard includes. Macros never cross an import: a "
            "unit that uses assert or a locale category still includes <cassert> or <clocale>.",
            "cmake/GenerateLibraryModules.py writes this file from the std:: names in Modules/ and "
            "Tests/, checked against the C++ library headers the build uses. It exports only those "
            "names, because every standard library declares the names the code compiles against "
            "but each one declares different extras. Run it again after code names a standard name "
            "it did not use before, and add the name's header to STANDARD_HEADERS if it is new, "
            "rather than editing the names here.",
        ],
    },
    "SequenceTree.Libraries": {
        "path": "Libraries/Libraries.cppm",
        "unit": "Modules/Processor/PluginProcessor.cppm",
        "imports": [],
        "headers": [
            "<ArsNovaUI/Canvas/CanvasIdentifiers.h>",
            "<ArsNovaUI/Theme/InterfaceIdentifiers.h>",
            "<ArsNovaUI/Theme/Visuals.h>",
            "<juce_audio_basics/juce_audio_basics.h>",
            "<juce_audio_devices/juce_audio_devices.h>",
            "<juce_audio_processors/juce_audio_processors.h>",
            "<juce_core/juce_core.h>",
            "<juce_data_structures/juce_data_structures.h>",
            "<juce_events/juce_events.h>",
            "<juce_graphics/juce_graphics.h>",
        ],
        "namespaces": ["juce", "ArsNovaUI"],
        "sources": [
            "juce_audio_basics/", "juce_audio_devices/", "juce_audio_processors/",
            "juce_audio_processors_headless/", "juce_core/", "juce_data_structures/",
            "juce_events/", "juce_graphics/", "ArsNovaUI/Canvas/CanvasIdentifiers.h",
            "ArsNovaUI/Theme/InterfaceIdentifiers.h", "ArsNovaUI/Theme/Visuals.h",
        ],
        "overview": [
            "SequenceTree.Libraries exports the names of the JUCE modules the processor builds on "
            "(core, events, data structures, graphics and the audio modules) and of the three ArsNovaUI "
            "identifier headers the processor may read. A partition imports this module instead of "
            "including the headers, so JUCE is parsed once for the whole program.",
            "cmake/GenerateLibraryModules.py writes this file from the headers. Run it again after "
            "moving JUCE or ArsNovaUI rather than editing the names here.",
        ],
    },
    "SequenceTree.Interface": {
        "path": "Libraries/Interface/Interface.cppm",
        "unit": "Modules/Editor/PluginEditor.cppm",
        "imports": ["SequenceTree.Libraries"],
        "headers": "editor",
        "sources": ["juce_gui_basics/", "juce_gui_extra/", "ArsNovaUI/"],
        "namespaces": ["juce", "ArsNovaUI"],
        "overview": [
            "SequenceTree.Interface exports the names of JUCE's interface modules (gui_basics and "
            "gui_extra) and of every ArsNovaUI header, and re-exports SequenceTree.Libraries. The editor and the plugin import it; the processor's "
            "rank in cmake/layers.json keeps it out of the processor.",
            "cmake/GenerateLibraryModules.py writes this file from the headers. Run it again after "
            "moving JUCE or ArsNovaUI rather than editing the names here.",
        ],
    },
}


def load_libclang():
    configured = os.environ.get("LIBCLANG_PATH")
    for candidate in [configured, *LIBCLANG_CANDIDATES]:
        if candidate and Path(candidate).is_file():
            cindex.Config.set_library_file(candidate)
            return


def inline_namespace(cursor):
    test = cindex.conf.lib.clang_Cursor_isInlineNamespace
    test.argtypes = [cindex.Cursor]
    test.restype = ctypes.c_uint
    return bool(test(cursor))


def compile_arguments(build_dir, unit):
    commands = json.loads((build_dir / "compile_commands.json").read_text(encoding="utf-8"))
    entry = next(item for item in commands if item["file"].endswith(unit))
    words = entry["arguments"] if "arguments" in entry else shlex.split(entry["command"])
    kept = []
    skip = False
    for word in words[1:]:
        if skip:
            skip = False
            continue
        if word in ("-o", "-MT", "-MF", "-x", "-c"):
            skip = word != "-c"
            continue
        if word.startswith(("@", "-fmodule-output", "-fmodules-reduced-bmi", "-MD")) or word == entry["file"]:
            continue
        kept.append(word)
    resource = subprocess.run([words[0], "-print-resource-dir"], capture_output=True, text=True, check=True).stdout.strip()
    return kept + ["-resource-dir", resource, "-x", "c++", "-Wno-everything"]


def configurations(arguments):
    plain = [word for word in arguments if word not in DEBUG_DEFINES + RELEASE_DEFINES]
    return [plain + DEBUG_DEFINES, plain + RELEASE_DEFINES]


def shared_names(headers, spec, arguments):
    found = [namespace_names(headers, spec, configuration) for configuration in configurations(arguments)]
    (names, aliases), (other, other_aliases) = found
    shared = {scope: group & other.get(scope, set()) for scope, group in names.items()}
    shared_aliases = {scope: {name: target for name, target in group.items() if other_aliases.get(scope, {}).get(name) == target}
                      for scope, group in aliases.items()}
    return {scope: group for scope, group in shared.items() if group}, shared_aliases


def editor_headers(library):
    found = {"<juce_gui_basics/juce_gui_basics.h>", "<juce_gui_extra/juce_gui_extra.h>"}
    for path in (library / "ArsNovaUI").rglob("*.h"):
        found.add(f"<{path.relative_to(library).as_posix()}>")
    return sorted(found)


def from_sources(cursor, sources):
    location = cursor.location.file
    if location is None:
        return False
    name = location.name.replace("\\", "/")
    if any(marker in name for marker in PLATFORM_FILE_MARKERS):
        return False
    return any(f"/{source}" in name for source in sources)


def exportable(cursor):
    if not cursor.spelling or cursor.spelling.startswith(("(", "<")) or "(unnamed" in cursor.spelling or "(anonymous" in cursor.spelling:
        return False
    if cursor.linkage == cindex.LinkageKind.INTERNAL:
        return False
    if cursor.availability == cindex.AvailabilityKind.DEPRECATED:
        return False
    return True


def variable_template(cursor):
    first = next(cursor.get_tokens(), None)
    return cursor.kind == cindex.CursorKind.UNEXPOSED_DECL and first is not None and first.spelling == "template"


def collect(cursor, sources, scope, found, kinds):
    names, internal, aliases = found
    for child in cursor.get_children():
        if child.kind == cindex.CursorKind.NAMESPACE_ALIAS and cindex.CursorKind.NAMESPACE_ALIAS in kinds:
            if not child.spelling.startswith("_") and from_sources(child, sources):
                target = [token.spelling for token in child.get_tokens()][3:]
                aliases.setdefault(scope, {})[child.spelling] = "".join(target).rstrip(";")
            continue
        if child.kind == cindex.CursorKind.NAMESPACE:
            if inline_namespace(child):
                collect(child, sources, scope, found, kinds)
            elif child.spelling and not child.spelling.startswith(("(", "_")):
                collect(child, sources, scope + (child.spelling,), found, kinds)
            continue
        if child.linkage == cindex.LinkageKind.INTERNAL:
            internal.add((scope, child.spelling))
        if child.kind not in kinds or child.spelling.startswith("_") or not from_sources(child, sources):
            continue
        if child.kind == cindex.CursorKind.UNEXPOSED_DECL and not variable_template(child):
            continue
        if child.semantic_parent is not None and child.semantic_parent.spelling != cursor.spelling:
            continue
        if child.semantic_parent is None or child.semantic_parent.kind != cindex.CursorKind.NAMESPACE:
            continue
        if child.kind == cindex.CursorKind.ENUM_DECL and not child.is_scoped_enum():
            for value in child.get_children():
                if value.kind == cindex.CursorKind.ENUM_CONSTANT_DECL and exportable(value):
                    names.setdefault(scope, set()).add(value.spelling)
        if exportable(child):
            names.setdefault(scope, set()).add(child.spelling)


def namespace_names(headers, spec, arguments):
    with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as source:
        source.write("".join(f"#include {header}\n" for header in headers))
    try:
        unit = cindex.Index.create().parse(source.name, args=arguments)
    finally:
        os.unlink(source.name)
    errors = [d for d in unit.diagnostics if d.severity >= cindex.Diagnostic.Error]
    if errors:
        raise SystemExit("\n".join(str(error) for error in errors[:20]))
    names = {}
    internal = set()
    aliases = {}
    standard = {cindex.CursorKind.USING_DECLARATION, cindex.CursorKind.UNEXPOSED_DECL, cindex.CursorKind.NAMESPACE_ALIAS}
    kinds = EXPORTED_KINDS | (standard if spec.get("standardLibrary") else set())
    for child in unit.cursor.get_children():
        if child.kind == cindex.CursorKind.NAMESPACE and child.spelling in spec["namespaces"]:
            collect(child, spec["sources"], (child.spelling,), (names, internal, aliases), kinds)
    kept = {scope: {name for name in group if (scope, name) not in internal} for scope, group in names.items()}
    return {scope: group for scope, group in kept.items() if group}, aliases


def namespace_scope(names, aliases, scope, part):
    if part in aliases.get(scope, {}):
        return scope + tuple(aliases[scope][part].split("::"))
    inner = scope + (part,)
    if any(known[:len(inner)] == inner for known in names):
        return inner
    return None


def used_names(names, aliases, roots):
    used = {("std",): STANDARD_ALWAYS & names[("std",)]}
    kept = {}
    missing = set()
    for root in roots:
        for path in sorted(root.rglob("*")):
            if path.suffix not in (".cpp", ".cppm", ".h") or "Libraries" in path.relative_to(ROOT).parts[:2]:
                continue
            for match in STANDARD_USE.finditer(path.read_text(encoding="utf-8")):
                scope = ("std",)
                for part in match.group(1).split("::")[1:]:
                    inner = namespace_scope(names, aliases, scope, part)
                    if inner is None:
                        break
                    if part in aliases.get(scope, {}):
                        kept.setdefault(scope, {})[part] = aliases[scope][part]
                    scope = inner
                else:
                    continue
                if part in names.get(scope, ()):
                    used.setdefault(scope, set()).add(part)
                else:
                    missing.add("::".join(scope + (part,)))
    if missing:
        raise SystemExit("Not declared by STANDARD_HEADERS: " + ", ".join(sorted(missing)))
    return used, kept


def render(module, spec, headers, names, aliases):
    lines = ["module;", ""]
    lines += [f"#include {header}" for header in headers]
    lines += ["", f"export module {module};", ""]
    lines += [f"export import {name};" for name in spec["imports"]]
    if spec["imports"]:
        lines.append("")
    overview = []
    for paragraph in spec["overview"]:
        if overview:
            overview.append("")
        overview += textwrap.wrap(paragraph, 92, initial_indent="    ", subsequent_indent="    ")
    lines += ["/*", *overview, "*/", ""]
    if spec.get("globals"):
        lines += ["export", "{", *[f"using ::{name};" for name in spec["globals"]], "}", ""]
    for scope in sorted(set(names) | set(aliases)):
        lines.append(f"export namespace {'::'.join(scope)}")
        lines.append("{")
        qualified = "::".join(scope)
        lines += [f"using {qualified}::{name};" for name in sorted(names.get(scope, ()))]
        lines += [f"namespace {name} = {target};" for name, target in sorted(aliases.get(scope, {}).items())]
        lines += ["}", ""]
    for macro, namespace, members in spec.get("libraryOnly", []):
        lines += [f"#if defined({macro})", f"export namespace {namespace}", "{"]
        lines += [f"using {namespace}::{name};" for name in members]
        lines += ["}", "#endif", ""]
    return "\n".join(lines).rstrip("\n") + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "cmake-build-debug")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "Modules")
    parser.add_argument("--arsnovaui", type=Path, default=ROOT / "External" / "ArsNovaUI")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    load_libclang()
    stale = []
    for module, spec in LIBRARIES.items():
        arguments = compile_arguments(args.build_dir, spec["unit"])
        headers = editor_headers(args.arsnovaui) if spec["headers"] == "editor" else spec["headers"]
        names, aliases = shared_names(headers, spec, arguments)
        if spec.get("standardLibrary"):
            names, aliases = used_names(names, aliases, [ROOT / "Modules", ROOT / "Tests"])
        text = render(module, spec, headers, names, aliases)
        target = args.output_dir / spec["path"]
        if args.check:
            if not target.is_file() or target.read_text(encoding="utf-8") != text:
                stale.append(str(target))
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")
        print(f"{target}: {sum(len(group) for group in names.values())} names")
    if stale:
        print("Out of date: " + ", ".join(stale), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
