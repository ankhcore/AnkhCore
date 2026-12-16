"""Release gate: collects the build, test, privacy and installer results and keeps "skipped" apart from "passed".

  python tools/release_gate.py --selftest <report.txt> --setup <setup-sandbox-report.txt> [--exe <built program>] --staged <package-root> --version <expected-version>

Runs the console suites, then reads the two reports the built programs wrote.
Exit 0: everything ran and passed. 2: nothing failed but something was skipped or not run. 1: a failure.
"""
import argparse
from staged_health import staged_health
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SUITES = [('base tests', ['cmd', '/c', 'tools\\test_base.cmd']),
          ('smart engines', ['cmd', '/c', 'tools\\test_smart_engines.cmd']),
          ('roadmap checks', ['cmd', '/c', 'tools\\test_roadmap.cmd']),
          ('privacy', [sys.executable, 'tools/check_privacy.py']),
          ('release assets', [sys.executable, 'tools/check_release_assets.py'])]


def read_report(path, newer_than=None):
    """(status, detail) of a PASS/FAIL/SKIP report. A missing, empty or old report is never a pass."""
    if not path or not os.path.isfile(path):
        return 'MISSING', 'no report'
    if newer_than and os.path.getmtime(path) < os.path.getmtime(newer_than):
        return 'MISSING', 'report is older than the program it should cover'
    raw = Path(path).read_bytes()
    text = raw.decode('utf-16' if raw[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8-sig', 'replace')
    count = {word: sum(line.startswith(word) for line in text.splitlines()) for word in ('PASS', 'FAIL', 'SKIP')}
    detail = '%(PASS)d passed, %(FAIL)d failed, %(SKIP)d skipped' % count
    if count['FAIL']:
        return 'FAIL', detail
    if not count['PASS']:
        return 'MISSING', detail
    return ('SKIP' if count['SKIP'] else 'PASS'), detail


def run_suite(command):
    done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, errors='replace')
    out = done.stdout + done.stderr
    if done.returncode:
        tail = [line for line in out.splitlines() if line.strip()][-1:]
        return 'FAIL', 'exit %d %s' % (done.returncode, ''.join(tail))
    skipped = sum(line.startswith('SKIP') for line in out.splitlines())
    return ('SKIP', '%d skipped' % skipped) if skipped else ('PASS', 'exit 0')


def verdict(results):
    states = {status for _, status, _ in results}
    if 'FAIL' in states:
        return 1, 'FAILED'
    if states - {'PASS'}:
        return 2, 'INCOMPLETE (skipped or not run is not a pass)'
    return 0, 'PASSED'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--selftest', help='report.txt written by AnkhCore_TEST.exe --selftest')
    parser.add_argument('--setup', help='report written by AnkhSetup_TEST.exe --sandbox-test')
    parser.add_argument('--exe', help='the built program; reports older than it do not count')
    parser.add_argument('--staged', help='staged installation tree with installed-files.sha256')
    parser.add_argument('--version', help='expected four-part package version')
    args = parser.parse_args(argv)
    results = [(name, *run_suite(command)) for name, command in SUITES]
    results.append(('intelligence', *run_suite(['cmd', '/c', r'tools\test_intelligence46.cmd'])))
    results.append(('package health', *staged_health(args.staged, ROOT/'build-test/ai46/test_intelligence46.exe', args.version)))
    results.append(('interface selftest', *read_report(args.selftest, args.exe)))
    results.append(('installer sandbox', *read_report(args.setup, args.exe)))
    code, word = verdict(results)
    for name, status, detail in results:
        print('%-8s %-20s %s' % (status, name, detail))
    print('Release gate: ' + word)
    return code


if __name__ == '__main__':
    sys.exit(main())
