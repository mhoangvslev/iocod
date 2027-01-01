# Laigter, vendored for iocod

Laigter makes normal maps from textures. Source: https://github.com/azagaya/laigter, commit
d651eed (2026-12-24). GPL-3.0-or-later (see LICENSE); CImg is CeCILL-C, miniz is MIT
(see ACKNOWLEDGEMENTS).

It is a separate program that `misc/rtspike/export_scene.py --laigter` runs. Never link it, or any
part of it, into iocod: the combined program would then have to be GPL-3.0.

Changes from upstream:
- `src/image_loader.cpp`: use `QImage::mirrored` before Qt 6.9.
- `src/open_gl_widget.cpp`: build a temporary struct without a C compound literal, which MSVC
  rejects.
- `laigter.pro`: pass the GCC flags and `-lgomp` to GCC and Clang only. MSVC builds without OpenMP,
  as its default OpenMP lacks the `collapse` clause Laigter uses.
- Removed `.github/`, `images/presskit/` and the prebuilt `dist/7zsd.sfx`.

Build with Qt 6 (base, OpenGL widgets and tools); it is not part of iocod's build:

```
qmake6 code/thirdparty/laigter/laigter.pro
make            # MSVC: nmake
```

The build writes `.qm` files into `translations/`; do not commit them.
