#!/usr/bin/env python3
"""Build the RLEval results page from the benchmark output.

    python3 site/build.py [results.json] [output directory]

Reads the JSON written by `rleval`, derives every claim on the page from it
(so the text cannot drift from the data) and writes a static site, by default
to site/dist/: index.html (template.html with the text filled in), style.css,
app.js, data.js (the data the charts need) and the self-hosted fonts. Upload
the folder as it is; it makes no requests to other servers.
"""

import html
import json
import re
import pathlib
import shutil
import sys

HERE = pathlib.Path(__file__).resolve().parent
SOLVED = 0.95  # final score that counts as reaching the reference (within 5%)
MAX_FRAMES = 500  # animation frames kept per episode


def compact(value, digits=4):
    """Round floats recursively to keep the embedded data small."""
    if isinstance(value, float):
        return float(f"{value:.{digits}g}")
    if isinstance(value, list):
        return [compact(v, digits) for v in value]
    if isinstance(value, dict):
        return {k: compact(v, digits) for k, v in value.items()}
    return value


def count_words(n):
    words = ["none", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"]
    return words[n] if n < len(words) else str(n)


def join(items):
    return items[0] if len(items) == 1 else ", ".join(items[:-1]) + " and " + items[-1]


def main():
    source = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else HERE / "results.json")
    target = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else HERE / "dist")
    d = json.loads(source.read_text())
    algos = d["algorithms"]
    worlds = [w["name"] for w in d["worlds"]]
    seeds = d["config"]["seeds"]
    A, W = range(len(algos)), range(len(worlds))
    iqm = [[d["final"][a]["perWorld"][w] for w in W] for a in A]  # [estimate, lo, hi]

    def inline(name):  # algorithm name in the middle of a sentence
        return name if name.isupper() or name == "PoWER" else name.lower()

    def task(w):
        return worlds[w].lower() if worlds[w] != "Acrobot" else "acrobot"

    # Overall ranking by pooled IQM.
    overall = sorted(A, key=lambda a: -d["final"][a]["iqm"][0])
    best = overall[0]
    # Tasks where another method is clearly better than the overall best:
    # its whole interval lies above the best method's interval.
    beaten = {w: [a for a in sorted(A, key=lambda a: -iqm[a][w][0])
                  if a != best and iqm[a][w][1] > iqm[best][w][2]] for w in W}
    exceptions = [w for w in W if beaten[w]]
    if exceptions:
        parts = [f"{join([inline(algos[a]) for a in beaten[w]])} beat{'s' if len(beaten[w]) == 1 else ''} "
                 f"it on the {task(w)}" for w in exceptions]
        headline = f"{algos[best]} does best overall, but {join(parts)}"
    else:
        headline = f"{algos[best]} does best overall and on every task"
    pooled = [f"{inline(algos[a])} {d['final'][a]['iqm'][0]:.2f}" for a in overall[1:]]
    lede = (f"Four classic policy-search methods on {count_words(len(worlds))} familiar control tasks, each tuned "
            f"the same way and run on {seeds} fresh seeds. Pooled over all tasks, {algos[best]} "
            f"scores {d['final'][best]['iqm'][0]:.2f} (95% CI {d['final'][best]['iqm'][1]:.2f} to "
            f"{d['final'][best]['iqm'][2]:.2f}), ahead of {join(pooled)}.")

    # The task where the best method's lead is largest opens the page.
    hero = max(W, key=lambda w: iqm[best][w][0] - max(iqm[a][w][0] for a in A if a != best))

    # Leader per task.
    leader = [max(A, key=lambda a: iqm[a][w][0]) for w in W]
    if len(set(leader)) == 1:
        final_title = f"{algos[best]} leads on every task"
        leaders = ""
    else:
        final_title = "No method leads on every task"
        groups = [f"{algos[a] if i == 0 else inline(algos[a])} on "
                  f"{join([task(w) for w in W if leader[w] == a])}"
                  for i, a in enumerate(sorted(set(leader), key=lambda a: -leader.count(a)))]
        leaders = f"Highest IQM: {join(groups)}. "

    # Learning speed: IQM of the area under the learning curve.
    eff = [e["iqm"][0] for e in d["efficiency"]]
    fastest = max(range(len(algos)), key=lambda a: eff[a])
    by_speed = sorted(range(len(algos)), key=lambda a: -eff[a])
    curves_title = (f"{algos[fastest]} learns fastest, "
                    f"{inline(algos[by_speed[-1]])} slowest")

    # Probability of improvement of the best method over its closest rival.
    pairs = {(p["x"], p["y"]): p["p"] for p in d["improvement"]}
    rival = min((a for a in range(len(algos)) if a != best),
                key=lambda a: pairs[(best, a)][0])
    p, lo, hi = pairs[(best, rival)]
    tied = lo <= 0.5 <= hi
    improvement_title = (
        f"Over all tasks, {algos[best]} and {inline(algos[rival])} are statistically tied"
        if tied else f"{algos[best]} beats {inline(algos[rival])} over all tasks")
    improvement_note = (
        f"A random {algos[best]} run beats a random {inline(algos[rival])} run on the same "
        f"task with probability {p:.2f} (95% CI {lo:.2f} to {hi:.2f})."
        + (" The interval includes 0.5, so over all tasks neither is clearly better." if tied else ""))

    # Hyperparameter sensitivity: variants within 0.05 of the best tuning score.
    robust = []
    for t in d["tuning"]["algorithms"]:
        top = max(t["scores"])
        robust.append(sum(s >= top - 0.05 for s in t["scores"]))
    most_robust = max(range(len(algos)), key=lambda a: robust[a])
    n_variants = len(d["tuning"]["algorithms"][0]["variants"])
    tuning_title = f"{algos[most_robust]} is the least sensitive to its settings"
    tuning_counts = ("Settings within 0.05 of the method's best: "
                     + join([f"{inline(algos[a]) if i else algos[a]} {robust[a]}"
                             for i, a in enumerate(sorted(A, key=lambda a: -robust[a]))])
                     + f" of {n_variants}. ")

    # Animation data, downsampled.
    episodes = []
    for e in d["episodes"]["worlds"]:
        longest = max(len(e["untrained"]), len(e["trained"]))
        stride = max(1, -(-longest // MAX_FRAMES))
        episodes.append({
            "algorithm": e["algorithm"],
            "stride": stride,
            "untrained": compact(e["untrained"][::stride] + [e["untrained"][-1]], 3),
            "trained": compact(e["trained"][::stride] + [e["trained"][-1]], 3),
            "lengths": [len(e["untrained"]), len(e["trained"])],
        })

    data = {
        "algorithms": algos,
        "worlds": compact(d["worlds"]),
        "config": d["config"],
        "tuning": compact(d["tuning"]),
        "final": compact(d["final"]),
        "efficiency": compact(d["efficiency"]),
        "curves": compact(d["curves"]),
        "profiles": compact(d["profiles"]),
        "improvement": compact(d["improvement"]),
        "episodes": episodes,
        "best": best,
        "hero": hero,
        "solvedThreshold": SOLVED,
    }
    text = {
        "__HEADLINE__": headline,
        "__LEDE__": lede,
        "__FINAL_LEADERS__": leaders,
        "__TASK_COUNT__": count_words(len(worlds)),
        "__CURVES_TITLE__": curves_title,
        "__FINAL_TITLE__": final_title,
        "__IMPROVEMENT_TITLE__": improvement_title,
        "__IMPROVEMENT_NOTE__": improvement_note,
        "__TUNING_TITLE__": tuning_title,
        "__TUNING_COUNTS__": tuning_counts,
        "__SEEDS__": str(seeds),
        "__TUNING_SEEDS__": str(d["tuning"]["seeds"]),
        "__UPDATES__": str(d["config"]["updates"]),
        "__EVAL_EPISODES__": str(d["config"]["evalEpisodes"]),
        "__BOOTSTRAP__": str(d["config"]["bootstrap"]),
        "__VARIANTS__": str(n_variants),
    }
    page = (HERE / "template.html").read_text()
    for key, value in text.items():
        page = page.replace(key, html.escape(value))
    missing = sorted(set(re.findall(r"__[A-Z_]+__", page)))
    if missing:
        sys.exit(f"Unfilled placeholders: {', '.join(missing)}")
    target.mkdir(parents=True, exist_ok=True)
    (target / "index.html").write_text(page)
    payload = json.dumps(data, separators=(",", ":"))
    (target / "data.js").write_text(f"window.RLEVAL_DATA = {payload};\n")
    for name in ("style.css", "app.js"):
        shutil.copyfile(HERE / name, target / name)
    shutil.copytree(HERE / "fonts", target / "fonts", dirs_exist_ok=True)
    size = sum(p.stat().st_size for p in target.rglob("*") if p.is_file())
    print(f"Wrote {target}/ ({size // 1024} KB)")


if __name__ == "__main__":
    main()
