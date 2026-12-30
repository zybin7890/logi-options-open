"""Compare two commits on one Xvfb server. Figures measure UI handling through
the posted Qt update, not presentation or the duration of the slide animation.
Startup is main() to first window exposure. Save includes debounce + validation.
"""
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile

PROBE = Path(__file__).with_name("ui-benchmark.inc").read_text()
FIELDS = ["startup", "first_open", "reopen", "search", "bind", "bind_to_file"]


def instrument(app):
    # The baseline and current sources use different spacing and brace styles.
    for name, prefix, code in (
        ("main", "", "benchmarkClock.start();"),
        ("interactionTests", "static QElapsedTimer benchmarkClock;\n", PROBE),
    ):
        definition = r"^[ \t]*int\s+" + name + r"\s*\([^(){};]*\)\s*\{"
        app, count = re.subn(definition, lambda m: prefix + m[0] + "\n" + code + "\n",
                             app, flags=re.MULTILINE)
        if count != 1:
            raise RuntimeError(f"Expected one definition of {name}, found {count}")
    return app


def build(root, sha):
    root.mkdir()
    archive = subprocess.check_output(["git", "archive", sha])
    subprocess.run(["tar", "-x", "-C", root], input=archive, check=True)
    app = root / "ui/app.cpp"
    app.write_text(instrument(app.read_text()))
    out = root / "build"
    subprocess.run(["cmake", "-S", root, "-B", out, "-G", "Ninja",
                    "-DCMAKE_CXX_COMPILER=clang++-19", "-DCMAKE_BUILD_TYPE=Release"], check=True)
    subprocess.run(["cmake", "--build", out, "--parallel", "2", "--target",
                    "logi-cli", "logi-linux-gui-tests"], check=True)
    return out / "logi-linux-gui-tests"


def sample(program):
    with tempfile.TemporaryDirectory() as home:
        env = dict(os.environ, HOME=home, QT_QPA_PLATFORM="xcb",
                   XDG_CONFIG_HOME=home, XDG_DATA_HOME=home, XDG_RUNTIME_DIR=home)
        env.pop("LOGI_TEST_EVIDENCE", None)
        proc = subprocess.run([program], cwd=program.parent, env=env, timeout=35,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        match = re.search(r"UI_TIMINGS_US ((?:\d+ ){5}\d+)", proc.stdout)
        if proc.returncode or not match:
            raise RuntimeError(proc.stdout[-2000:])
        return dict(zip(FIELDS, map(int, match.group(1).split()), strict=True))


def main(before, after, output):
    with tempfile.TemporaryDirectory() as tmp:
        report = {"unit": "us", "order": "first process per variant, then 40 alternating AB/BA pairs, fresh temporary HOME"}
        programs = {}
        for name, rev in (("before", before), ("after", after)):
            sha = subprocess.check_output(["git", "rev-parse", "--verify", rev], text=True).strip()
            report[name] = {"commit": sha, "samples": []}
            programs[name] = build(Path(tmp) / name, sha)
        for name,program in programs.items():
            report[name]["first_process"] = sample(program)
        for iteration in range(40):
            for name in reversed(programs) if iteration % 2 else programs:
                report[name]["samples"].append(sample(programs[name]))
        for name in programs:
            report[name]["median"] = {
                key: statistics.median(row[key] for row in report[name]["samples"]) for key in FIELDS
            }
            print(name, report[name]["median"])
            report[name]["p95"] = {
                key: sorted(row[key] for row in report[name]["samples"])[37] for key in FIELDS
            }
            print(name, "p95", report[name]["p95"])
        path = Path(output)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main(*sys.argv[1:])
