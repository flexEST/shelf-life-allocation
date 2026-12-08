import itertools
import pathlib
import random
import subprocess
import tempfile
import unittest

BIN = pathlib.Path(__file__).resolve().parent / "shelf-life-allocation"


def invoke(tsv):
    with tempfile.TemporaryDirectory() as directory:
        path = pathlib.Path(directory) / "input.tsv"
        path.write_text(tsv, encoding="utf-8")
        return subprocess.run([BIN, path], text=True, capture_output=True, check=False)


class AllocatorTest(unittest.TestCase):
    def test_fixture_reports_both_shortage_causes(self):
        result = subprocess.run([BIN, BIN.parent / "examples/dispatch.tsv"],
                                text=True, capture_output=True, check=False)
        self.assertEqual(result.returncode, 1)
        self.assertIn("SHORT\tWHOLESALE\tYOGURT\t4", result.stdout)
        self.assertIn("short_without_earlier_orders=0;short_after_earlier_claims=4", result.stdout)
        self.assertIn("short_without_earlier_orders=1;short_after_earlier_claims=0", result.stdout)

    def test_equal_cutoff_and_priority(self):
        r = invoke("DAY\t10\nLOT\tA\tSKU\t20\t1\nORDER\tO\tSKU\t15\t5\t1\t3\n")
        self.assertEqual(r.returncode, 0)
        self.assertIn("ALLOC\tO\tA\t1\tremaining_days_at_arrival=5", r.stdout)

    def test_short_dated_does_not_fill_order(self):
        r = invoke("DAY\t10\nLOT\tA\tSKU\t19\t2\nORDER\tO\tSKU\t15\t5\t1\t3\n")
        self.assertEqual(r.returncode, 1)
        self.assertIn("eligible_stock_initial=0;short_dated_stock_initial=2", r.stdout)
        self.assertIn("LEFT\tA\tSKU\t2", r.stdout)
        self.assertNotIn("ALLOC\t", r.stdout)

    def test_ties_and_input_order(self):
        records = ["LOT\tB\tS\t10\t1", "LOT\tA\tS\t10\t1",
                   "ORDER\tB\tS\t7\t1\t1\t5", "ORDER\tA\tS\t7\t1\t1\t5"]
        a = invoke("DAY\t0\n" + "\n".join(records))
        b = invoke("\n".join(reversed(records)) + "\nDAY\t0\n")
        self.assertEqual(a.stdout, b.stdout)
        self.assertIn("ALLOC\tA\tA\t1", a.stdout)

    def test_bad_input(self):
        for data in ("LOT\tA\tS\t9\t1\n", "DAY\t+5\n", "DAY\t5\nDAY\t5\n",
                     "DAY\t0\nLOT\tA\tS\t1\t0\n", "DAY\t4\nORDER\tO\tS\t3\t0\t1\t1\n",
                     "DAY\t0\nLOT\tX\tS\t2\t1\nLOT\tX\tY\t2\t1\n"):
            with self.subTest(data=data):
                r = invoke(data)
                self.assertEqual(r.returncode, 2)
                self.assertEqual(r.stdout, "")
                self.assertTrue(r.stderr.startswith("error:"))

    def test_small_random_allocations_match_exhaustive_objective(self):
        randomizer = random.Random(3208)
        for _ in range(50):
            expiry = [randomizer.randrange(1, 8) for _ in range(4)]
            min_expiry = [randomizer.randrange(1, 8) for _ in range(3)]
            demand = [randomizer.randrange(1, 4) for _ in range(3)]
            lines = ["DAY\t0"] + [f"LOT\tL{i}\tS\t{e}\t1" for i, e in enumerate(expiry)]
            lines += [f"ORDER\t{i}\tS\t0\t{m}\t{q}\t{3-i}"
                      for i, (m, q) in enumerate(zip(min_expiry, demand))]
            r = invoke("\n".join(lines))
            actual = [0] * 3
            for line in r.stdout.splitlines():
                if line.startswith("ALLOC\t"):
                    _, i, lot, qty, _ = line.split("\t")
                    self.assertGreaterEqual(expiry[int(lot[1:])], min_expiry[int(i)])
                    actual[int(i)] += int(qty)
            best = (0, 0, 0)
            for choices in itertools.product(range(-1, 3), repeat=4):
                if any(i >= 0 and e < min_expiry[i] for e, i in zip(expiry, choices)):
                    continue
                counts = tuple(choices.count(i) for i in range(3))
                if all(c <= q for c, q in zip(counts, demand)):
                    best = max(best, counts)
            self.assertEqual(tuple(actual), best, (expiry, min_expiry, demand, r.stderr))


if __name__ == "__main__":
    unittest.main()
