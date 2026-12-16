import unittest
from contextlib import redirect_stdout
from datetime import datetime, timedelta, timezone
from io import StringIO
from report_soak import summarize


def samples(steps):
    t = 0
    for step in steps:
        t += step
        yield dict(utc=(datetime(2026, 1, 1, tzinfo=timezone.utc) + timedelta(seconds=t)).isoformat(),
                   elapsed=t, cpuPercent=95 if step > 300 else 0.2, privateBytes=1048576)


class TraceTest(unittest.TestCase):
    def result_for(self, steps):
        out = StringIO()
        with redirect_stdout(out):
            gaps = summarize(samples(steps), 300)
        return gaps, out.getvalue()

    def test_gap_breaks_coverage(self):
        gaps, report = self.result_for([300] * 280 + [3000] + [300] * 10)
        self.assertEqual(gaps, 1)
        self.assertIn("24 h continuous coverage: unconfirmed", report)
        self.assertIn("0.2000%", report)

    def test_recovery(self):
        _, report = self.result_for([3000] + [300] * 288)
        self.assertIn("24 h continuous coverage: yes", report)
        self.assertIn("72 h continuous coverage: unconfirmed", report)

    def test_full(self):
        gaps, report = self.result_for([300] * 864)
        self.assertEqual(gaps, 0)
        self.assertIn("72 h continuous coverage: yes", report)

    def test_short_trace_fails_release_gate(self):
        with redirect_stdout(StringIO()):
            self.assertNotEqual(summarize(samples([300,300]), 300, 24), 0)
            self.assertEqual(summarize(samples([300]*288), 300, 24), 0)
            self.assertNotEqual(summarize(samples([300]*288), 300, 72), 0)

    def test_gap_cannot_create_memory_trend(self):
        rows = list(samples([300,300,300,900,300,300,300]))
        for i, row in enumerate(rows):
            row["privateBytes"] = 1048576 * (999 if i in (0,3,4) else 10 if i<3 else 100)
        out = StringIO()
        with redirect_stdout(out):
            self.assertEqual(summarize(rows,300,warmup=450),1)
        self.assertEqual(out.getvalue().count("slope +0.000"),2)
        self.assertNotIn("999.00",out.getvalue())

    def test_duplicate(self):
        with self.assertRaises(ValueError):
            self.result_for([300, 0])


if __name__ == "__main__":
    unittest.main()
