# Source layout

The tree mirrors the original build folder `e:\projects\cod2src` (from the assertion strings and the PDB path): the tool's own project
folder next to shared folders of the engine and the map compiler.

| Folder | Translation units | Contents |
| --- | ---: | --- |
| `src/cod2rad/` | 17 | the light compiler: command line, map and lightmap I/O, geometry, light grid, point lights, ground light, spherical harmonics, bounced light, lightmap bleeding, static model collision, threads |
| `src/cod2map/` | 2 | map-compiler code built into cod2rad: AABB trees, materials (and headers shared with `cod2map.exe`) |
| `src/common/` | 5 | Quake-family tool library: BSP file I/O, collision vectors, target platform, threads and mutexes |
| `src/libs/cmdlib/` | 2 | command-line and file helpers, tool file system |
| `src/libs/zlib/` | 13 | zlib 1.1.4 and minizip, as altered in the original build (see THIRD_PARTY_NOTICES.md) |
| `src/src/universal/` | 9 | shared engine code: assertions, files, math, memory, shared helpers, dvars, parsing, linear mapping |
| `src/src/xanim/` | 4 | model loading and the skeleton (`dobj`) code used for static models |
| `src/src/gfx_d3d/` | 5 | image decoding, wavelet images, light loading, model surfaces |
| `src/src/script/` | 2 | string list and memory tree used by the model code |
| `src/src/qcommon/` | 1 | box tracing |
| `src/src/win32/` | 1 | Windows helpers |

`build/sources/cod2rad.json` lists every translation unit with its compiler flags, language, the path it is compiled as and its
SHA-256, plus the 65 headers, in link order. Five units contain no code that reaches the image; the original link contained the same
code-free objects, so they are kept in the recorded order.

Shared files are compiled with drive-less paths (`\projects\cod2src\src\universal\com_math.cpp`), project files as `.\compile.cpp`,
exactly as the original did; this is why the build stages the tree at `e:\projects\cod2src`.

The 64-bit build uses the same files and units. `build/sources/cod2rad64.json` lists them with the paths the 64-bit original
was compiled as, relative to the `cod2rad` project folder (`..\src\universal\com_math.cpp`, `.\compile.cpp`), its compiler
flags, its link order and the SHA-256 of all 126 source files and of `build/x64_revision.patch`, which `build64.py` applies to its
staged copy (the 64-bit program was built from a slightly different revision, see [Reconstruction notes](RECONSTRUCTION_NOTES.md)).
