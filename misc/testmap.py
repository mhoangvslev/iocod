#!/usr/bin/env python3
"""Write and compile small test maps that retail Call of Duty and iocod can both run.

    python misc/testmap.py write --work "D:/iocod-maps/Call of Duty" --stand-ins
    python misc/testmap.py compile --work "D:/iocod-maps/Call of Duty" --tools "D:/CoD/UOTools/bin"
    python misc/testmap.py light --work "D:/iocod-maps/Call of Duty"

See docs/test-maps.md.
"""

import argparse
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

SNOW = "ardennes/terrain/snow@dirtysnow1"
SKY = "sky/foy"
WALL = 16
PREFIX = "iot_"
GAME_EXES = ("codmp.exe", "coduomp.exe", "codsp.exe", "coduosp.exe")


class Error(Exception):
    pass


def brush(mins, maxs, texture):
    """An axis-aligned box as six .map faces."""
    (x0, y0, z0), (x1, y1, z1) = mins, maxs
    # Three points a, b, c per face; (a-b) x (c-b) points out of the box.
    faces = (
        ((x0, y1, z0), (x0, y0, z1), (x0, y0, z0)),
        ((x1, y0, z1), (x1, y1, z0), (x1, y0, z0)),
        ((x0, y0, z1), (x1, y0, z0), (x0, y0, z0)),
        ((x1, y1, z0), (x0, y1, z1), (x0, y1, z0)),
        ((x1, y0, z0), (x0, y1, z0), (x0, y0, z0)),
        ((x0, y1, z1), (x1, y0, z1), (x0, y0, z1)),
    )
    lines = ["{"]
    for face in faces:
        points = " ".join("( %g %g %g )" % p for p in face)
        lines.append(f"{points} {texture} 0 0 0 0.25 0.25 0 0 0 0")
    lines.append("}")
    return "\n".join(lines)


def entity(keys, brushes=()):
    lines = ["{"] + [f'"{k}" "{v}"' for k, v in keys.items()] + list(brushes) + ["}"]
    return "\n".join(lines)


def snow_map(sunlight=1.0, sun_pitch=-60, sun_yaw=220, ambient=0.0, size=2048, height=768):
    """Flat snow in a sky box, lit by one sun and nothing else that varies."""
    half = size // 2
    out = half + WALL
    shell = [
        brush((-out, -out, -WALL), (out, out, 0), SNOW),
        brush((-out, -out, height), (out, out, height + WALL), SKY),
        brush((-out, -out, 0), (-half, out, height), SKY),
        brush((half, -out, 0), (out, out, height), SKY),
        brush((-half, -out, 0), (half, -half, height), SKY),
        brush((-half, half, 0), (half, out, height), SKY),
    ]
    world = {
        "classname": "worldspawn",
        "ambient": "%g" % ambient,
        "_color": "1 1 1",
        "sunlight": "%g" % sunlight,
        "suncolor": "1 1 1",
        "sundirection": "%g %g 0" % (sun_pitch, sun_yaw),
        "diffusefraction": "0",
        "minlight": "0",
    }
    entities = [entity(world, shell)]
    for classname in ("info_player_start", "mp_deathmatch_spawn", "mp_teamdeathmatch_spawn"):
        entities.append(entity({"classname": classname, "origin": "0 0 16", "angles": "0 0 0"}))
    for classname in ("mp_deathmatch_intermission", "mp_teamdeathmatch_intermission"):
        entities.append(entity({"classname": classname, "origin": "0 0 256", "angles": "20 0 0"}))
    return "\n".join(entities) + "\n"


SCRIPT = """main()
{
\tmaps\\mp\\_load::main();

\tgame["allies"] = "american";
\tgame["axis"] = "german";
\tgame["american_soldiertype"] = "airborne";
\tgame["american_soldiervariation"] = "winter";
\tgame["german_soldiertype"] = "wehrmacht";
\tgame["german_soldiervariation"] = "winter";
}
"""

# Enough for the compiler to know each material without any game data. The part before "@"
# in "snow@name" is a material type, which the compiler reads from shadertypes/world/snow.stype.
STAND_INS = {
    "uo/scripts/shaderlist.txt": "common\niocod_standin\n",
    "uo/scripts/common.shader": "textures/common/caulk\n{\n\tsurfaceparm nodraw\n}\n",
    "uo/scripts/iocod_standin.shader": (
        f"textures/{SKY}\n{{\n\tsurfaceparm sky\n\tsurfaceparm nolightmap\n\tsurfaceparm noimpact\n}}\n"),
    "uo/shadertypes/world/snow.stype": (
        "{\n\tsurfaceparm snow\n\t{\n\t\tmap $texturename\n\t}\n"
        "\t{\n\t\tmap $lightmap\n\t\tblendFunc filter\n\t}\n}\n"),
    "uo/default.cfg": "// stand-in\n",
    "main/default.cfg": "// stand-in\n",
}


def tga(rgb, size=64):
    """A one-colour uncompressed 24 bit image."""
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, size, size, 24, 0)
    return header + bytes(rgb[::-1]) * (size * size)


def check_work(work):
    """The folder the compiler works in: never a real install."""
    work = Path(work)
    if work.name.lower() != "call of duty":
        raise Error(f'{work}: the compiler needs the folder to be named "Call of Duty"')
    if work.is_dir() and any(p.name.lower() in GAME_EXES for p in work.iterdir()):
        raise Error(f"{work} holds the game; give an empty work folder, not the install")
    return work


def check_name(name):
    if not name.startswith(PREFIX):
        raise Error(f"{name}: map names start with {PREFIX}, so that they replace no stock map")


def write(work, name, map_text, stand_ins=False):
    work = check_work(work)
    check_name(name)
    files = {f"uo/maps/mp/{name}.map": map_text, f"uo/maps/mp/{name}.gsc": SCRIPT}
    if stand_ins:
        files.update(STAND_INS)
        files[f"uo/textures/{SNOW}.tga"] = tga((230, 232, 235))
    for path, content in files.items():
        (work / path).parent.mkdir(parents=True, exist_ok=True)
        if isinstance(content, str):
            content = content.encode("ascii")
        (work / path).write_bytes(content)
    (work / "main").mkdir(exist_ok=True)


def baked_light(bsp, material):
    """Mean lightmap colour at the corners of a material's triangles, or None."""
    if bsp[:4] != b"IBSP" or struct.unpack_from("<i", bsp, 4)[0] != 59:
        raise Error("not a version 59 BSP")

    def lump(i):
        length, offset = struct.unpack_from("<ii", bsp, 8 + 8 * i)
        return bsp[offset:offset + length]

    materials = [m[0].split(b"\0")[0].decode() for m in struct.iter_unpack("<64sii", lump(0))]
    pages, vertices = lump(1), lump(7)
    total, count = [0, 0, 0], 0
    for index, page, first, number, _, _ in struct.iter_unpack("<HHIHHI", lump(6)):
        if materials[index] != material or (page + 1) * 512 * 512 * 3 > len(pages):
            continue
        for i in range(first, first + number):
            u, v = struct.unpack_from("<2f", vertices, i * 44 + 20)
            x, y = (min(511, max(0, int(c * 512))) for c in (u, v))
            texel = (page * 512 * 512 + y * 512 + x) * 3
            for channel in range(3):
                total[channel] += pages[texel + channel]
            count += 1
    return tuple(round(t / count) for t in total) if count else None


def run(command, cwd, wine):
    if wine:
        command = [wine] + command
    print("+", " ".join(command), flush=True)
    result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, errors="replace")
    print(result.stdout + result.stderr)
    return result


def compile_map(work, name, tools, wine=None, light=True):
    work = check_work(work).resolve()
    check_name(name)
    tools = Path(tools).resolve()
    maps = work / "uo" / "maps" / "mp"
    q3map = str(tools / "q3map.exe")
    bsp = maps / f"{name}.bsp"
    bsp.unlink(missing_ok=True)

    result = run([q3map, "-game", "uo", "-v", f"{name}.map"], maps, wine)
    # q3map exits with 0 when it drops brushes or finds a leak, so read what it says and wrote.
    if not bsp.is_file() or " 0 total world brushes" in result.stdout or "LEAKED" in result.stdout:
        raise Error("the compiler did not build the map; see its output above")
    run([q3map, "-vis", "-game", "uo", f"{name}.bsp"], maps, wine)
    if not light:
        return
    # flare finds the game data through the folder named "game" in the path of the map it is
    # given, so light a copy under such a folder and bring the result back.
    flare = work / "flaretool"
    shutil.rmtree(flare, ignore_errors=True)
    (flare / "bin").mkdir(parents=True)
    for path in tools.iterdir():
        if path.suffix.lower() in (".exe", ".dll", ".cfg"):
            shutil.copy(path, flare / "bin")
    for game in ("main", "uo"):
        shutil.copytree(work / game, flare / "game" / game, ignore=shutil.ignore_patterns("maps"))
    staged = flare / "game" / "uo" / "maps" / "mp"
    shutil.copytree(maps, staged)
    lit = staged / f"{name}.bsp"
    before = lit.read_bytes()
    result = run([str(flare / "bin" / "flare.exe"), "-game", "uo", str(staged / name)], staged, wine)
    if result.returncode or lit.read_bytes() == before:
        raise Error("flare did not light the map; see its output above")
    shutil.copy(lit, bsp)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("command", choices=("write", "compile", "light"))
    parser.add_argument("--work", required=True, help='scratch folder named "Call of Duty"')
    parser.add_argument("--name", default=PREFIX + "snow")
    parser.add_argument("--stand-ins", action="store_true", help="write stand-in materials (no game data)")
    parser.add_argument("--sunlight", type=float, default=1.0)
    parser.add_argument("--sun-pitch", type=float, default=-60)
    parser.add_argument("--sun-yaw", type=float, default=220)
    parser.add_argument("--ambient", type=float, default=0.0)
    parser.add_argument("--tools", help="folder with q3map.exe and flare.exe (UOTools/bin)")
    parser.add_argument("--wine", default=None if os.name == "nt" else "wine")
    parser.add_argument("--no-light", action="store_true")
    args = parser.parse_args(argv)
    try:
        if args.command == "write":
            text = snow_map(args.sunlight, args.sun_pitch, args.sun_yaw, args.ambient)
            write(args.work, args.name, text, args.stand_ins)
        elif args.command == "compile":
            if not args.tools:
                raise Error("give the compiler's folder with --tools")
            compile_map(args.work, args.name, args.tools, args.wine, not args.no_light)
        else:
            bsp = check_work(args.work) / "uo" / "maps" / "mp" / f"{args.name}.bsp"
            print("snow lightmap RGB:", baked_light(bsp.read_bytes(), "textures/" + SNOW))
    except (Error, OSError) as error:
        sys.exit(f"testmap: {error}")


if __name__ == "__main__":
    main()
