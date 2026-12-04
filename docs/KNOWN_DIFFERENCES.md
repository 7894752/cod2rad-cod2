# Known differences and limits

The verified stamped image has **zero differing, added or missing bytes** compared with the original `cod2rad.exe` from the
Call of Duty 2 mod tools: **401,408 bytes**, SHA-256 `6d335d7eaa8bc4e981f924bc6d9672f3e662d2f93295a1ba70a4e88faed3bdba`.
All **553 project functions** pass complete-body byte and relocation checks; the C runtime and zlib are counted separately.
The manifest's 61 translation units link normally, in the recorded order, without forced or duplicate symbols.

## Metadata that changes with each link

The ordinary linked image receives a fresh link timestamp and CodeView identity. `--identical` keeps that ordinary image and writes a
separate `cod2rad_identical.exe` with the recorded values:

| Field | Original value |
| --- | --- |
| COFF and debug timestamps | 1137206884 / `0x43C86664` (2006-01-14) |
| RSDS GUID bytes | `f22da1ee85e86145afaff509eacbc7a0` |
| PDB age | 5 |
| PE checksum | 0 in the original and in the ordinary link (not set by this linker configuration) |

The original PDB path, `e:\projects\cod2src\cod2rad\Release\cod2rad.pdb`, is given to the linker (`/PDBALTPATH`). The stamp changes
only the timestamps and the RSDS GUID/age. Headers, sections, instructions, constants, initialized data, imports, padding and the Rich
table otherwise come from ordinary compilation and linking.

## Repeat the comparison

```text
python -I build/build.py --vc7 <Vc7> --link-sdk <import-libraries> --strict-sources --identical
python -I build/stamp_meta.py extract --input <original-exe>
```

Require the full hash above and the final line `IDENTICAL (literal SHA-256)`. The second command prints the original's metadata fields
for comparison with the manifest. Neither command executes the resulting program. See [build instructions](../build/README.md).

## Source-level limits

Image identity does not recover exact local names, helper spelling, file names or header organization. Equivalent source expressions
can generate the same bytes. Record layouts are constrained by their accesses without revealing every member's original type or purpose.
Code that the original program contains but never calls or reads is reconstructed only as far as the evidence goes; these places are
marked in the source and listed in [Reconstruction notes](RECONSTRUCTION_NOTES.md). Names are explained in
[Inferred names](INFERRED_NAMES.md), the organization in [Source layout](SOURCE_LAYOUT.md).

Defects of the original tool are part of the target and are reproduced, not fixed. No runtime testing or correction of original
behaviour is claimed.
