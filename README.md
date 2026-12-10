# cod2rad — Call of Duty 2 Light Compiler (Byte-Identical Source)

One source tree that compiles to the exact bytes of both original light compilers of the Call of Duty 2 mod tools:
`cod2rad.exe` (32-bit, Visual C++ .NET 2003, version 7.1) and `cod2rad64.exe` (64-bit, Visual Studio 2005 Beta 2 AMD64 compiler), each with
the metadata stamp described below.

A source reconstruction of the light compiler (lightmaps, light grid, static model lighting and bounced light) that shipped with the
Call of Duty 2 mod tools in two builds of the same program, linked 2006-01-13 (64-bit) and 2006-01-14 (32-bit). The source is
written so that each compiler reproduces its original machine code and layout.

This project is not affiliated with or endorsed by Activision, Infinity Ward, id Software, ZeniMax or Microsoft.
"Call of Duty", "Quake" and "Wolfenstein" are trademarks of their respective owners and are used here only to describe what the code is.
No game data, no original binary and no Microsoft software is part of this repository.

## Status

- **553 of 553** project functions of `cod2rad.exe` compile to the same bytes and relocations as the original, checked one by one.
- Both programs link normally. `--identical` writes a separate copy with the recorded link timestamp, PDB GUID and PDB age (and, for
  the 64-bit program, the PE checksum). Those copies are **byte-identical** to the originals:

  | Program | Size | SHA-256 |
  | --- | ---: | --- |
  | `cod2rad.exe` | 401,408 bytes | `6d335d7eaa8bc4e981f924bc6d9672f3e662d2f93295a1ba70a4e88faed3bdba` |
  | `cod2rad64.exe` | 533,504 bytes | `886e11837c69eb7d19fe9a86661f90b132aacbb956f7676a509a0b024c6486f9` |

  Code, data, imports, layout and the Rich header come from compilation and linking; the stamp changes only the metadata fields. The
  ordinary linked images are retained.
- cod2rad64.exe was linked about 3.4 hours before cod2rad.exe from a slightly different revision of the code;
  [build/x64_revision.patch](build/x64_revision.patch) holds those differences (18 changes in 16 files). `src/` is the revision of
  cod2rad.exe; `build/build64.py` applies the patch only to its staged copy. The `#ifdef _WIN64` blocks in `src/` are platform code:
  x87 assembly in the 32-bit program with its portable C counterpart in the 64-bit one, and records that hold offsets instead of
  pointers. Both are listed in [docs/RECONSTRUCTION_NOTES.md](docs/RECONSTRUCTION_NOTES.md).
- Byte identity proves the compiled images, not the source text: where several spellings compile to the same bytes, the choice among
  them is not evidence about the original. See [docs/RECONSTRUCTION_NOTES.md](docs/RECONSTRUCTION_NOTES.md).

Details: [docs/KNOWN_DIFFERENCES.md](docs/KNOWN_DIFFERENCES.md). The C runtime and zlib are accounted for separately from the project count.

## Requirements

- Windows and Python 3 (verified with Python 3.11; standard library only). The 64-bit build needs 64-bit Windows, because its
  compiler is the native AMD64 `cl.exe`.
- For `cod2rad.exe`: Visual C++ .NET 2003: `cl.exe` 13.10.3077, `link.exe` 7.10.3077, with the static CRT (`libcmt.lib`) and
  `kernel32.lib` from its `lib` folder, its Platform SDK headers, and three import libraries of the matching age (`user32.lib`,
  `gdi32.lib`, `winmm.lib`), as described in [build/README.md](build/README.md).
- For `cod2rad64.exe`: the AMD64 compiler, cross linker, manifest tool, libraries and headers of Visual Studio 2005 Team Suite Beta 2
  (compiler 14.00.50215.44), extracted from the public Beta 2 DVD image as described in [build/README.md](build/README.md).
- For both: a free drive letter `E:` or a writable `E:\projects` folder. Both originals were compiled under `e:\projects\cod2src`, and
  that path is part of the images (assertion strings, include paths). Each build maps the folder temporarily (`SUBST E:` or a
  junction) and removes only what it created.
- Every input is SHA-256 pinned; other compiler builds and SDK libraries do not give the same images.

## Build

With your installed, verified Visual C++ 7.1 and import libraries:

```bat
python -I build\build.py --vc7 "C:\Program Files\Microsoft Visual Studio .NET 2003\Vc7" --link-sdk C:\path\to\link_sdk --strict-sources --identical
```

With the extracted Visual Studio 2005 Beta 2 files:

```bat
python -I build\build64.py --vs8 C:\path\to\vs2005_beta2 --strict-sources --identical
```

Each build compiles 61 translation units from the same 126-file source set (five units of the 32-bit build are code-free inputs that
the original link also contained), links them in the recorded order and prints the result's SHA-256. Neither build runs the resulting
program, and the original executables are not needed. See [build/README.md](build/README.md) for the exact components, hashes,
options and outputs.

## Binaries

This repository contains no executables. The programs it rebuilds are the original `cod2rad.exe` and `cod2rad64.exe` from the
Call of Duty 2 mod tools; if you just need the tool, use the official mod tools.

## How the match is established

Each function is compiled with the original compiler and measured flags. Its instruction bytes, relocation targets, jump tables and
C++ exception-handling contributions must agree with the original. The complete linked images are then compared byte for byte,
including headers, data, imports, unwind data and padding. The per-function checks used private tooling; the standalone builds need
only the source in `src/` and the manifests in `build/sources/`. Where several spellings give identical bytes, the choice among them is
not evidence about the original source.

## Repository layout

```
src/        the reconstruction (cod2rad/, cod2map/ shared map-compiler code, common/, libs/, src/ engine code: universal, xanim,
            gfx_d3d, script, qcommon, win32)
build/      build.py and build.bat (32-bit), build64.py, link64.py and build64.bat (64-bit), build_support.py, stamp_meta.py,
            sources/cod2rad.json and sources/cod2rad64.json, README.md
docs/       known differences, evidence, source layout, inferred names, notes on what is proven and what is a choice
COPYING     GPLv3 with id Software's additional terms
THIRD_PARTY_NOTICES.md
```

## License

GPL-3.0-or-later with the additional terms id Software applied to its Wolfenstein source releases: see [COPYING](COPYING). Files that
descend from the Quake III Arena source keep their original headers (GPL version 2 or, at your option, any later version), which is used
here under version 3. Third-party code (zlib, minizip) is under its own terms: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Credits

- Reconstruction by Jane.
- Published by Rose.

Evidence and sources (details in [EVIDENCE.md](docs/EVIDENCE.md) and [INFERRED_NAMES.md](docs/INFERRED_NAMES.md)):

- id Software: Quake III Arena (`q3map`, `common`, `qcommon`) and the Return to Castle Wolfenstein and Wolfenstein:
  Enemy Territory source releases, the base of the engine family.
- The GtkRadiant and q3map2 authors, whose published tools show the same family of code.
- Jean-loup Gailly and Mark Adler (zlib 1.1.4), Gilles Vollant (minizip).
- Function and variable names come from strings in the binaries, the published sources above and the symbol tables, link maps and
  debug information of other builds of the same game family, wherever the compiled images agree; the rest are descriptive.

## Ports

This repository is the byte-identical reference build of both original programs and stays that way. Ports to modern compilers or to
other platforms are welcome as forks.
