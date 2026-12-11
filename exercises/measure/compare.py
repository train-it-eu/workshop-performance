#!/usr/bin/env python3
"""Puts the numbers on the slides next to the numbers of a run of run_all.sh.

   compare.py <results dir> [--threshold 0.15] [--only <regex>] [--changed] [--json <file>]

Per chapter and slide: the slide's value, the new one, new/slide, and a flag where they differ by
more than the threshold. Then what was not measured, and why. See README.md for the manifest format.
"""
import argparse
import json
import re
import statistics
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
TIME = {"ns": 1e-9, "us": 1e-6, "µs": 1e-6, "ms": 1e-3, "s": 1.0}
GB_AGGREGATES = {"median", "mean", "stddev", "cv", "BigO", "RMS"}


def num(text):
    try:
        return float(str(text).replace(",", "").replace(" ", "").replace(" ", ""))
    except ValueError:
        return None


def pick(values, how):
    values = [v for v in values if v is not None]
    if not values:
        return None
    how = how or "median"
    if how == "min":
        return min(values)
    if how == "max":
        return max(values)
    if how == "mean":
        return statistics.fmean(values)
    if how == "first":
        return values[0]
    if how == "last":
        return values[-1]
    if how == "stddev":
        return statistics.stdev(values) if len(values) > 1 else None
    if how == "cv":
        return statistics.stdev(values) / statistics.fmean(values) if len(values) > 1 else None
    return statistics.median(values)


class Results:
    def __init__(self, d):
        self.dir = Path(d)
        self.gb, self.txt = {}, {}

    def gbench(self, stem):
        if stem not in self.gb:
            p = self.dir / f"{stem}.json"
            try:
                self.gb[stem] = json.loads(p.read_text())["benchmarks"] if p.exists() else None
            except (json.JSONDecodeError, KeyError):
                self.gb[stem] = None
        return self.gb[stem]

    def text(self, stem):
        if stem not in self.txt:
            p = self.dir / f"{stem}.txt"
            if not p.exists():
                self.txt[stem] = None
            else:
                parts = re.split(r"(?m)^### run \d+\n", p.read_text(errors="replace"))
                self.txt[stem] = parts[1:] if len(parts) > 1 else parts
        return self.txt[stem]


def field_of(row, field):
    """The field of a Google Benchmark row, and the time unit it is in (None if not a time)."""
    field = field or "real_time"
    if field in ("real_time", "cpu_time"):
        return row.get(field), row.get("time_unit", "ns")
    if field == "ns_per_item":
        ips = row.get("items_per_second")
        return (1e9 / ips if ips else None), "ns"
    return row.get(field), None


def gbench_value(rows, v):
    """(value, unit of that value or None, problem)"""
    rx = re.compile(v["bench"])
    agg = v.get("aggregate") or "median"
    mine = [r for r in rows if rx.search(r.get("run_name", r.get("name", "")))]
    if not mine:
        return None, None, f"no benchmark matches {v['bench']}"
    names = sorted({r.get("run_name") for r in mine})
    problem = f"{len(names)} benchmarks match {v['bench']}, used {names[0]}" if len(names) > 1 else None
    mine = [r for r in mine if r.get("run_name") == names[0]]
    if agg in GB_AGGREGATES:
        row = next((r for r in mine if r.get("run_type") == "aggregate" and r.get("aggregate_name") == agg), None)
        if row is not None:
            val, unit = field_of(row, v.get("field"))
            if agg == "cv":
                unit = None  # a fraction, whatever the field
            return val, unit, problem
        if agg in ("BigO", "RMS"):
            return None, None, f"no {agg} row for {names[0]}"
    its = [r for r in mine if r.get("run_type", "iteration") == "iteration"]
    if not its:
        return None, None, f"no iteration rows for {names[0]}"
    pairs = [field_of(r, v.get("field")) for r in its]
    val = pick([p[0] for p in pairs], agg)
    return val, (None if agg == "cv" else pairs[0][1]), problem


def text_value(runs, v):
    rx = re.compile(v["regex"], re.MULTILINE)
    idx = v.get("match", 0)
    found = []
    for out in runs:
        m = rx.findall(out)
        if m:
            try:
                g = m[idx]
            except IndexError:
                continue
            g = g if isinstance(g, str) else g[0]
            found.append(num(g) if num(g) is not None else g.strip())
    if not found:
        return None, f"regex found nothing: {v['regex']}"
    words = [f for f in found if isinstance(f, str)]
    if words:  # a word, such as true/false: the runs have to agree
        return (words[0] if len(set(words)) == 1 else "/".join(sorted(set(words)))), None
    return pick(found, v.get("aggregate") or "median"), None


def convert(val, unit_from, unit_to):
    if val is None or unit_from is None or unit_from == unit_to:
        return val
    if unit_from in TIME and unit_to in TIME:
        return val * TIME[unit_from] / TIME[unit_to]
    return val


def evaluate(entry, res):
    """label -> (new value or None, note)"""
    out = {}
    values = entry.get("values")
    if not isinstance(values, list):
        return out
    pending = []
    for v in values:
        if "ratio" in v:
            pending.append(v)
            continue
        if not v.get("bench") and not v.get("regex"):
            out[v["label"]] = (None, "no source in the manifest: read by hand")
            continue
        stem = f"{entry['id']}.{v.get('command')}"
        val, why, unit = None, None, None
        if v.get("bench"):
            rows = res.gbench(stem)
            if rows is None:
                out[v["label"]] = (None, "no result")
                continue
            val, unit, why = gbench_value(rows, v)
        else:
            runs = res.text(stem)
            if runs is None:
                out[v["label"]] = (None, "no result")
                continue
            val, why = text_value(runs, v)
        unit = v.get("measured_unit", unit)
        val = convert(val, unit, v.get("unit"))
        if isinstance(val, (int, float)):
            val *= v.get("scale", 1)
            val /= v.get("per", 1)
        out[v["label"]] = (val, why)
    for v in pending:
        a, b = (out.get(x, (None, None))[0] for x in v["ratio"])
        if not isinstance(a, (int, float)) or not isinstance(b, (int, float)) or b == 0:
            out[v["label"]] = (None, "a value of the ratio is missing")
        else:
            out[v["label"]] = (a / b * v.get("scale", 1), None)
    return out


def fmt(x):
    if x is None:
        return "-"
    if isinstance(x, str):
        return x if len(x) <= 24 else x[:21] + "..."
    if isinstance(x, bool):
        return str(x)
    a = abs(x)
    if a == 0:
        return "0"
    if a >= 1e6:
        return f"{x:.3g}"
    if a >= 100:
        return f"{x:.0f}"
    if a >= 10:
        return f"{x:.1f}"
    if a >= 1:
        return f"{x:.2f}"
    return f"{x:.3g}"


def relocate(entry, deck):
    """The note's current line in the slides, which moves as they are edited."""
    p = Path(deck) / entry["file"]
    if not p.exists():
        return None
    lines = p.read_text().split("\n")
    i = entry["line"] - 1
    if 0 <= i < len(lines) and lines[i].strip() == entry["note"]:
        return entry["line"]
    hits = [n + 1 for n, l in enumerate(lines) if l.strip() == entry["note"]]
    return min(hits, key=lambda n: abs(n - entry["line"])) if hits else 0


def check_notes(manifest, deck):
    """The manifest is written against one state of the slides; this says where they have moved on."""
    known = {}
    ignored = set(manifest.get("ignored_notes", []))
    for e in manifest["entries"]:
        known.setdefault(e["file"], set()).add(e["note"])
    moved = changed = new = 0
    for e in manifest["entries"]:
        line = relocate(e, deck)
        if line == 0:
            changed += 1
            print(f"  changed or removed  {e['file']}:{e['line']}  [{e['id']}]  {e['note'][:90]}")
        elif line != e["line"]:
            moved += 1
    for f in sorted(Path(deck).glob("0[1-8]*/slides.md")):
        rel = f"{f.parent.name}/slides.md"
        for n, l in enumerate(f.read_text().split("\n"), 1):
            l = l.strip()
            if (l.startswith("- Measured:") or "TODO" in l) and l not in known.get(rel, set()) and l not in ignored:
                new += 1
                print(f"  not in the manifest {rel}:{n}  {l[:90]}")
    stale = 0
    for e in manifest["entries"]:
        missing = stale_values(e, deck)
        if missing:
            stale += 1
            print(f"  values not on the slide {e['file']}:{e['line']}  [{e['id']}]  {', '.join(missing[:6])}"
                  + (f" (+{len(missing) - 6})" if len(missing) > 6 else ""))
    print(f"{moved} notes moved (found again by their text), {changed} changed or removed, {new} not in the manifest,"
          f" {stale} entries with slide values no longer found verbatim (re-measured on the slide, or the"
          f" manifest converted the unit: check)")
    return 1 if changed or new else 0


def number_forms(x):
    """The ways a number may be written on a slide."""
    forms = {f"{x:g}", f"{x}", f"{x:.1f}", f"{x:.2f}", f"{x:.3f}"}
    if float(x).is_integer():
        i = int(x)
        forms |= {str(i), f"{i:,}", f"{i:,}".replace(",", " "), f"{i:,}".replace(",", "\u202f")}
    return {f for f in forms if f not in ("0.0", "0.00")}


def stale_values(entry, deck):
    """Numeric slide values of an entry that no longer appear on its slide (or its SVG)."""
    values = entry.get("values")
    if not isinstance(values, list):
        return []
    p = Path(deck) / entry["file"]
    if not p.exists():
        return []
    lines = p.read_text().split("\n")
    line = relocate(entry, deck) or entry["line"]
    start = max((i for i in range(min(line, len(lines))) if lines[i] == "---"), default=0)
    end = next((i for i in range(line, len(lines)) if lines[i] == "---"), len(lines))
    text = "\n".join(lines[start:end])
    missing = []
    for v in values:
        x = v.get("slide")
        if not isinstance(x, (int, float)) or isinstance(x, bool) or v.get("where") in ("helper", "new") or "ratio" in v:
            continue
        hay = text
        where = v.get("where", "")
        if where.startswith("svg:"):
            svg = p.parent / where[4:]
            hay = svg.read_text(errors="replace") if svg.exists() else ""
        forms = set().union(*(number_forms(x * k) for k in (1, 1e-3, 1e-6, 1e-9, 1e3)))
        if v.get("slide_text"):
            forms.add(str(v["slide_text"]))
        if not any(re.search(r"(?<![\d.])" + re.escape(f) + r"(?![\d])", hay) for f in forms):
            missing.append(f"{v['label'][:30]}={x:g}")
    return missing


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results", nargs="?")
    ap.add_argument("--manifest", default=str(HERE / "manifest.json"))
    ap.add_argument("--threshold", type=float, default=0.15, help="flag |new/slide - 1| above this (default 0.15)")
    ap.add_argument("--only", help="regex on entry ids")
    ap.add_argument("--changed", action="store_true", help="print only flagged values")
    ap.add_argument("--deck", help="the deck directory, to locate notes that moved (default: from the manifest)")
    ap.add_argument("--json", help="also write every comparison to this file")
    ap.add_argument("--check-notes", action="store_true",
                    help="only compare the manifest with the slides: notes moved, changed, removed or new")
    args = ap.parse_args()

    manifest = json.loads(Path(args.manifest).read_text())
    deck = args.deck or manifest.get("deck", "")
    if args.check_notes:
        return check_notes(manifest, deck)
    if not args.results:
        ap.error("a results directory is required")
    res = Results(args.results)
    status = {}
    sp = Path(args.results) / "status.jsonl"
    if sp.exists():
        for line in sp.read_text().splitlines():
            s = json.loads(line)
            status[(s["id"], s["name"])] = s  # the last run of a command wins
    machine = Path(args.results) / "machine.txt"
    if machine.exists():
        head = machine.read_text().split("\n")
        model = next((l for l in head if l.strip().startswith("Model name")), "")
        print(f"results: {args.results}  ({model.split(':', 1)[-1].strip()})")
    print(f"threshold: {args.threshold:.0%}   ratio = new / slide   ! = beyond the threshold   ? = cannot compare\n")

    rows_json, flagged, compared, unmeasured = [], 0, 0, 0
    chapter = None
    for e in manifest["entries"]:
        if args.only and not re.search(args.only, e["id"]):
            continue
        cmds = [status.get((e["id"], c["name"])) for c in e.get("commands", [])]
        ran = any(s and s["status"] == "ok" for s in cmds)
        if not any(cmds):
            continue  # not part of this run (--only)
        vals = evaluate(e, res) if ran else {}
        lines = []
        for v in e["values"] if isinstance(e.get("values"), list) else []:
            if v.get("slide") is None and v.get("where") == "helper":
                continue
            new, why = vals.get(v["label"], (None, "not run"))
            st = status.get((e["id"], v.get("command")))
            if new is None and st and st["status"] != "ok":
                why = f"{st['status']}: {st['why']}"
            elif new is None and st and st.get("quick_subset"):
                why = "not in the --quick subset"
            old = v.get("slide")
            oldn = old if isinstance(old, (int, float)) and not isinstance(old, bool) else None
            newn = new if isinstance(new, (int, float)) else None
            ratio = newn / oldn if (newn is not None and oldn) else None
            flag = " "
            if ratio is not None:
                compared += 1
                if abs(ratio - 1) > args.threshold:
                    flag, flagged = "!", flagged + 1
            elif oldn == 0 and newn is not None:
                compared += 1
                if newn != 0:
                    flag, flagged = "!", flagged + 1
            elif isinstance(new, str) and isinstance(old, str) and old.lower() in ("true", "false"):
                compared += 1
                if new.lower() != old.lower():
                    flag, flagged = "!", flagged + 1
            else:
                flag = "?"
                if new is None:
                    unmeasured += 1
            rows_json.append(dict(id=e["id"], label=v["label"], slide=old, new=new, unit=v.get("unit"),
                                  ratio=ratio, flag=flag.strip(), why=why, where=v.get("where")))
            if args.changed and flag != "!":
                continue
            lines.append(f"  {flag} {v['label'][:46]:<46} {fmt(old):>12} {fmt(new):>12} {v.get('unit', ''):<6}"
                         f" {('x' + fmt(ratio)) if ratio is not None else '':>7}"
                         f"{'   ' + why if why and new is None else ''}")
        if e.get("values") == "unparsed" and ran:
            outs = [f"{e['id']}.{c['name']}.*" for c in e.get("commands", [])]
            lines.append(f"  ? values not parsed: read {', '.join(outs)}")
        if not lines:
            continue
        if e["chapter"] != chapter:
            chapter = e["chapter"]
            print(f"=== Chapter {chapter:02d} " + "=" * 80)
        line = relocate(e, deck) if deck else None
        where = f"{e['file']}:{line if line else e['line']}" + (" (note moved or removed)" if line == 0 else "")
        print(f"\n{e['slide_title']}   [{e['id']}]   {where}")
        if e.get("vague"):
            print(f"  ({e['vague']})")
        print(f"    {'value':<46} {'slide':>12} {'new':>12} {'unit':<6} {'ratio':>7}")
        print("\n".join(lines))

    print(f"\n{compared} values compared, {flagged} beyond {args.threshold:.0%}, {unmeasured} without a new value")
    print("\n=== Not measured " + "=" * 80)
    for (eid, name), s in status.items():
        if s["status"] != "ok" and not (args.only and not re.search(args.only, eid)):
            print(f"  {s['status']:<8} {eid}.{name}: {s['why']}")
    if args.json:
        Path(args.json).write_text(json.dumps(rows_json, indent=1, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    sys.exit(main())
