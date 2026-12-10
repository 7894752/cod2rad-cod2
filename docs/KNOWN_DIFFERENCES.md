# Known differences and limits

The verified stamped images have **zero differing, added or missing bytes** compared with the originals from the Call of Duty 2 mod
tools:

| Program | Size | SHA-256 |
| --- | ---: | --- |
| `cod2rad.exe` | 401,408 bytes | `6d335d7eaa8bc4e981f924bc6d9672f3e662d2f93295a1ba70a4e88faed3bdba` |
| `cod2rad64.exe` | 533,504 bytes | `886e11837c69eb7d19fe9a86661f90b132aacbb956f7676a509a0b024c6486f9` |

All **553 project functions** of `cod2rad.exe` pass complete-body byte and relocation checks; the C runtime and zlib are counted
separately. Each manifest's 61 translation units link normally, in the recorded order, without forced or duplicate symbols.

## Metadata that changes with each link

The ordinary linked images receive a fresh link timestamp and CodeView identity. `--identical` keeps the ordinary image and writes a
separate `cod2rad_identical.exe` or `cod2rad64_identical.exe` with the recorded values:

| Field | `cod2rad.exe` | `cod2rad64.exe` |
| --- | --- | --- |
| COFF and debug timestamps | 1137206884 / `0x43C86664` (2006-01-14) | 1137194601 / `0x43C83669` (2006-01-13) |
| RSDS GUID bytes | `f22da1ee85e86145afaff509eacbc7a0` | `1d12d0c5cfc7f547918606cf00191242` |
| PDB age | 5 | 9 |
| PE checksum | 0 in the original and in the ordinary link (not set by this linker configuration) | set; recomputed over the stamped file |

The original PDB paths, `e:\projects\cod2src\cod2rad\Release\cod2rad.pdb` and `e:\projects\cod2\bin\cod2rad64.pdb`, are given to the
linkers (`/PDBALTPATH`). The stamp changes only the timestamps, the RSDS GUID/age and, for the 64-bit program, the checksum that
depends on them. Headers, sections, instructions, constants, initialized data, imports, unwind data, padding and the Rich table
otherwise come from ordinary compilation and linking.

The 64-bit linker is run from a private copy that fixes its heap layout and the order of fully equal entries (see
[build instructions](../build/README.md)); without it, two links of the same objects can differ.

## Repeat the comparison

```text
python -I build/build.py --vc7 <Vc7> --link-sdk <import-libraries> --strict-sources --identical
python -I build/build64.py --vs8 <Visual-Studio-2005-Beta-2> --strict-sources --identical
python -I build/stamp_meta.py extract --input <original-exe>
```

Require the full hashes above and the final line `IDENTICAL (literal SHA-256)`. The last command prints an original's metadata fields
for comparison with the manifests. None of these commands executes the resulting program. See [build instructions](../build/README.md).

## Source-level limits

Image identity does not recover exact local names, helper spelling, file names or header organization. Equivalent source expressions
can generate the same bytes. Record layouts are constrained by their accesses without revealing every member's original type or purpose.
Code that the original programs contain but never call or read is reconstructed only as far as the evidence goes; these places are
marked in the source and listed in [Reconstruction notes](RECONSTRUCTION_NOTES.md). The two originals were built from two revisions
of the source; `src/` holds the revision of the 32-bit program, `build/x64_revision.patch` the differences of the 64-bit one, listed there as well. Names are explained in
[Inferred names](INFERRED_NAMES.md), the organization in [Source layout](SOURCE_LAYOUT.md).

Defects of the original tools are part of the target and are reproduced, not fixed. No runtime testing or correction of original
behaviour is claimed.
