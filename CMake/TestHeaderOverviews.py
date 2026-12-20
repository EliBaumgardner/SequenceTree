import tempfile
from pathlib import Path
import unittest

from CheckHeaderOverviews import headers, overview

BLOCK = "/*\n    Example stores the selected note.\n*/\n"


class HeaderTests(unittest.TestCase):
    def test_strings_and_includes_after_declarations_are_code(self):
        source = '#pragma once\n#include "note.h"\n' + BLOCK
        source += 'const char* url = "https://host";\nauto x = R"(/*)";\n#include "after.h"\n'
        self.assertIn("selected note", overview(source))

    def test_one_complete_overview(self):
        for source in ["", "// note", BLOCK * 2, BLOCK + "// note", "/*\n  \n*/",
                       "/*\n    unfinished", "/* text */", "/*\ntext\n*/", " " + BLOCK]:
            with self.subTest(source=source), self.assertRaises(ValueError):
                overview(source)

    def test_position(self):
        for source in ["enum Kind {};\n" + BLOCK, BLOCK + '# include "note.h"\n']:
            with self.subTest(source=source), self.assertRaises(ValueError):
                overview(source)

    def test_module_interfaces(self):
        partition = "module;\n#include <vector>\nexport module App.Core:Note;\nimport App.Model;\nimport :Pitch;\n"
        self.assertIn("selected note", overview(partition + BLOCK + "export class Note {};\n"))
        primary = "export module App.Core;\n" + BLOCK + "export import :Note;\n"
        self.assertIn("selected note", overview(primary))
        for source in [partition + "export class Note;\n" + BLOCK, "export module App.Core:Note;\n" + BLOCK + "import :Pitch;\n"]:
            with self.subTest(source=source), self.assertRaises(ValueError):
                overview(source)

    def test_module_interface_beside_implementation(self):
        with tempfile.TemporaryDirectory() as folder:
            interface = Path(folder) / "Note.cppm"
            interface.write_text(BLOCK)
            self.assertEqual(headers([interface.with_suffix(".cpp")]), [interface])
            self.assertEqual(headers([Path(folder)]), [interface])

    def test_implementation_only_and_test_headers(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            header = root / "Tests" / "Harness.h"
            header.parent.mkdir()
            header.write_text(BLOCK)
            self.assertEqual(headers([header.with_suffix(".cpp")]), [header])
            self.assertEqual(headers([root, header, root / "other.cpp"]), [header])


if __name__ == "__main__":
    unittest.main()
