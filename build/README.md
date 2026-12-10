# Building cod2rad and cod2rad64

```bat
python -I build\build.py --vc7 <Vc7-folder> --link-sdk <import-library-folder> [--sdk <PlatformSDK-folder>] --strict-sources --identical
python -I build\build64.py --vs8 <Visual-Studio-2005-Beta-2-folder> --strict-sources --identical
```

Run them with Python 3.9 or later from any working directory. The builders use only Python's standard library and the manifests
`build/sources/cod2rad.json` and `build/sources/cod2rad64.json`. Each compiles all 61 translation units in the recorded order, links
them and, with `--identical`, writes the stamped copy described below. They never execute the resulting image. `build.bat` and
`build64.bat` run the same commands.

## 32-bit toolchain (all SHA-256 pinned in `cod2rad.json`)

| Option | Folder | Files checked |
| --- | --- | --- |
| `--vc7` | the `Vc7` folder of Visual C++ .NET 2003 (13.10.3077) | `bin/cl.exe`, `c1.dll`, `c1xx.dll`, `c2.dll`, `link.exe`, `lib.exe`, `msobj71.dll`, `mspdb71.dll`, `lib/libcmt.lib`, `lib/kernel32.lib` and the CRT headers |
| `--sdk` | Platform SDK headers, default `<Vc7>/PlatformSDK` | `Include/windows.h`, `winnt.h`, `winbase.h`, `windef.h`, `rpcndr.h`, `basetsd.h` |
| `--link-sdk` | a folder with `lib/user32.lib`, `lib/gdi32.lib`, `lib/winmm.lib` | the three import libraries |

The original import table was produced by import libraries of two ages, visible in its Rich header: `user32.lib` from the July 2002
Platform SDK (import library tool 7.10.2067) and `gdi32.lib` / `winmm.lib` built by tool 7.10.2179 (the same age as Visual C++ 7.1's
own `kernel32.lib`). Other import libraries link, but give a different Rich header and import layout. The hashes the build expects
are in `library_files` of the manifest. Supply all Microsoft components yourself under their licenses; none is part of this repository.

## 64-bit toolchain (all SHA-256 pinned in `cod2rad64.json`)

`cod2rad64.exe` was built with the prerelease Visual Studio 2005 Beta 2 (April 2005): the native AMD64 compiler
`VC/bin/amd64/cl.exe` 14.00.50215.44, the 32-bit-hosted AMD64 linker `VC/bin/x86_amd64/link.exe` 8.00.50215.44 and the manifest tool
`mt.exe` 6.0.4071.0. Other compiler builds are not qualified. Beta 2 is no longer distributed by Microsoft; the DVD image
is preserved on the Internet Archive as item `MS_Visual_Studio_2005_Team_Suite_Beta_2`, file `MS-VisualStudio2005TeamSuite-Beta2.iso`.

The files come from the cabinets of `media/VS/VS_SETUP.MSI` on that image (SHA-256
`ad45234f129b59dab4bd86661654b2fc3f439b9f290000afddc02e9d8f557b5b`). They can be extracted with 7-Zip without running the
installer. `--vs8` names a folder laid out like the installed product:

| Folder under `--vs8` | Files |
| --- | --- |
| `VC/bin/amd64` | `cl.exe`, `c1.dll`, `c1xx.dll`, `c2.dll`, `1033/clui.dll` |
| `VC/bin/x86_amd64` | `link.exe`, `1033/linkui.dll`, and copies of `mspdb80.dll`, `msobj80.dll`, `mspdbsrv.exe` from `Common7/IDE` |
| `VC/bin/amd64/Microsoft.VC80.CRT` | the AMD64 runtime assembly 8.0.50215.4652 (`msvcr80.dll`, `msvcp80.dll`, `msvcm80.dll`, `Microsoft.VC80.CRT.manifest`) |
| `VC/bin/x86_amd64/Microsoft.VC80.CRT` | the x86 runtime assembly 8.0.50215.4652 (same four files) |
| `VC/bin` | `mt.exe` (installed by the product under `Common7/Tools/Bin`) |
| `Common7/IDE` | `mspdb80.dll`, `mspdbcore.dll`, `msobj80.dll`, `mspdbsrv.exe` |
| `VC/include`, `VC/PlatformSDK/Include` | the headers the sources include (88 files) |
| `VC/lib/amd64` | `libcmt.lib`, `libcpmt.lib`, `oldnames.lib` |
| `VC/PlatformSDK/Lib/AMD64` | `kernel32.lib`, `user32.lib`, `gdi32.lib`, `winmm.lib` |

The two runtime assemblies are the redistributable ones on the same image (`redist` cabinets `_14269_Microsoft_VC80_CRT_x86_x64` and
`_14241_Microsoft_VC80_CRT_x86`); placed next to the tools as private assemblies, they let the Beta 2 tools run without installing
anything. `toolchain_files` in the manifest lists every file with its SHA-256, and the build refuses any other file.

### Repeatable linking

The Beta 2 linker does not give the same image twice. Its identical-code folding (`/OPT:ICF`) uses the addresses of its own heap pools
in its comparison keys, and functions and unwind records with fully equal keys are sorted with `qsort`, which leaves their order
arbitrary. `build/link64.py` makes the result repeatable: it writes a private copy of `link.exe` with one added section that reserves
the seven heap pools at fixed addresses and, after the folding sort, places the recorded entries of fully equal runs in the recorded
order. The copy is started suspended, the pool ranges are reserved before it runs, and the original `link.exe` is only read. The pool
addresses, the recorded orders and the hash of the patched copy are in `linker` of the manifest. The recorded orders belong to the
objects this source compiles to in `e:\projects\cod2src`: 3 exchanges among identical functions and 30 among identical unwind records,
each inside a run of fully equal keys, chosen so that the surviving copy of each folded group is the one the original kept.

## Source paths

Both originals were compiled from `e:\projects\cod2src`, with `e:\projects\cod2src\src\universal` as the last include directory. The
32-bit program names project files as `.\compile.cpp` and shared files with drive-less paths such as
`\projects\cod2src\src\universal\com_math.cpp`; the 64-bit program was compiled from the `cod2rad` project folder and names shared files
relative to it (`..\src\universal\com_memory.cpp`). These paths end up in assertion messages and the debug directory, and both programs
contain full paths that begin with `e:\projects\cod2src` (for example `e:\projects\cod2src\src\xanim\xanim_public.h`, which comes from
the include directory). So both builds compile from that folder. `build.py` and `build64.py` copy `src/` into a fresh stage under
`build/out/` and then

- map `E:` to the stage with `SUBST` if the drive letter is free, or
- create a junction `E:\projects\cod2src` (or `E:\projects` if that folder does not exist) pointing at the stage.

`build.py` accepts an existing `E:\projects\cod2src` only if it is a junction to this checkout's `src/`; `build64.py` compiles a
patched copy (see below) and accepts none. Anything else is refused, never changed. Cleanup removes only the
mapping or junction the build created and never deletes the target's contents. Because the build always compiles from this fixed
folder, the objects and both images do not depend on where the checkout lives.

The drive letter itself is needed only for those path strings: compiled at another letter, the 64-bit image differs in exactly one
path character (and its checksum), and its link layout stays the same.

## The 64-bit revision

cod2rad64.exe was linked about 3.4 hours before cod2rad.exe from a slightly different revision of the code. `src/` is the revision
of cod2rad.exe; `build/x64_revision.patch`, a plain unified diff against `src/`, holds the differences (18 changes in 16 files,
listed in `docs/RECONSTRUCTION_NOTES.md`). `build64.py` checks its SHA-256 against `revision_patch` in `cod2rad64.json`, applies it
to the staged copy and never to `src/`. Every context and removed line must match exactly, or the build stops. `build.py` does not
read the patch.

## Outputs

`--out` selects a folder under `build/` (default `build/out/cod2rad` and `build/out/cod2rad64`). It receives the ordinary link
(`cod2rad.exe` or `cod2rad64.exe`), its map and PDB, the per-unit compile logs and `build_receipt.json` with every command and input
hash. Compiler jobs run one at a time with hidden windows.

`--strict-sources` refuses to build unless every source and header hash (and for `build64.py` the patch hash) equals the manifest.
Without it, edited sources build too.

## Exact images

`--identical` writes a separate `cod2rad_identical.exe` or `cod2rad64_identical.exe`. It restores only the metadata recorded in the
manifest (`metadata`): the COFF and debug-directory timestamps, the RSDS PDB GUID and age, and for the 64-bit program the PE checksum,
recomputed over the stamped file. It does not patch code, data, the Rich header or the PDB path, and refuses to run if any other byte
would change. Success requires the literal whole-file SHA-256:

```text
cod2rad.exe     6d335d7eaa8bc4e981f924bc6d9672f3e662d2f93295a1ba70a4e88faed3bdba
cod2rad64.exe   886e11837c69eb7d19fe9a86661f90b132aacbb956f7676a509a0b024c6486f9
```

`build/stamp_meta.py extract --input <exe>` prints the same metadata fields of any image; `apply` writes a stamped copy.

## Wine

On other hosts, `build.py --wine [command]` (default `wine`) runs the 32-bit tools under Wine and `--wine-prefix` selects an existing
prefix whose `dosdevices/e:` is used for the source path. This path has not been qualified; the release hashes were produced on
Windows. `build64.py` starts the linker through the Windows API and runs on Windows only.
