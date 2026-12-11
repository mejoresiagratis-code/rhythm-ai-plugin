"""Sube a GitHub las etiquetas, hitos e issues de plan.py sin duplicar.

Uso: python -I crear.py owner/repo [--asignar usuario]
Necesita `gh` con sesión iniciada. Solo crea lo que falta (por nombre o título).
"""
import json, subprocess, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plan import LABELS, MILESTONES, ISSUES

def gh(*args, data=None):
    cmd = ["gh", "api", *args]
    if data is not None:
        cmd += ["--input", "-"]
    r = subprocess.run(cmd, input=json.dumps(data) if data is not None else None,
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"Error en {' '.join(args)}: {r.stderr or r.stdout}")
    return json.loads(r.stdout) if r.stdout.strip() else None

def all_pages(path):
    out, page = [], 1
    while True:
        sep = "&" if "?" in path else "?"
        items = gh(f"{path}{sep}per_page=100&page={page}")
        out += items
        if len(items) < 100:
            return out
        page += 1

repo = sys.argv[1]
assignee = sys.argv[sys.argv.index("--asignar") + 1] if "--asignar" in sys.argv else None

have = {l["name"] for l in all_pages(f"repos/{repo}/labels")}
for name, color, desc in LABELS:
    if name not in have:
        gh(f"repos/{repo}/labels", "-X", "POST", data={"name": name, "color": color, "description": desc})
        print("etiqueta", name)

ms = {m["title"]: m["number"] for m in all_pages(f"repos/{repo}/milestones?state=all")}
for title, desc, due in MILESTONES:
    if title not in ms:
        d = {"title": title, "description": desc}
        if due:
            d["due_on"] = due + "T23:59:59Z"
        ms[title] = gh(f"repos/{repo}/milestones", "-X", "POST", data=d)["number"]
        print("hito", title)

existing = {i["title"]: i["number"] for i in all_pages(f"repos/{repo}/issues?state=all") if "pull_request" not in i}
for milestone, title, labels, body in ISSUES:
    if title in existing:
        continue
    d = {"title": title, "body": body, "labels": labels, "milestone": ms[milestone]}
    if assignee:
        d["assignees"] = [assignee]
    n = gh(f"repos/{repo}/issues", "-X", "POST", data=d)["number"]
    existing[title] = n
    print(f"#{n}", title)
