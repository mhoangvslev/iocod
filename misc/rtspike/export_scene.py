"""Pack one CoD or UO multiplayer map into a scene file for the ray tracing spike.

    python misc/rtspike/export_scene.py --data <game folder> mp_carentan carentan.rts
        [--laigter <path to the laigter program>]

With --laigter, code/thirdparty/laigter makes a normal map for each texture. It is run as its own
program and reads and writes ordinary picture files.

The output holds game data: keep it on your PC and never commit it.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

RGBA8, BC1, BC2, BC3, JPEG = range(5)
MASK, MASK_INVERTED, BLEND = 1, 2, 4
LIGHTMAP_BYTES = 512 * 512 * 3


def parse_entities(text):
    return [dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', block))
            for block in re.findall(r'\{([^{}]*)\}', text)]


def parse_shaders(text, shaders):
    """name -> (first picture, blended, sky)"""
    text = re.sub(r'//[^\n]*', '', text)
    tokens = re.findall(r'\{|\}|[^\s{}]+', text)
    i = 0
    while i < len(tokens):
        name, depth, body = tokens[i].lower(), 0, []
        i += 1
        if i >= len(tokens) or tokens[i] != '{':
            continue
        while i < len(tokens):
            depth += {'{': 1, '}': -1}.get(tokens[i], 0)
            body.append(tokens[i].lower())
            i += 1
            if not depth:
                break
        picture = next((body[j + 1] for j in range(len(body) - 1)
                        if body[j] in ('map', 'clampmap') and not body[j + 1].startswith('$')), None)
        blended = any(body[j] == 'blendfunc' and body[j + 1] in ('blend', 'gl_src_alpha')
                      for j in range(len(body) - 1))
        sky = any(body[j] == 'surfaceparm' and body[j + 1] == 'sky' for j in range(len(body) - 1))
        shaders[name] = (picture, blended, sky)


def decode_tga(data):
    id_length, _, kind = struct.unpack_from('<3B', data)
    width, height, bits, flags = struct.unpack_from('<2H2B', data, 12)
    if kind not in (2, 10) or bits not in (24, 32):
        return None
    size, pos, pixels = bits // 8, 18 + id_length, bytearray()
    if kind == 2:
        pixels = bytearray(data[pos:pos + width * height * size])
    else:
        while len(pixels) < width * height * size:
            head = data[pos]
            count = (head & 127) + 1
            pos += 1
            if head & 128:
                pixels += data[pos:pos + size] * count
                pos += size
            else:
                pixels += data[pos:pos + size * count]
                pos += size * count
    rgba = bytearray(b'\xff') * (width * height * 4)
    for channel, source in enumerate((2, 1, 0) + ((3,) if size == 4 else ())):
        rgba[channel::4] = pixels[source::size]
    if not flags & 32:  # origin at the bottom
        row = width * 4
        rgba = b''.join(rgba[y * row:(y + 1) * row] for y in reversed(range(height)))
    return {'width': width, 'height': height, 'format': RGBA8, 'data': bytes(rgba)}


def decode_dds(data):
    if data[:4] != b'DDS ':
        return None
    height, width = struct.unpack_from('<2I', data, 12)
    four_cc = data[84:88]
    kind = {b'DXT1': BC1, b'DXT3': BC2, b'DXT5': BC3}.get(four_cc)
    if kind is None:
        return None
    size = max(1, (width + 3) // 4) * max(1, (height + 3) // 4) * (8 if kind == BC1 else 16)
    return {'width': width, 'height': height, 'format': kind, 'data': data[128:128 + size]}


def decode_blocks(texture):
    """The colour of a BC1, BC2 or BC3 picture as RGBA. Alpha is not decoded: nothing needs it."""
    width, height, data = texture['width'], texture['height'], texture['data']
    size = 8 if texture['format'] == BC1 else 16
    out = bytearray(b'\xff') * (width * height * 4)
    offset = size - 8  # BC2 and BC3 put their alpha block first
    for top in range(0, height, 4):
        for left in range(0, width, 4):
            first, second, bits = struct.unpack_from('<2HI', data, offset)
            offset += size
            a, b = (((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)
                    for c in (first, second))
            if first > second or texture['format'] != BC1:
                colours = (a, b, tuple((2 * x + y) // 3 for x, y in zip(a, b)),
                           tuple((x + 2 * y) // 3 for x, y in zip(a, b)))
            else:
                colours = (a, b, tuple((x + y) // 2 for x, y in zip(a, b)), (0, 0, 0))
            colours = [bytes(c) for c in colours]
            for y in range(top, min(top + 4, height)):
                for x in range(left, min(left + 4, width)):
                    at = (y * width + x) * 4
                    out[at:at + 3] = colours[bits >> 2 * ((y - top) * 4 + x - left) & 3]
    return bytes(out)


def write_bmp(width, height, rgba):
    """A 24 bit BMP, rows bottom up."""
    padded = (width * 3 + 3) & ~3
    rows = bytearray(padded * height)
    for y in range(height):
        row = rgba[(height - 1 - y) * width * 4:(height - y) * width * 4]
        for channel in range(3):
            rows[y * padded + 2 - channel:y * padded + width * 3:3] = row[channel::4]
    return (struct.pack('<2sI4xI', b'BM', 54 + len(rows), 54) +
            struct.pack('<IiiHHI20x', 40, width, height, 1, 24, 0) + bytes(rows))


def read_bmp(data):
    """(width, height, RGBA) of a 24 or 32 bit BMP with the usual BGR order, or of an 8 bit one."""
    offset, header = struct.unpack_from('<2I', data, 10)
    width, height, _, bits = struct.unpack_from('<iiHH', data, 18)
    if data[:2] != b'BM' or bits not in (8, 24, 32):
        raise ValueError('not an 8, 24 or 32 bit BMP')
    size = bits // 8
    padded = (width * size + 3) & ~3
    rgba = bytearray(b'\xff') * (width * abs(height) * 4)
    for y in range(abs(height)):
        start = offset + (abs(height) - 1 - y if height > 0 else y) * padded
        row = data[start:start + width * size]
        for channel in range(3):
            if bits == 8:  # an index into the palette that follows the header
                table = data[14 + header + 2 - channel:offset:4].ljust(256, b'\0')
                values = row.translate(table)
            else:
                values = row[2 - channel::size]
            rgba[y * width * 4 + channel:(y + 1) * width * 4:4] = values
    return width, abs(height), bytes(rgba)


MAPS = 'nsop'  # normal, specular, occlusion, parallax (height)


def add_material_maps(scene, laigter):
    """Append Laigter's four maps for every texture in use, one after the other in MAPS order;
    a material's flags name the first from bit 8 up.

    laigter(inputs, outputs) turns each picture in one folder into <name>_n, _s, _o and _p in
    the other."""
    used = sorted({m['texture'] for m in scene['materials'] if m['texture']})
    first_of = {}
    with tempfile.TemporaryDirectory() as folder:
        inputs, outputs = os.path.join(folder, 'in'), os.path.join(folder, 'out')
        os.mkdir(inputs)
        os.mkdir(outputs)
        for index in used:
            texture = scene['textures'][index]
            if texture['format'] == JPEG:
                extension, data = 'jpg', texture['data']
            else:
                rgba = texture['data'] if texture['format'] == RGBA8 else decode_blocks(texture)
                extension, data = 'bmp', write_bmp(texture['width'], texture['height'], rgba)
            with open(os.path.join(inputs, f't{index}.{extension}'), 'wb') as out:
                out.write(data)
        laigter(inputs, outputs)
        for index in used:
            extension = 'jpg' if scene['textures'][index]['format'] == JPEG else 'bmp'
            paths = [os.path.join(outputs, f't{index}_{kind}.{extension}') for kind in MAPS]
            if not all(map(os.path.exists, paths)):
                continue
            first_of[index] = len(scene['textures'])
            for path in paths:
                with open(path, 'rb') as source:
                    data = source.read()
                if extension == 'jpg':
                    made = {'width': 0, 'height': 0, 'format': JPEG, 'data': data}
                else:
                    width, height, rgba = read_bmp(data)
                    made = {'width': width, 'height': height, 'format': RGBA8, 'data': rgba}
                scene['textures'].append(made)
    for material in scene['materials']:
        material['flags'] |= first_of.get(material['texture'], 0) << 8


def run_laigter(program):
    preset = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'laigter.preset')

    def run(inputs, outputs):
        environment = dict(os.environ)
        if os.name != 'nt':
            environment.setdefault('QT_QPA_PLATFORM', 'offscreen')  # no window needed
        subprocess.run([os.path.abspath(program), '--no-gui', '-d', inputs, '-n', '-c', '-o', '-p', '-r', preset,
                        '-l', outputs, '--flatten'], check=True, env=environment,
                       stdout=subprocess.DEVNULL)

    return run


def load_texture(read, names, picture):
    stem = re.sub(r'\.(tga|jpg|dds)$', '', picture)
    for extension, decode in (('dds', decode_dds), ('tga', decode_tga), ('jpg', None)):
        path = f'{stem}.{extension}'
        if path in names:
            data = read(path)
            if decode is None:
                return {'width': 0, 'height': 0, 'format': JPEG, 'data': data}
            texture = decode(data)
            if texture:
                return texture
    return None


def floats(text, default):
    return [float(v) for v in text.split()] if text else list(default)


def build_scene(read, names, map_name):
    bsp = read(f'maps/mp/{map_name}.bsp')
    if bsp[:4] != b'IBSP' or struct.unpack_from('<i', bsp, 4)[0] != 59:
        raise ValueError('not a CoD map (IBSP 59)')

    def lump(index):
        length, offset = struct.unpack_from('<2i', bsp, 8 + index * 8)
        return bsp[offset:offset + length]

    shaders = {}
    for path in sorted(names):
        if path.startswith('scripts/') and path.endswith('.shader'):
            parse_shaders(read(path).decode('latin1'), shaders)

    textures = [{'width': 1, 'height': 1, 'format': RGBA8, 'data': b'\x80\x80\x80\xff'}]
    texture_index, materials, material_of = {}, [], {}
    for number, entry in enumerate(struct.iter_unpack('<64sii', lump(0))):
        name = entry[0].split(b'\0')[0].decode('latin1').lower()
        picture, blended, sky = shaders.get(name, (None, False, False))
        if sky or name.startswith(('textures/sky/', 'textures/common/')):
            continue
        picture = picture or name
        if picture not in texture_index:
            texture = load_texture(read, names, picture)
            if texture:
                texture_index[picture] = len(textures)
                textures.append(texture)
            else:
                texture_index[picture] = 0
        flags = 0
        if blended:
            flags = BLEND
        elif 'foliage_masked' in name:  # these store the mask inverted
            flags = MASK_INVERTED
        elif '_masked' in name:
            flags = MASK
        material_of[number] = len(materials)
        materials.append({'texture': texture_index[picture], 'flags': flags})

    # position 3f, uv 2f, lightmap uv 2f, colour 4B: the file's vertex without its normal
    vertices = b''.join(v[:28] + v[40:44] for v in
                        (lump(7)[i:i + 44] for i in range(0, len(lump(7)), 44)))
    indices = struct.unpack(f'<{len(lump(8)) // 2}H', lump(8))
    opaque, blend = [], []
    for material, lightmap, first_vertex, _, count, first in struct.iter_unpack('<HHIHHI', lump(6)):
        if material not in material_of:
            continue
        mat = material_of[material]
        target = blend if materials[mat]['flags'] & BLEND else opaque
        for i in range(first, first + count, 3):
            target.append((tuple(first_vertex + indices[i + k] for k in range(3)), mat, lightmap))

    entities = parse_entities(lump(29).decode('latin1'))
    world = next((e for e in entities if e.get('classname') == 'worldspawn'), {})
    angles = floats(world.get('sundirection'), (-45, 0, 0))
    sun = [angles[0], angles[1],
           *floats(world.get('suncolor'), (1, 1, 1)),
           *floats(world.get('sundiffusecolor'), (0.7, 0.8, 1)),
           float(world.get('sunlight', 1))]

    lights = [(*floats(e.get('origin'), (0, 0, 0)), float(e.get('light', 150)) * 2,
               *floats(e.get('_color'), (1, 1, 1)))
              for e in entities if e.get('classname') == 'light']

    spawn = (0, 0, 100, 0)
    for e in entities:
        if e.get('classname') == 'mp_deathmatch_spawn':
            x, y, z = floats(e.get('origin'), (0, 0, 0))
            spawn = (x, y, z + 60, floats(e.get('angles'), (0, 0, 0))[1])
            break

    return {'vertices': vertices, 'opaque': opaque, 'blend': blend, 'materials': materials,
            'textures': textures, 'lights': lights, 'lightmaps': lump(1), 'sun': sun,
            'spawn': spawn}


def pack_scene(scene):
    triangles = scene['opaque'] + scene['blend']
    lightmaps = len(scene['lightmaps']) // LIGHTMAP_BYTES
    out = [b'RTS1', struct.pack(
        '<7I', len(scene['vertices']) // 32, len(scene['opaque']), len(scene['blend']),
        len(scene['materials']), len(scene['textures']), len(scene['lights']), lightmaps),
        struct.pack('<13f', *scene['sun'], *scene['spawn']), scene['vertices']]
    out += [struct.pack('<3I', *t[0]) for t in triangles]
    out += [struct.pack('<2I', t[1], t[2]) for t in triangles]
    out += [struct.pack('<2I', m['texture'], m['flags']) for m in scene['materials']]
    out += [struct.pack('<8f', *light, 0) for light in scene['lights']]
    out.append(scene['lightmaps'][:lightmaps * LIGHTMAP_BYTES])
    for t in scene['textures']:
        out.append(struct.pack('<4I', t['width'], t['height'], t['format'], len(t['data'])))
        out.append(t['data'])
    return b''.join(out)


def game_folders(data):
    """The game's main/ and uo/ folders, whatever case they are spelled in."""
    present = {name.lower(): name for name in os.listdir(data)}
    folders = [os.path.join(data, present[f]) for f in ('main', 'uo') if f in present]
    folders = [f for f in folders if os.path.isdir(f)]
    if not folders:
        sys.exit(f'no main or uo folder in {data}')
    return folders


def open_game(folders):
    """Every file in the pk3s of these folders; a later pk3 wins, as in the engine."""
    files = {}
    for folder in folders:
        for pack in sorted(os.listdir(folder), key=str.lower):
            if pack.lower().endswith('.pk3'):
                archive = zipfile.ZipFile(os.path.join(folder, pack))
                for name in archive.namelist():
                    files[name.lower()] = (archive, name)
    return (lambda path: files[path][0].read(files[path][1])), set(files)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', required=True, help='game folder holding main/ and uo/')
    parser.add_argument('map')
    parser.add_argument('output')
    parser.add_argument('--laigter', help='the laigter program, to add material maps')
    args = parser.parse_args()
    read, names = open_game(game_folders(args.data))
    scene = build_scene(read, names, args.map)
    if args.laigter:
        add_material_maps(scene, run_laigter(args.laigter))
    with open(args.output, 'wb') as out:
        out.write(pack_scene(scene))
    print(f"{args.map}: {len(scene['opaque'])} opaque and {len(scene['blend'])} blended "
          f"triangles, {len(scene['textures'])} textures, {len(scene['lights'])} lamps")


if __name__ == '__main__':
    main()
