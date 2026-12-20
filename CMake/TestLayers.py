"""Exercise the public layer checker through its command-line interface."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


CHECKER = Path(__file__).resolve().with_name("CheckLayers.py")


class LayerTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.source = self.root / "Source"
        self.source.mkdir()
        self.layers = self.root / "layers.json"
        self.layers.write_text(json.dumps([["First"], ["Second", "Peer"], ["Third"], ["Fourth"], ["Fifth"]]), encoding="utf-8")

    def write(self, path, contents=""):
        target = self.source / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(contents, encoding="utf-8")

    def command(self, *arguments, expected=0):
        result = subprocess.run(
            [sys.executable, str(CHECKER), "--source", str(self.source), "--layers", str(self.layers), *arguments],
            cwd=self.root, text=True, capture_output=True, check=False,
        )
        self.assertEqual(result.returncode, expected, result.stderr or result.stdout)
        return result

    def test_clean_chain_detects_isolated_upward_regression(self):
        self.write("First/A.h", '#include <Second/B.h>\n')
        self.write("Second/B.h", '#include "Third/C.h"\n')
        self.write("Third/C.h")
        self.write("Fourth/D.h")
        self.command("--check")

        self.write("Fourth/D.h", '#include "First/A.h"\n')
        result = json.loads(self.command("--check", "--json", expected=1).stdout)
        self.assertEqual(result["cyclic_groups"], [])
        self.assertEqual(result["rank_violations"], [
            {"source": "Fourth/D.h", "line": 1, "target": "First/A.h", "kind": "upward"}
        ])
        self.assertEqual(json.loads(self.command("--json").stdout), result)

        self.write("Fourth/D.h")
        self.command("--check")

    def test_cycles_keep_all_sites_and_count_each_group_once(self):
        self.write("First/A.h", '#include "Second/B.h"\n#include "Second/B.h"\n')
        self.write("Second/B.h", '#include "First/A.h"\n')
        self.write("Third/C.h", '#include "Fourth/D.h"\n#include "Fifth/E.h"\n')
        self.write("Fourth/D.h", '#include "Fifth/E.h"\n')
        self.write("Fifth/E.h", '#include "Third/C.h"\n')
        result = json.loads(self.command("--json", "--check", expected=1).stdout)
        self.assertEqual(result["counts"], {"files": 5, "directories": 5, "internal_includes": 7, "cross_directory_edges": 6})
        groups = result["cyclic_groups"]
        self.assertEqual([group["directories"] for group in groups], [["Fifth", "Fourth", "Third"], ["First", "Second"]])
        self.assertEqual([len(group["edges"]) for group in groups], [4, 2])
        self.assertEqual([site["line"] for site in groups[1]["edges"][0]["sites"]], [1, 2])
        human = self.command().stdout
        self.assertIn("Cyclic groups: 2", human)
        self.assertIn("First/A.h:2 -> Second/B.h", human)

    def test_peers_and_undeclared_directories(self):
        self.write("Second/B.h", '#include "Peer/C.h"\n#include "Second/Nested/E.h"\n')
        self.write("Peer/C.h")
        self.write("Unknown/Isolated.cpp")
        self.write("Second/Nested/E.h")
        result = json.loads(self.command("--json", "--check", expected=1).stdout)
        self.assertEqual(result["undeclared_directories"], ["Second/Nested", "Unknown"])
        self.assertEqual(result["rank_violations"], [
            {"source": "Second/B.h", "line": 1, "target": "Peer/C.h", "kind": "peer"}
        ])

    def test_resolution_and_literal_directives(self):
        self.write("Same.h")
        self.write("First/Same.h")
        self.write("Second/B.h")
        self.write("First/A.mm", (
            '// #include "Second/B.h"\n'
            '/*\n#include "First/Missing.h"\n*/\n'
            'const auto text = R"tag(\n#include "First/Missing.h"\n)tag";\n'
            '#if 0\n#include "Same.h"\n'
            '#else\n#include <Same.h>\n#include /* operand */ <Second//B.h>\n#endif\n'
            '/* leading */ # /* middle */ include \\\n "../Second/./B.h" // trailing\n'
            '// continued \\\n#include "First/Missing.h"\n'
            '#include "Vendor/B.h"\n#include <System.h>\n#include HEADER_MACRO\n'
        ))
        result = json.loads(self.command("--json").stdout)
        self.assertEqual(result["counts"], {"files": 4, "directories": 3, "internal_includes": 4, "cross_directory_edges": 2})
        self.assertEqual(result["undeclared_directories"], ["."])
        self.assertEqual(result["unresolved_includes"], [])

        self.layers.write_text('[["First"], ["Second", "."]]', encoding="utf-8")
        self.command("--check")

    def test_unresolved_project_paths_report_physical_lines(self):
        self.write("First/A.cpp", '#include \\\n"First/Missing.h"\n#include "../Missing.h"\n')
        result = json.loads(self.command("--json", "--check", expected=1).stdout)
        self.assertEqual(result["unresolved_includes"], [
            {"source": "First/A.cpp", "line": 1, "target": "First/Missing.h"},
            {"source": "First/A.cpp", "line": 3, "target": "../Missing.h"},
        ])

    def test_missing_and_unreadable_inputs(self):
        missing = self.source / "Missing"
        for flag, path in (("--source", missing), ("--layers", missing), ("--layers", self.source)):
            for mode in ([], ["--check"]):
                result = self.command(flag, str(path), *mode, expected=2)
                self.assertIn(str(path), result.stderr)

        self.write("First/A.h")
        invalid = self.source / "First/A.h"
        invalid.write_bytes(bytes([255]))
        self.assertIn(str(invalid), self.command("--check", expected=2).stderr)

    def test_library_includes_and_test_only_partitions(self):
        self.layers.write_text(json.dumps({
            "ranks": [["First"], ["Second"]],
            "external": {"Second": {"deny": ["Gui/"], "allow": ["Gui/Colour.h"]}},
            "testOnly": {"Second": ["Probe"]},
        }), encoding="utf-8")
        self.write("Second/Second.cppm", 'export module App.Second;\nexport import :Open;\nexport import :Probe;\n')
        self.write("Second/Open.cppm", 'module;\n#include <Gui/Colour.h>\n#include <Audio/Buffer.h>\nexport module App.Second:Open;\nexport class Graph;\n')
        self.write("Second/Probe.cppm", 'export module App.Second:Probe;\nexport class Graph;\nexport class Probe {};\n')
        self.write("First/A.cppm", 'export module App.First:A;\nimport App.Second;\nexport class A { Graph* graph; };\n')
        self.command("--check")

        self.write("First/A.cppm", 'export module App.First:A;\nimport App.Second;\n// Probe\nexport class A { Probe probe; };\n')
        self.write("Second/Open.cppm", 'module;\n#include <Gui/Colour.h>\n#include <Gui/Window.h>\nexport module App.Second:Open;\n')
        result = json.loads(self.command("--check", "--json", expected=1).stdout)
        self.assertEqual(result["external_violations"], [
            {"source": "Second/Open.cppm", "line": 3, "target": "Gui/Window.h"}
        ])
        self.assertEqual(result["test_only_uses"], [
            {"source": "First/A.cppm", "line": 4, "target": "Probe"}
        ])
        human = self.command().stdout
        self.assertIn("Second/Open.cppm:3 -> <Gui/Window.h>", human)
        self.assertIn("First/A.cppm:4 -> Probe", human)

    def test_imports_are_dependencies(self):
        self.write("Fourth/Fourth.cppm", 'export module App.Fourth;\nexport import :D;\nexport import :Low;\n')
        self.write("Fourth/D.cppm", 'export module App.Fourth:D;\n')
        self.write("Fifth/Low.cppm", 'export module App.Fourth:Low;\n')
        self.write("Fifth/E.cpp", 'module App.Fourth;\nimport :Low;\n')
        self.write("Third/C.cppm", 'export module App.Third:C;\nimport App.Fourth;\nimport std;\n')
        result = json.loads(self.command("--json", "--check").stdout)
        self.assertEqual(result["counts"]["internal_includes"], 2)

        self.write("Fifth/E.cpp", 'module App.Fourth;\nimport :D;\nimport :Missing;\nimport App.Missing;\n')
        result = json.loads(self.command("--json", "--check", expected=1).stdout)
        self.assertEqual(result["rank_violations"], [
            {"source": "Fifth/E.cpp", "line": 2, "target": "Fourth/D.cppm", "kind": "upward"}
        ])
        self.assertEqual(result["unresolved_includes"], [
            {"source": "Fifth/E.cpp", "line": 3, "target": ":Missing"},
            {"source": "Fifth/E.cpp", "line": 4, "target": "App.Missing"},
        ])

    def test_include_roots_scan_as_one_tree(self):
        second = self.root / "Second"
        (second / "Third").mkdir(parents=True)
        (second / "Third/C.h").write_text('#include "First/A.h"\n', encoding="utf-8")
        self.write("First/A.h")
        self.layers.write_text(json.dumps({"roots": ["Source", "Second"], "ranks": [["Third"], ["First"]]}), encoding="utf-8")
        result = json.loads(self.command("--source", str(second), "--json", "--check").stdout)
        self.assertEqual(result["counts"]["files"], 2)
        self.assertEqual(result["unresolved_includes"], [])

        self.write("Third/D.h")
        (second / "Third/D.h").write_text("", encoding="utf-8")
        result = self.command("--source", str(second), "--check", expected=2)
        self.assertIn("Third/D.h is also", result.stderr)

    def test_malformed_layer_rules_rejected(self):
        for invalid in ('{"ranks": []}', '{"external": {}}', '{"ranks": [["First"]], "other": {}}',
                        '{"ranks": [["First"]], "testOnly": {"First": "A"}}',
                        '{"ranks": [["First"]], "roots": "Source"}',
                        '{"ranks": [["First"]], "external": {"First": {"allow": ["Gui/"]}}}',
                        '{"ranks": [["First"]], "external": {"First": {"deny": [""]}}}'):
            with self.subTest(layers=invalid):
                self.layers.write_text(invalid, encoding="utf-8")
                self.assertIn(str(self.layers), self.command("--json", expected=2).stderr)

    def test_malformed_ranks_rejected(self):
        for invalid in ('null', '{', '[]', '[[]]', '[["First"], ["First"]]', '[[8]]',
                        '[["../First"]]', '[["First/"]]', '[["/First"]]', '[["First//Nested"]]'):
            with self.subTest(layers=invalid):
                self.layers.write_text(invalid, encoding="utf-8")
                self.assertIn(str(self.layers), self.command("--json", expected=2).stderr)


if __name__ == "__main__":
    unittest.main()
