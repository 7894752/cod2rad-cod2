# Building cod2rad

```bat
python -I build\build.py --vc7 <Vc7-folder> --link-sdk <import-library-folder> [--sdk <PlatformSDK-folder>] --strict-sources --identical
```

Run it with Python 3.9 or later from any working directory. The builder uses only Python's standard library and
`build/sources/cod2rad.json`. It compiles all 61 translation units in the recorded order, links them and, with `--identical`,
writes the stamped copy described below. It never executes the resulting image.

## Toolchain (all SHA-256 pinned in the manifest)

| Option | Folder | Files checked |
| --- | --- | --- |
| `--vc7` | the `Vc7` folder of Visual C++ .NET 2003 (13.10.3077) | `bin/cl.exe`, `c1.dll`, `c1xx.dll`, `c2.dll`, `link.exe`, `lib.exe`, `msobj71.dll`, `mspdb71.dll`, `lib/libcmt.lib`, `lib/kernel32.lib` and the CRT headers |
| `--sdk` | Platform SDK headers, default `<Vc7>/PlatformSDK` | `Include/windows.h`, `winnt.h`, `winbase.h`, `windef.h`, `rpcndr.h`, `basetsd.h` |
| `--link-sdk` | a folder with `lib/user32.lib`, `lib/gdi32.lib`, `lib/winmm.lib` | the three import libraries |

The original import table was produced by import libraries of two ages, visible in its Rich header: `user32.lib` from the July 2002
Platform SDK (import library tool 7.10.2067) and `gdi32.lib` / `winmm.lib` built by tool 7.10.2179 (the same age as Visual C++ 7.1's
own `kernel32.lib`). Other import libraries link, but give a different Rich header and import layout. The hashes the build expects
are in `library_files` of the manifest. Supply all Microsoft components yourself under their licenses; none is part of this repository.

## Source path

The original was compiled from `e:\projects\cod2src`: project files as `.\compile.cpp`, shared files with drive-less paths such as
`\projects\cod2src\src\universal\com_math.cpp`, and `e:\projects\cod2src\src\universal` as the last include directory. These strings
end up in assertion messages and the debug directory, so every compile runs from that path. The builder copies `src/` into a fresh
stage under `build/out/` and then

- maps `E:` to the stage with `SUBST` if the drive letter is free, or
- creates a junction `E:\projects\cod2src` (or `E:\projects` if that folder does not exist) pointing at the stage.

An existing `E:\projects\cod2src` that is not a junction to this checkout's `src/` is refused, never changed. Cleanup removes only the
mapping or junction the build created and never deletes the target's contents.

## Outputs

`--out` selects a folder under `build/` (default `build/out/cod2rad`). It receives `cod2rad.exe` (the ordinary link), `cod2rad.map`,
`cod2rad.pdb`, the per-unit compile logs and `build_receipt.json` with every command and input hash. Compiler jobs run one at a time
with hidden windows at below-normal priority.

`--strict-sources` refuses to build unless every source and header hash equals the manifest. Without it, edited sources build too.

## Exact image

`--identical` writes a separate `cod2rad_identical.exe`. It restores only the COFF and debug-directory timestamps and the RSDS PDB GUID
and age recorded in the manifest (`metadata`). It does not patch code, data, the Rich header or the PDB path, and refuses to run if
any other byte would change. Success requires the literal whole-file SHA-256:

```text
6d335d7eaa8bc4e981f924bc6d9672f3e662d2f93295a1ba70a4e88faed3bdba
```

`build/stamp_meta.py extract --input <exe>` prints the same metadata fields of any image; `apply` writes a stamped copy.

## Wine

On other hosts, `--wine [command]` (default `wine`) runs the tools under Wine and `--wine-prefix` selects an existing prefix whose
`dosdevices/e:` is used for the source path. This path has not been qualified; the release hash was produced on Windows.
