# python misc/rtspike/test_export.py    (no game data: it builds its own tiny map)
import os
import struct
import unittest

import export_scene as ex

ENTITIES = b'''{
"classname" "worldspawn"
"sundirection" "-45 210 0"
"suncolor" "1 .73 .42"
"sundiffusecolor" ".75 .84 1"
"sunlight" "1.5"
}
{
"classname" "light"
"origin" "80 1920 -32"
"light" "150"
"_color" "1 .5 .25"
}
{
"classname" "mp_deathmatch_spawn"
"origin" "1 2 3"
"angles" "0 90 0"
}
'''

NAMES = ['textures/a/brick', 'textures/sky/mp_test', 'textures/a/grass',
         'textures/a/foliage_masked@bush', 'textures/a/metal_masked@fence']

SHADERS = '''
textures/a/grass
{
    {
        map textures/a/grass@blend
        blendFunc blend
    nextbundle
        map $lightmap
    }
}
'''


def bsp():
    materials = b''.join(struct.pack('<64sii', n.encode(), 0, 0) for n in NAMES)
    verts = b''.join(struct.pack('<10f4B', x, y, 0, x, y, 0, 0, 0, 0, 1, 10, 20, 30, 40)
                     for x, y in ((0, 0), (1, 0), (0, 1)))
    soups = b''.join(struct.pack('<HHIHHI', m, 0, 0, 3, 3, 0) for m in range(len(NAMES)))
    lumps = {0: materials, 1: bytes(512 * 512 * 3), 6: soups, 7: verts,
             8: struct.pack('<3H', 0, 1, 2), 29: ENTITIES + b'\0'}
    offset = 8 + 33 * 8
    directory, body = b'', b''
    for i in range(33):
        data = lumps.get(i, b'')
        directory += struct.pack('<ii', len(data), offset + len(body))
        body += data
    return b'IBSP' + struct.pack('<i', 59) + directory + body


def tga(alpha):
    # 1x2, 32 bit, origin at the bottom: the file's first row is the picture's last
    header = struct.pack('<3B5x4H2B', 0, 0, 2, 0, 0, 1, 2, 32, 8)
    return header + bytes((3, 2, 1, alpha)) + bytes((6, 5, 4, alpha))


FILES = {
    'maps/mp/test.bsp': bsp(),
    'textures/a/brick.tga': tga(255),
    'textures/a/grass@blend.tga': tga(128),
    'textures/a/foliage_masked@bush.tga': tga(0),
    'textures/a/metal_masked@fence.tga': tga(0),
    'scripts/test.shader': SHADERS.encode(),
}


class Export(unittest.TestCase):
    def setUp(self):
        self.scene = ex.build_scene(FILES.__getitem__, set(FILES), 'test')

    def test_sky_is_left_out_and_blended_surfaces_are_apart(self):
        self.assertEqual(len(self.scene['opaque']), 3)
        self.assertEqual(len(self.scene['blend']), 1)

    def test_material_flags(self):
        flags = [m['flags'] for m in self.scene['materials']]
        self.assertEqual(flags, [0, ex.BLEND, ex.MASK_INVERTED, ex.MASK])

    def test_tga_rows_come_out_top_down_in_rgba(self):
        tex = self.scene['textures'][self.scene['materials'][0]['texture']]
        self.assertEqual((tex['width'], tex['height'], tex['format']), (1, 2, ex.RGBA8))
        self.assertEqual(tex['data'], bytes((4, 5, 6, 255, 1, 2, 3, 255)))

    def test_sun_lamps_and_spawn(self):
        self.assertEqual(self.scene['sun'][:2], [-45, 210])
        self.assertAlmostEqual(self.scene['sun'][3], 0.73)
        self.assertEqual(self.scene['sun'][8], 1.5)
        self.assertEqual(self.scene['lights'], [(80, 1920, -32, 300, 1, 0.5, 0.25)])
        self.assertEqual(self.scene['spawn'], (1, 2, 63, 90))

    def test_file_header_counts(self):
        data = ex.pack_scene(self.scene)
        self.assertEqual(data[:4], b'RTS1')
        self.assertEqual(struct.unpack_from('<7I', data, 4), (3, 3, 1, 4, 5, 1, 1))

    def test_compressed_colour_is_decoded_for_laigter(self):
        # one BC1 block: red, blue, then the two colours between them, row after row
        block = struct.pack('<2H4B', 0xF800, 0x001F, 0xE4, 0xE4, 0xE4, 0xE4)
        rgba = ex.decode_blocks({'width': 4, 'height': 4, 'format': ex.BC1, 'data': block})
        self.assertEqual(rgba[:16], bytes((255, 0, 0, 255, 0, 0, 255, 255,
                                          170, 0, 85, 255, 85, 0, 170, 255)))
        alpha_first = ex.decode_blocks({'width': 4, 'height': 4, 'format': ex.BC3,
                                        'data': bytes(8) + block})
        self.assertEqual(alpha_first[:4], bytes((255, 0, 0, 255)))

    def test_bmp_round_trip(self):
        rgba = bytes((1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255))
        self.assertEqual(ex.read_bmp(ex.write_bmp(2, 2, rgba)), (2, 2, rgba))

    def test_grey_bmp_with_a_palette_is_read(self):  # what laigter writes for grey maps
        palette = b''.join(bytes((i, i, i, 0)) for i in range(256))
        rows = bytes((3, 4, 0, 0, 1, 2, 0, 0))  # bottom row first, padded to four bytes
        head = (struct.pack('<2sI4xI', b'BM', 54 + 1024 + 8, 54 + 1024) +
                struct.pack('<IiiHHI20x', 40, 2, 2, 1, 8, 0))
        self.assertEqual(ex.read_bmp(head + palette + rows),
                         (2, 2, bytes((1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 4, 4, 4, 255))))

    def add_maps(self, suffixes):
        scene = ex.build_scene(FILES.__getitem__, set(FILES), 'test')
        colour = len(scene['textures'])
        scene['textures'].append({'width': 0, 'height': 0, 'format': ex.JPEG, 'data': b'jpg'})
        scene['materials'].append({'texture': colour, 'flags': ex.MASK})
        self.seen = []

        def laigter(inputs, outputs):  # stands in for the program: one map of each kind
            for name in sorted(os.listdir(inputs)):
                self.seen.append(name)
                stem, extension = os.path.splitext(name)
                with open(os.path.join(inputs, name), 'rb') as source:
                    data = source.read()
                for suffix in suffixes:
                    changed = data
                    if extension == '.jpg':
                        changed = data + suffix.encode()
                    else:  # mark each kind in the first pixel's blue
                        changed = data[:54] + suffix.encode() + data[55:]
                    with open(os.path.join(outputs, f'{stem}_{suffix}{extension}'), 'wb') as out:
                        out.write(changed)

        ex.add_material_maps(scene, laigter)
        return scene, colour

    def test_four_maps_follow_each_other_from_the_index_the_material_names(self):
        scene, colour = self.add_maps('nsop')
        # the grey stand-in texture 0 gets no maps
        self.assertEqual(self.seen, ['t1.bmp', 't2.bmp', 't3.bmp', 't4.bmp', 't5.jpg'])
        for material in scene['materials']:
            first = material['flags'] >> 8
            self.assertGreater(first, colour)
            for at, suffix in enumerate('nsop'):  # normal, specular, occlusion, parallax
                made = scene['textures'][first + at]
                if made['format'] == ex.JPEG:
                    self.assertEqual(made['data'], b'jpg' + suffix.encode())
                else:
                    width = made['width']
                    blue = (made['height'] - 1) * width * 4 + 2  # a BMP's first pixel is bottom left
                    self.assertEqual(made['data'][blue], ord(suffix))
        self.assertEqual(scene['materials'][-1]['flags'] & 7, ex.MASK)

    def test_a_texture_with_a_map_missing_gets_none(self):
        scene, colour = self.add_maps('nso')
        self.assertEqual(len(scene['textures']), colour + 1)
        self.assertTrue(all(m['flags'] >> 8 == 0 for m in scene['materials']))


if __name__ == '__main__':
    unittest.main()
