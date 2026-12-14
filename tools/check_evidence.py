"""Offline checks on saved serial logs. Does not require emulator binaries."""
import csv
import re
from statistics import median
from verify import ROOT, SUITE, validate

DATA = ROOT / "evidence"
ARCH = ("riscv", "loongarch")


def require(ok, where):
    if not ok:
        raise ValueError(str(where))


def check_logs(arch):
    base = DATA / arch
    summary = (base / "summary.txt").read_text(encoding="utf8")
    audit = (DATA / "audit.txt").read_text(encoding="utf8")
    require(len(re.findall(r"^" + arch + r" .*\bPASS\b", summary, re.M)) == 18, base)
    digest = re.search(r"kernel/kernel (\w{64})", summary)[1]
    require(digest in audit.split(arch + "\n", 1)[1].split("PASS")[0], "kernel hash")
    counts = {"quick": 63, "full": 69, "quick3": 63, "full3": 69}
    for case in [*SUITE, *counts, "recover", "forphan", "dorphan", "logstress"]:
        path = base / (case + ".txt")
        text = path.read_text(encoding="utf8", errors="replace")
        require("panic:" not in text and "kerneltrap" not in text, path)
        if case != "recover":
            require("[port] restored" not in text, path)
        if case in counts:
            require(len(re.findall("^test ", text, re.M)) == counts[case], path)
            require("\nALL TESTS PASSED" in text and "FAILED" not in text, path)
        elif case in SUITE:
            rules = (ROOT / "tests" / case / "run.sh").read_text(encoding="utf8")
            sessions = text.split("xv6 kernel is booting")[1:]
            require(len(sessions) == (2 if case == "persist" else 1), path)
            for i, session in enumerate(sessions, 1):
                validate(session, rules.split("run_qemu_case.py")[i])
            if case == "smp":
                for name, n in [("keep", 4), ("full", 2), ("verify", 4)]:
                    require(text.count(f"bigfile: ok (1048576 bytes, {name})") == n, path)
                require("bigfile: write failed" not in text, path)
        elif case == "recover":
            require(text.count("DEEPCHECK PASS") == 3 and "DEEPCHECK FAIL" not in text, path)
            require("\nEXT2_LIVE\n" in text and "\nFAT_LIVE\n" in text, path)
            for role, n in [("volume", 3), ("drive", 6), ("line", 3)]:
                require(text.count("[port] restored " + role) == n, path)
                require(re.search(rf"^{role} pid=\d+ calls=\d+ resets={n} cancelled={n} ", text, re.M), path)
        else:
            before, sep, after = text.rpartition("--- host cut power / same disk ---")
            require(sep and "init: starting sh" in after, path)
            if case == "logstress":
                require(re.search(r"\nrecovering tail \d+ dst \d+", after) and "\nf5 " in after, path)
            else:
                require("wait for kill and reclaim" in before and "ireclaim: orphaned inode" in after, path)
    print(arch, "18/18 archived logs passed")


def report(name):
    with (DATA / name).open(encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))
    require(len(rows) == 20, name)
    for arch in ARCH:
        for fs in ("xv6_ms", "ext2_ms", "fat32_ms"):
            values = []
            for label in ("reference", "deep"):
                group = [r for r in rows if r["arch"] == arch and r["build"] == label]
                require(sorted(int(r["trial"]) for r in group) == list(range(1, 6)), name)
                values.append(median(float(r[fs]) for r in group))
            old, new = values
            print(name, arch, fs, f"{old:.2f} -> {new:.2f} ({100*(new/old-1):+.1f}%)")


if __name__ == "__main__":
    for arch in ARCH:
        check_logs(arch)
    for table in ("timings.csv", "timings-serial.csv"):
        report(table)
