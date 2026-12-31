"""Run with python3 tests/test_csv_to_facts.py."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "csv_to_facts.py"


class CsvToFactsTest(unittest.TestCase):
    def convert(self, nodes, relationships):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "nodes.csv").write_text(nodes, encoding="utf-8")
            (root / "relationships.csv").write_text(relationships, encoding="utf-8")
            return subprocess.run(
                [sys.executable, str(SCRIPT), "nodes.csv", "relationships.csv"],
                cwd=root, capture_output=True, text=True, encoding="utf-8",
            )

    def test_duplicate_name_with_different_label(self):
        result = self.convert("name,label\nAda,Person\n\nAda,Author\n", "from,type,to\n")
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout, "")
        self.assertIn("nodes.csv:4: duplicate node name 'Ada'", result.stderr)

    def test_unknown_endpoint_after_valid_relationship(self):
        for field, row in [("from", "Note g,CITES,Note G"), ("to", "Ada,WROTE,Note g")]:
            with self.subTest(field=field):
                result = self.convert("name\nAda\nNote G\n",
                                      f"from,type,to\nAda,WROTE,Note G\n{row}\n")
                self.assertEqual(result.returncode, 1)
                self.assertEqual(result.stdout, "")
                self.assertIn(f"relationships.csv:3: unknown node 'Note g' in '{field}' column",
                              result.stderr)

    def test_self_loop_and_repeated_edges(self):
        result = self.convert('name\n"A,B"\n"a,b"\n',
                              'from,type,to\n"A,B",IS,"A,B"\n"A,B",IS,"a,b"\n"A,B",IS,"a,b"\n')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.splitlines(), [
            "(A,B)", "(a,b)", "(A,B)-[:IS]->(A,B)", "(A,B)-[:IS]->(a,b)", "(A,B)-[:IS]->(a,b)",
        ])


if __name__ == "__main__":
    unittest.main()
