#!/usr/bin/env python3
"""Show how far iocod is from retail Call of Duty: United Offensive multiplayer.

    python misc/scoreboard.py --data D:/Games/CoD --out scoreboard.md

--data is your own game folder (main/ and uo/). It is only read. See docs/scoreboard.md.
"""

import argparse
import collections
import concurrent.futures
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

sys.dont_write_bytecode = True
import load_test  # noqa: E402  (same folder)

ROOT = Path(__file__).resolve().parent.parent

# Stock pack names. Anything else in the game folder is a mod or custom map and is left out.
STOCK_PAKS = {
    "main": r"(pak[0-9a-z]|localized_[a-z]+_pak\d+)\.pk3",
    "uo": r"(pakuo\d\d|uomappack\d\d|localized_[a-z]+_pakuo\d\d)\.pk3",
}
PLANNED = {"multiplayer maps": 35, "gametypes": 9, "multiplayer vehicles": 9}
RETAIL_AREAS = ["movement speeds and jump height", "weapon timings", "damage", "round timings",
                "vehicle handling", "side-by-side screenshots and sound"]
KEYWORDS = {"if", "else", "while", "for", "switch", "case", "return", "break", "continue", "wait",
            "waittill", "waittillmatch", "waittillframeend", "notify", "endon", "thread", "default"}


# ---- game data -----------------------------------------------------------------------------

def child(folder, name):
    """folder/name, whatever the case of name on disk."""
    for entry in folder.iterdir():
        if entry.name.lower() == name.lower():
            return entry
    return None


def stock_paks(data, game):
    """(stock pack files in load order, names of the ignored ones)."""
    folder = child(data, game)
    if folder is None:
        sys.exit(f"scoreboard: no {game}/ in {data}")
    paks = sorted((p for p in folder.iterdir() if p.suffix.lower() == ".pk3"),
                  key=lambda p: p.name.lower())
    stock = [p for p in paks if re.fullmatch(STOCK_PAKS[game], p.name, re.I)]
    if not stock:
        sys.exit(f"scoreboard: no stock pk3 files in {folder}")
    return stock, [p.name for p in paks if p not in stock]


class Files:
    """The files the engine would see: later packs override earlier ones."""

    def __init__(self, paks):
        self.zips = [zipfile.ZipFile(p) for p in paks]
        self.index = {}
        for archive in self.zips:
            for info in archive.infolist():
                if not info.is_dir():
                    self.index[info.filename.lower().replace("\\", "/")] = (archive, info)

    def match(self, pattern):
        return sorted(n for n in self.index if re.fullmatch(pattern, n))

    def read(self, name):
        archive, info = self.index[name]
        return archive.read(info).decode("latin-1")


def census(main_files, uo_files, uo_only):
    def base_names(files, pattern):
        return [Path(n).stem for n in files.match(pattern)]

    bsp = r"maps/mp/[^/]+\.bsp"
    maps = (len(base_names(main_files, bsp)), len(base_names(uo_only, bsp)))
    gametypes = base_names(uo_files, r"maps/mp/gametypes/[^_/][^/]*\.gsc")
    vehicles = base_names(uo_only, r"vehicles/[^/]+_mp")
    weapons = r"weapons/mp/[^/]+"
    effects = r"fx/.*\.efx"
    return [
        ("multiplayer maps", sum(maps), f"{maps[0]} CoD1 + {maps[1]} UO"),
        ("gametypes", len(gametypes), " ".join(gametypes)),
        ("multiplayer vehicles", len(vehicles),
         "UO vehicles/*_mp (taken as the MP set from the name): " + " ".join(vehicles)),
        ("multiplayer weapon files", len(main_files.match(weapons)) + len(uo_only.match(weapons)),
         f"{len(main_files.match(weapons))} CoD1 + {len(uo_only.match(weapons))} UO"),
        ("effect files", len(main_files.match(effects)) + len(uo_only.match(effects)),
         f"{len(main_files.match(effects))} CoD1 + {len(uo_only.match(effects))} UO"),
    ], gametypes


def arena_pairs(files, gametypes):
    """{map: [gametype]} from the .arena files, and gametypes listed there with no script."""
    pairs, unknown = {}, set()
    for name in files.match(r"mp/[^/]+\.arena"):
        text = re.sub(r"//.*", "", files.read(name))
        for block in re.findall(r"\{(.*?)\}", text, re.S):
            fields = dict((k.lower(), v.lower()) for k, v in re.findall(r'(\w+)\s+"([^"]*)"', block))
            listed = fields.get("gametype", "").split()
            unknown.update(g for g in listed if g not in gametypes)
            if fields.get("map"):
                pairs.setdefault(fields["map"], set()).update(g for g in listed if g in gametypes)
    return {m: sorted(g) for m, g in pairs.items()}, sorted(unknown)


# ---- builtins --------------------------------------------------------------------------------

def tokens(text):
    """GSC tokens without comments and string contents."""
    pattern = r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|::|\[\[|\]\]|[A-Za-z_][\w\\]*|\d+|\S'
    return ['""' if t[0] == '"' else t.lower()
            for t in re.findall(pattern, text, re.S) if not t.startswith(("//", "/*"))]


def is_name(token):
    return bool(re.fullmatch(r"[a-z_]\w*", token))


def script_calls(files):
    """Engine calls made by the multiplayer scripts and everything they reference.

    Returns (Counter of (kind, name), number of scripts read, referenced files not found).
    """
    todo = files.match(r"maps/mp/.*\.gsc")
    seen, missing_files, calls = set(todo), set(), collections.Counter()
    while todo:
        toks = tokens(files.read(todo.pop()))
        # parentheses, and the functions this file defines
        opening, stack, defined, depth, bare = {}, [], set(), 0, []
        for i, tok in enumerate(toks):
            if tok == "(":
                stack.append(i)
            elif tok == ")" and stack:
                opening[i] = stack.pop()
            elif tok == "{":
                depth += 1
            elif tok == "}":
                depth -= 1
            if tok == "::" and i and "\\" in toks[i - 1]:
                ref = toks[i - 1].replace("\\", "/") + ".gsc"
                if ref not in files.index:
                    missing_files.add(ref)
                elif ref not in seen:
                    seen.add(ref)
                    todo.append(ref)
            if not (is_name(tok) and tok not in KEYWORDS and toks[i + 1:i + 2] == ["("]):
                continue
            if i and toks[i - 1] == "::":
                continue  # a script function, named with its file
            if depth == 0:
                defined.add(tok)
                continue
            j = i - 1
            if toks[j] == "thread":
                j -= 1
            prev = toks[j]
            method = prev in ("]", "]]") or (is_name(prev) and prev not in KEYWORDS)
            if prev == ")" and j in opening:  # "(expr) name()" but not "if (x) name()"
                cast = toks[opening[j] + 1:j] in (["int"], ["float"], ["vector"], ["string"], ["bool"])
                method = not cast and toks[opening[j] - 1] not in ("if", "while", "for", "switch")
            bare.append(("method" if method else "function", tok))
        calls.update(c for c in bare if c[1] not in defined)
    return calls, len(seen), sorted(missing_files)


def c_body(source, name):
    match = re.search(rf"^[^\n;=]*\b{name}\s*\([^;{{)]*\)\s*\{{", source, re.M)
    if not match:
        return None
    end, depth = match.end(), 1
    while depth and end < len(source):
        depth += {"{": 1, "}": -1}.get(source[end], 0)
        end += 1
    return source[match.end():end - 1]


def is_empty(source, name):
    """True if the C function only ignores its arguments and returns nothing or a constant,
    itself or through a G_Scr_Noop* helper."""
    if name.startswith("G_Scr_Noop"):
        return True
    body = c_body(source, name)
    if body is None:
        return False
    body = re.sub(r"/\*.*?\*/|//[^\n]*", "", body, flags=re.S)
    idle = r"\(void\)\s*\w+|return(\s+\d+|\s+G_Scr_Noop\w*\(\s*ctx\s*\))?|gsc_add_(int|bool|float)\(\s*ctx\s*,\s*[\d.f]+\s*\)"
    return all(re.fullmatch(idle, s.strip()) for s in body.split(";") if s.strip())


def engine_builtins(source):
    """{(kind, name): "implemented" | "empty"} as registered in g_scr.c."""
    registered = [("function", n, f) for n, f in re.findall(
        r'gsc_register_function\(\s*\w+,\s*\w+,\s*"(\w+)",\s*(\w+)', source)]
    registered += [("method", n, f) for n, f in re.findall(
        r'G_Scr_AddMethod\(\s*\w*MethodsObj,\s*"(\w+)",\s*(\w+)', source)]
    result = {}
    for kind, name, func in registered:
        state = "empty" if is_empty(source, func) else "implemented"
        if result.get((kind, name.lower())) != "implemented":
            result[(kind, name.lower())] = state
    return result


GAMETYPE_SOURCE = "code/game/g_scr_startup.c"


def known_gametypes(source):
    body = c_body(source, "G_ScrGametypeName") or ""
    return set(re.findall(r'Q_stricmp\(\s*buf,\s*"(\w+)"', body))


# ---- load matrix -----------------------------------------------------------------------------

def stage(paks, target):
    """Put the stock packs, and nothing else, in target without touching the originals."""
    target.mkdir(parents=True)
    for pak in paks:
        link = target / pak.name
        try:
            if os.name != "nt":
                link.symlink_to(pak.resolve())
                continue
            # a hard link to a read-only file could not be removed without changing the original
            if pak.stat().st_mode & stat.S_IWRITE:
                os.link(pak, link)
                continue
        except OSError:
            pass
        shutil.copyfile(pak, link)


def load_one(options, game, mapname, gametype):
    args = argparse.Namespace(build=options.build, data=options.data, gametype=gametype,
                              wait=options.wait, min_frames=options.min_frames,
                              timeout=options.timeout, players=False, triggers=False, vehicles=False)
    try:
        problems, output = load_test.load(args, game, mapname)
    except (OSError, subprocess.SubprocessError) as error:
        problems, output = [f"could not run the server: {error}"], ""
    ran = re.findall(r"^GSC: map '.*?'.*gametype '(\w+)'", output, re.M)
    ran = ran[-1] if ran else None
    builtins = sorted(set(re.findall(r"^GSC: builtin (\w+) '(\w+)'", output, re.M)))
    if ran and ran != gametype:
        problems.insert(0, f"ran {ran} instead")
    if options.logs:
        Path(options.logs, f"{game}_{mapname}_{gametype}.log").write_text(output, encoding="utf-8")
    return {"pair": f"{game}:{mapname} {gametype}", "problems": problems,
            "builtins": [(k, n.lower()) for k, n in builtins]}


def load_matrix(options, packs, matrix):
    build = Path(options.build).resolve()
    with tempfile.TemporaryDirectory(prefix="scoreboard-data-", dir=build) as staged:
        for game, paks in packs.items():
            stage(paks, Path(staged) / game)
        options = argparse.Namespace(**{**vars(options), "data": staged})
        results = []
        with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
            jobs = [pool.submit(load_one, options, *entry) for entry in matrix]
            for done, job in enumerate(concurrent.futures.as_completed(jobs), 1):
                result = job.result()
                results.append(result)
                print(f"[{done}/{len(matrix)}] {'FAIL' if result['problems'] else 'ok  '} "
                      f"{result['pair']}", file=sys.stderr, flush=True)
    return sorted(results, key=lambda r: r["pair"])


# ---- report ----------------------------------------------------------------------------------

def commit():
    try:
        return subprocess.run(["git", "describe", "--always", "--dirty"], cwd=ROOT, check=True,
                              capture_output=True, text=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def share(part, whole):
    return f"{part} of {whole} ({100 * part // whole if whole else 0}%)"


def report(options):
    data = Path(options.data).resolve()
    packs, ignored = {}, []
    for game in STOCK_PAKS:
        packs[game], extra = stock_paks(data, game)
        ignored += [f"{game}/{n}" for n in extra]
    main_files, uo_only = Files(packs["main"]), Files(packs["uo"])
    uo_files = Files(packs["main"] + packs["uo"])
    source = (ROOT / "code/game/g_scr.c").read_text(encoding="utf-8", errors="replace")

    content, gametypes = census(main_files, uo_files, uo_only)
    startup = (ROOT / GAMETYPE_SOURCE).read_text(encoding="utf-8", errors="replace")
    recognised = [g for g in gametypes if g in known_gametypes(startup)]

    calls = collections.Counter()
    script_count, absent = {}, {}
    for game, files in (("main", main_files), ("uo", uo_files)):
        found, script_count[game], absent[game] = script_calls(files)
        for key, count in found.items():
            calls[key] = max(calls[key], count)
    have = engine_builtins(source)
    states = {key: have.get(key, "missing") for key in calls}
    by_state = collections.Counter(states.values())

    pairs, matrix, unscripted = {}, [], set()
    for game, files in (("main", main_files), ("uo", uo_files)):
        pairs[game], unknown = arena_pairs(files, gametypes)
        unscripted.update(unknown)
        matrix += [(game, m, g) for m, gs in sorted(pairs[game].items()) for g in gs]
    selected = [e for e in matrix
                if (not options.maps or re.search(options.maps, f"{e[0]}:{e[1]}"))
                and (not options.gametype or e[2] in options.gametype)]

    results, why_not = None, None
    server = sorted(Path(options.build).glob("iocod-ded*"))
    if options.no_load:
        why_not = "--no-load"
    elif not server:
        why_not = f"no iocod-ded in {options.build}; build first"
    elif not selected:
        why_not = "no pair matches --maps / --gametype"
    else:
        results = load_matrix(options, packs, selected)

    out = [f"# iocod parity scoreboard", "",
           f"iocod `{commit()}`, on {sys.platform}. Retail itself is not run: nothing here compares "
           "behaviour with retail yet.", "", "## Summary", "",
           "| Measure | Result | How |", "|---|---|---|",
           f"| Gametypes recognised | {share(len(recognised), len(gametypes))} | source |",
           f"| Stock script builtins with a body | {share(by_state['implemented'], len(calls))} | "
           f"source; {by_state['empty']} empty, {by_state['missing']} missing |"]
    if results is None:
        out.append(f"| Map and gametype pairs that load | not run ({why_not}) | |")
    else:
        loaded = [r for r in results if not r["problems"]]
        clean = [r for r in loaded if not r["builtins"]]
        scope = "" if len(selected) == len(matrix) else f", {len(selected)} of {len(matrix)} pairs run"
        out += [f"| Map and gametype pairs that load | {share(len(loaded), len(results))} | "
                f"dedicated server, no players{scope} |",
                f"| ... and hit no unknown builtin | {share(len(clean), len(results))} | same |"]
    out += [f"| Retail measurements | 0 of {len(RETAIL_AREAS)} areas | not started |", "",
            "A builtin \"with a body\" is not known to behave like retail. Loading does not play a match.",
            "", "## Content in the stock packs", "", "| What | Found | Planned | Detail |",
            "|---|---|---|---|"]
    out += [f"| {what} | {n} | {PLANNED.get(what, '')} | {detail} |" for what, n, detail in content]
    out += ["", f"Ignored packs (not stock): {', '.join(ignored) or 'none'}.", "",
            "## Gametypes", "",
            f"Recognised: {' '.join(recognised) or 'none'}. "
            f"Not recognised, run as another: {' '.join(g for g in gametypes if g not in recognised) or 'none'}."]
    if unscripted:
        out.append(f"Listed in .arena files with no script, left out: {' '.join(sorted(unscripted))}.")

    out += ["", "## Builtins", "",
            f"{len(calls)} called by {script_count['main']} (CoD1) and {script_count['uo']} (UO view) "
            "scripts. Found by reading the scripts as text, so the split between function and method "
            "can be wrong in odd cases. Calls = call sites in the larger of the two views."]
    for state in ("missing", "empty"):
        rows = sorted((k for k in calls if states[k] == state), key=lambda k: (-calls[k], k))
        out += ["", f"### {state.capitalize()} ({len(rows)})", "",
                ", ".join(f"{name}{'' if kind == 'function' else ' (m)'} {calls[(kind, name)]}"
                          for kind, name in rows) or "none"]
    if any(absent.values()):
        out += ["", "Scripts referenced but not in the stock packs: "
                + ", ".join(sorted(set(absent['main'] + absent['uo']))) + "."]

    out += ["", "## Maps and gametypes", "",
            f"Pairs from the .arena files: {sum(e[0] == 'main' for e in matrix)} in CoD1 "
            f"({len(pairs['main'])} maps), {sum(e[0] == 'uo' for e in matrix)} in UO "
            f"({len(pairs['uo'])} maps)."]
    if results is not None:
        cells = {r["pair"]: r for r in results}
        columns = sorted({e[2] for e in selected})
        out += ["", "`ok` loaded, `b` loaded but hit an unknown builtin, `X` failed, "
                "`dm` etc. ran that gametype instead, blank not listed or not run.", "",
                "| Map | " + " | ".join(columns) + " |", "|---" * (len(columns) + 1) + "|"]
        for game, mapname in sorted({e[:2] for e in selected}):
            row = []
            for gametype in columns:
                result = cells.get(f"{game}:{mapname} {gametype}")
                if result is None:
                    row.append("")
                elif result["problems"]:
                    ran = re.match(r"ran (\w+) instead", result["problems"][0])
                    row.append(ran.group(1) if ran else "X")
                else:
                    row.append("b" if result["builtins"] else "ok")
            out.append(f"| {game}:{mapname} | " + " | ".join(row) + " |")

        failures = collections.defaultdict(list)
        for result in results:
            if result["problems"]:
                failures[result["problems"][0]].append(result["pair"])
        if failures:
            out += ["", "### Failures, by first problem", ""]
            for problem, where in sorted(failures.items(), key=lambda f: -len(f[1])):
                out.append(f"- {len(where)}: `{problem[:200]}` (e.g. {', '.join(where[:3])})")
        hit = collections.Counter(b for r in results for b in r["builtins"])
        if hit:
            out += ["", "### Unknown builtins seen while loading (pairs)", "",
                    ", ".join(f"{n}{'' if k == 'function' else ' (m)'} {c}"
                              for (k, n), c in hit.most_common())]

    out += ["", "## Retail measurements", "", "| Area | State |", "|---|---|"]
    out += [f"| {area} | not measured |" for area in RETAIL_AREAS]
    return "\n".join(out) + "\n"


def inside(path, folder):
    return Path(path).resolve().is_relative_to(Path(folder).resolve())


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--data", required=True, help="folder holding main/ and uo/ (only read)")
    parser.add_argument("--build", default=str(ROOT / "build/Release"), help="folder with iocod-ded")
    parser.add_argument("--out", help="also write the report to this file")
    parser.add_argument("--logs", help="folder to keep each load's output in")
    parser.add_argument("--no-load", action="store_true", help="only what source and packs tell")
    parser.add_argument("--maps", help="load only game:map matching this regular expression")
    parser.add_argument("--gametype", action="append", help="load only this gametype (repeatable)")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 2,
                        help="servers to run at once")
    parser.add_argument("--wait", type=int, default=600, help="engine frames to wait before quit")
    parser.add_argument("--min-frames", type=int, default=200, help="server game frames required")
    parser.add_argument("--timeout", type=int, default=180, help="seconds per load")
    options = parser.parse_args()

    for path in (options.out, options.logs, None if options.no_load else options.build):
        if path and inside(path, options.data):
            parser.error(f"{path} is inside the game folder, which is never written to")
    if options.logs:
        Path(options.logs).mkdir(parents=True, exist_ok=True)

    sys.stdout.reconfigure(errors="replace")
    text = report(options)
    print(text, end="")
    if options.out:
        Path(options.out).write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
