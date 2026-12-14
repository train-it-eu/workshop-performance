#!/usr/bin/env python3
"""Runs the entries of manifest.json and writes their raw output into a results directory.

Called by run_all.sh, which records the machine and builds first; see README.md.
Every command's outcome goes to <results>/status.jsonl: ok, failed, timeout or skipped (with why).
"""
import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time
from pathlib import Path


def is_release(cxx):
    """False for a trunk snapshot, e.g. Ubuntu 26.04's g++-16, "16.0.1 20260322 (experimental)"."""
    try:
        first = subprocess.run([cxx, "--version"], capture_output=True, text=True).stdout.splitlines()[0]
    except (OSError, IndexError):
        return False
    return not re.search(r"experimental|prerelease|trunk|git", first, re.I)


def newest_compiler(prefix):
    """The newest released `<prefix>N` on the PATH: Train IT always measures on the newest compiler
    releases, never on a trunk snapshot."""
    found = set()
    for d in os.environ.get("PATH", "").split(os.pathsep):
        try:
            names = os.listdir(d)
        except OSError:
            continue
        for n in names:
            m = re.fullmatch(re.escape(prefix) + r"(\d+)", n)
            if m and os.access(os.path.join(d, n), os.X_OK):
                found.add(int(m.group(1)))
    for v in sorted(found, reverse=True):
        if is_release(f"{prefix}{v}"):
            return f"{prefix}{v}"
    return prefix.rstrip("-")

HERE = Path(__file__).resolve().parent
SRC = HERE.parent

# A need applies to a command only when the command uses the tool. A manifest entry lists the
# needs of all its commands, and one missing tool must not skip the commands that do not use it.
NEED_KEYWORDS = {
    "perf": r"\bperf\b",
    "counters": r"\bperf\b",
    "c2c": r"\bc2c\b",
    "strace": r"\bstrace\b",
    "heaptrack": r"\bheaptrack",
    "valgrind": r"\bvalgrind\b|callgrind",
    "flamegraph": r"\{flamegraph\}",
    "jemalloc": r"jemalloc",
    "llvm-profdata": r"cxx_clang|clang",
    "gbench-compare": r"GBENCH_COMPARE|compare\.py",
    "numa2": r"numactl",
    "tbb": r"tbb|par_",
    "root": r"\{sudo\}|\bsudo\b",
    "isolated": r".",
    "smt": r"thread_siblings",
}


def sh(cmd):
    try:
        return subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=60)
    except subprocess.TimeoutExpired:
        return None


def ok(cmd):
    r = sh(cmd)
    return r is not None and r.returncode == 0


def find_flamegraph(given):
    for d in [given, os.environ.get("FLAMEGRAPH_DIR"), str(Path.home() / "FlameGraph"),
              "/opt/FlameGraph", "/usr/share/flamegraph", "/usr/bin"]:
        if d and Path(d, "stackcollapse-perf.pl").exists() and Path(d, "flamegraph.pl").exists():
            return d
    w = shutil.which("stackcollapse-perf.pl")
    return str(Path(w).parent) if w else None


def detect_capabilities(args, cores):
    """What this machine can do: need -> None if available, else the reason it is not."""
    cap = {}
    is_root = os.geteuid() == 0
    sudo_ok = is_root or ok("sudo -n true")
    if args.skip_root:
        cap["root"] = "--skip-root given"
    else:
        cap["root"] = None if sudo_ok else "not root and sudo needs a password (run 'sudo -v' first)"
    perf = ok("perf --version")
    cap["perf"] = None if perf else "perf not installed (linux-tools-$(uname -r))"
    if perf:
        r = sh("perf stat -x, -e instructions,cycles true 2>&1")
        out = r.stdout if r else ""
        # A hybrid CPU reports one line per core type (cpu_core/, cpu_atom/, cpu_lowpower/), and the types the
        # process did not run on say "<not counted>": the counters work if any line of each event has a count.
        counted = {ev for ev in ("instructions", "cycles")
                   if re.search(rf"^\d+,[^,]*,[^,\n]*\b{ev}\b", out, re.M)}
        if r is None or r.returncode != 0 or counted != {"instructions", "cycles"}:
            cap["counters"] = "no hardware counters (perf stat -e instructions fails: virtual machine, or perf_event_paranoid)"
        else:
            cap["counters"] = None
    else:
        cap["counters"] = "perf not installed"
    if cap["counters"] is None:
        r = sh("perf list 2>/dev/null")
        cap["c2c"] = None if r and re.search(r"mem-loads|mem_load|ldlat", r.stdout) else \
            "the CPU or kernel exposes no memory-load sampling events for perf c2c"
    else:
        cap["c2c"] = cap["counters"]
    for tool in ["strace", "heaptrack", "valgrind"]:
        cap[tool] = None if shutil.which(tool) else f"{tool} not installed"
    fg = find_flamegraph(args.flamegraph)
    cap["flamegraph"] = None if fg else "FlameGraph scripts not found (set FLAMEGRAPH_DIR or --flamegraph)"
    r = sh("ldconfig -p")
    libs = r.stdout if r else ""
    cap["jemalloc"] = None if "libjemalloc.so.2" in libs else "libjemalloc2 not installed"
    cap["tbb"] = None if "libtbb" in libs else "libtbb not installed (and no program uses std::execution::par yet)"
    clang_ver = re.search(r"(\d+)$", args.cxx_clang or "")
    prof = f"llvm-profdata-{clang_ver.group(1)}" if clang_ver else "llvm-profdata"
    cap["llvm-profdata"] = None if shutil.which(prof) else f"{prof} not installed"
    gbc = os.environ.get("GBENCH_COMPARE")
    if not gbc or not Path(gbc).exists():
        cap["gbench-compare"] = "GBENCH_COMPARE does not point at Google Benchmark's tools/compare.py"
    elif not ok("python3 -c 'import scipy'"):
        cap["gbench-compare"] = "python3-scipy not installed"
    else:
        cap["gbench-compare"] = None
    nodes = list(Path("/sys/devices/system/node").glob("node[0-9]*"))
    if len(nodes) < 2:
        cap["numa2"] = f"{len(nodes)} NUMA node(s): needs a two-socket machine"
    elif not shutil.which("numactl"):
        cap["numa2"] = "numactl not installed"
    else:
        cap["numa2"] = None
    iso = Path("/sys/devices/system/cpu/isolated").read_text().strip() if Path("/sys/devices/system/cpu/isolated").exists() else ""
    iso_set = set(parse_cpu_list(iso))
    if not iso_set:
        cap["isolated"] = "no isolated cores (isolcpus= / nohz_full= on the kernel command line)"
    elif not set(cores[:1]) <= iso_set:
        cap["isolated"] = f"core {cores[0]} is not among the isolated cores {iso}"
    else:
        cap["isolated"] = None
    smt = Path("/sys/devices/system/cpu/smt/active")
    cap["smt"] = None if smt.exists() and smt.read_text().strip() == "1" else "SMT is off or absent: no sibling thread to load"
    return cap, fg


def parse_cpu_list(s):
    out = []
    for part in s.replace(" ", "").split(","):
        if not part:
            continue
        if "-" in part:
            a, b = part.split("-")
            out += list(range(int(a), int(b) + 1))
        else:
            out.append(int(part))
    return out


def substitute(text, ph):
    return re.sub(r"\{([a-z_]+[0-9]*)\}", lambda m: ph.get(m.group(1), m.group(0)), text)


def command_needs(entry, c):
    if "needs" in c:
        return c["needs"]
    text = c.get("cmd", "")
    return [n for n in entry.get("needs", []) if re.search(NEED_KEYWORDS.get(n, "."), text)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--manifest", default=str(HERE / "manifest.json"))
    ap.add_argument("--results", required=True)
    ap.add_argument("--build-root", default=str(HERE / "build"))
    ap.add_argument("--cores", required=True, help="taskset list of the cores to pin to, first one for single-core entries")
    ap.add_argument("--only", help="regex on entry ids")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--skip-root", action="store_true")
    ap.add_argument("--flamegraph")
    ap.add_argument("--cxx-gcc", default=os.environ.get("CXX_GCC") or newest_compiler("g++-"))
    ap.add_argument("--cxx-clang", default=os.environ.get("CXX_CLANG") or newest_compiler("clang++-"))
    ap.add_argument("--compilers", default="gcc,clang")
    ap.add_argument("--dry-run", action="store_true", help="print the commands, run nothing")
    ap.add_argument("--estimate", action="store_true",
                    help="estimate a full run from --benchmark_list_tests (needs the builds)")
    args = ap.parse_args()

    manifest = json.loads(Path(args.manifest).read_text())
    entries = manifest["entries"]
    if args.only:
        entries = [e for e in entries if re.search(args.only, e["id"])]
    cores = parse_cpu_list(args.cores)
    out = Path(args.results).resolve()
    out.mkdir(parents=True, exist_ok=True)
    compilers = set(args.compilers.split(","))
    cap, fg = detect_capabilities(args, cores)
    (out / "capabilities.json").write_text(json.dumps(cap, indent=1) + "\n")
    print("capabilities:", ", ".join(f"{k}={'yes' if v is None else 'no'}" for k, v in sorted(cap.items())))

    if args.estimate:
        return estimate(entries, args, cores)

    status_path = out / "status.jsonl"
    status = open(os.devnull if args.dry_run else status_path, "a")
    cache = {}  # identical command already run in this session -> its output file
    cache_entry = {}  # ... and the entry that ran it
    is_root = os.geteuid() == 0
    t_all = time.time()
    for n, e in enumerate(entries, 1):
        print(f"[{n}/{len(entries)}] {e['id']}", flush=True)
        reps = e.get("repetitions", 5)
        if args.quick:
            reps = min(reps, 2)
        ncores = e.get("cores", 1)
        if ncores > len(cores):
            for c in e.get("commands", []):
                rec(status, e, c, "skipped", f"needs {ncores} cores, --cores gives {len(cores)}")
            continue
        mine = cores[:ncores]
        ph = {
            "src": str(SRC), "out": str(out), "id": e["id"], "reps": str(reps),
            "core": str(mine[0]), "cores": ",".join(map(str, mine)),
            "sudo": "" if is_root else "sudo -n", "cxx_gcc": args.cxx_gcc, "cxx_clang": args.cxx_clang,
            "flamegraph": fg or "/nonexistent-FlameGraph",
        }
        ph.update({f"core{i}": str(c) for i, c in enumerate(mine)})
        if not e.get("commands"):
            rec(status, e, {"name": "-"}, "skipped", e.get("vague") or "no command: manual entry")
            continue
        for c in e["commands"]:
            if c.get("compiler") and c["compiler"] not in compilers:
                rec(status, e, c, "skipped", f"compiler {c['compiler']} not selected")
                continue
            missing = [f"{nd}: {cap.get(nd, 'unknown need')}" for nd in command_needs(e, c) if cap.get(nd, "unknown need")]
            if missing:
                rec(status, e, c, "skipped", "; ".join(missing))
                continue
            p = dict(ph, name=c["name"], bin=str(Path(args.build_root) / c.get("compiler", "gcc")))
            cmd = c.get("quick_cmd") if args.quick and c.get("quick_cmd") else c["cmd"]
            cmd = substitute(cmd, p)
            gbench = c.get("format") == "gbench"
            stem = out / f"{e['id']}.{c['name']}"
            if gbench:
                cmd += f" --benchmark_repetitions={reps} --benchmark_out={stem}.json --benchmark_out_format=json"
                if args.quick:
                    cmd += " --benchmark_min_time=0.05s"
                runs = 1
            else:
                runs = c.get("runs") or reps
                if args.quick:
                    runs = 1
            pin = c.get("pin", True)
            argv = (["taskset", "-c", p["cores"]] if pin else []) + ["bash", "-c", cmd]
            timeout = c.get("timeout", 120 if args.quick else 1800)
            if args.dry_run:
                print("   ", shlex.join(argv) if pin else cmd)
                continue
            key = (cmd.replace(str(stem), "@"), pin, p["cores"], runs)
            if key in cache and cache_entry.get(key) == e["id"]:
                del cache[key]  # the same command twice in one entry is meant to run twice
            if key in cache and gbench:
                src_stem = cache[key]
                for ext in (".json", ".log"):
                    if Path(str(src_stem) + ext).exists():
                        shutil.copy(str(src_stem) + ext, str(stem) + ext)
                rec(status, e, c, "ok", f"same command as {src_stem.name}, output copied", 0, cmd=cmd)
                continue
            if key in cache and not gbench:
                shutil.copy(str(cache[key]) + ".txt", str(stem) + ".txt")
                rec(status, e, c, "ok", f"same command as {cache[key].name}, output copied", 0, cmd=cmd)
                continue
            t0 = time.time()
            result, why, rc = "ok", "", 0
            with open(f"{stem}.{'log' if gbench else 'txt'}", "w") as f:
                f.write(f"### cmd: {cmd}\n")
                for r in range(runs):
                    f.write(f"### run {r + 1}\n")
                    f.flush()
                    try:
                        cp = subprocess.run(argv, stdout=f, stderr=subprocess.STDOUT, timeout=timeout, cwd=out)
                        rc = cp.returncode
                        if rc != 0:
                            result, why = "failed", f"exit code {rc}"
                            break
                    except subprocess.TimeoutExpired:
                        result, why = "timeout", f"no result after {timeout} s"
                        break
            if result == "ok":
                cache[key] = stem
                cache_entry[key] = e["id"]
            rec(status, e, c, result, why, time.time() - t0, rc=rc, cmd=cmd,
                quick_subset=bool(args.quick and c.get("quick_cmd")))
            print(f"    {c['name']}: {result} {why} ({time.time() - t0:.1f} s)", flush=True)
    print(f"done in {time.time() - t_all:.0f} s; status in {status_path}")


def rec(f, e, c, status, why, seconds=0.0, rc=None, cmd=None, quick_subset=False):
    f.write(json.dumps({"id": e["id"], "name": c.get("name"), "status": status, "why": why,
                        "seconds": round(seconds, 2), "rc": rc, "cmd": cmd,
                        "quick_subset": quick_subset}) + "\n")
    f.flush()
    if status == "skipped":
        print(f"    {c.get('name')}: skipped: {why}")


def estimate(entries, args, cores):
    """Seconds of a full run: Google Benchmark runs each benchmark for about 0.5 s (min_time) per
    repetition plus setup; programs are timed by a quick run of this harness, when one exists."""
    total, unknown, done = 0.0, [], {}
    for e in entries:
        reps = e.get("repetitions", 5)
        for c in e.get("commands", []):
            if c.get("format") != "gbench":
                unknown.append(f"{e['id']}.{c['name']}")
                continue
            cmd = substitute(c["cmd"], {"bin": str(Path(args.build_root) / c.get("compiler", "gcc")),
                                        "src": str(SRC), "core": str(cores[0]), "cores": str(cores[0]),
                                        "out": "/tmp", "id": e["id"], "name": c["name"], "sudo": "",
                                        "core0": str(cores[0]), "core1": str(cores[-1])})
            if cmd in done:
                continue
            r = sh(cmd + " --benchmark_list_tests=true 2>/dev/null")
            n = len(r.stdout.split()) if r and r.returncode == 0 else 0
            done[cmd] = n
            total += n * reps * 0.7
    print(f"Google Benchmark commands: {len(done)} distinct, {sum(done.values())} benchmarks, about {total / 60:.0f} min")
    print(f"program/script commands (time them with a --quick run x runs): {len(unknown)}")


if __name__ == "__main__":
    sys.exit(main())
