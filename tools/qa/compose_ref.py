#!/usr/bin/env python3
"""Regla de `compose` en Python (docs/2.0/motor.md 6.2 bis): la misma que usará el .pyscript del piano roll.

Uso de la prueba A9:  python3 -I tools/qa/compose_ref.py casos.json
casos.json lo escribe `RhythmAITests --compose-dump casos.json 1000 SEMILLA`; este script recalcula
cada caso y exige las mismas notas que dio C++.
"""
import json, sys


def compose(cur, new, op):
    """cur/new: dict con ppq, bars, notes=[[tick, length, pitch, velocity], ...]. Devuelve (notes, bars)."""
    B = cur["ppq"] * op.get("beats", 4)
    inc = [list(n) for n in new["notes"]]
    if new["ppq"] != cur["ppq"]:
        for n in inc:
            n[0] = (n[0] * cur["ppq"] * 2 + new["ppq"]) // (2 * new["ppq"])
            n[1] = max(1, (n[1] * cur["ppq"] * 2 + new["ppq"]) // (2 * new["ppq"]))
    ceil = lambda a, b: -(-a // b)
    fin = max([n[0] + n[1] for n in cur["notes"]], default=0)
    shift = lambda v, by: [[n[0] + by, n[1], n[2], n[3]] for n in v]
    mode = op["mode"]
    if mode == "replace":
        notes, bars = inc, new["bars"]
    elif mode == "after":
        unit = B * max(1, op.get("phrase", 4)) if op.get("toPhrase") else B
        L = ceil(fin, unit) * unit
        notes, bars = [list(n) for n in cur["notes"]] + shift(inc, L), L // B + new["bars"]
    elif mode == "before":
        L = new["bars"] * B
        notes = inc + shift(cur["notes"], L)
        bars = new["bars"] + max(cur["bars"], ceil(fin, B))
    else:  # at
        o = (max(1, op["bar"]) - 1) * B
        span = new["bars"] * B
        keep = []
        for t, d, p, v in cur["notes"]:
            if op.get("replaceSpan"):
                if o <= t < o + span:
                    continue
                if t < o and t + d > o:
                    d = o - t
            keep.append([t, d, p, v])
        notes, bars = keep + shift(inc, o), max(cur["bars"], o // B + new["bars"])
    notes.sort(key=lambda n: (n[0], n[2], n[1], n[3]))
    return notes, bars


def main(path):
    cases = json.load(open(path))
    bad = 0
    for i, c in enumerate(cases):
        notes, bars = compose(c["current"], c["incoming"], c["op"])
        if notes != c["result"]["notes"] or bars != c["result"]["bars"]:
            bad += 1
            if bad <= 5:
                print("DIFERENTE en el caso", i, c["op"], file=sys.stderr)
    print(f"A9: {len(cases)} casos, {bad} distintos")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
