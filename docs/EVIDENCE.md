# Evidence

The reconstruction is checked against two binaries of the Call of Duty 2 mod tools: the original `cod2rad.exe` (32-bit, linked
2006-01-14, 401,408 bytes) and `cod2rad64.exe` (64-bit, linked 2006-01-13, 533,504 bytes). Everything else below informed names,
types, file organization and code shape; it never replaced the byte comparison.

## The targets themselves

- Machine code, relocations, data, imports and the Rich header of `cod2rad.exe`: the compiler (Visual C++ 7.1 13.10.3077, Rich
  product entries), the linker version, the import-library ages and the count of objects per compiler mode.
- Strings in the binary: assertion texts with expressions, source paths (`\projects\cod2src\...`) and line numbers, command-line
  options, error and progress messages. Assertion strings fix expression spelling and file names; their line numbers are reproduced.
- The debug directory: PDB path `e:\projects\cod2src\cod2rad\Release\cod2rad.pdb`, which also fixes the original build folder.
- `cod2rad64.exe`: the same program built by the Visual Studio 2005 Beta 2 AMD64 compiler (14.00.50215.44, Rich header and
  embedded manifest), its unwind data, the relative source paths in its assertion strings and its PDB path
  `e:\projects\cod2\bin\cod2rad64.pdb`. Its code shows where the 64-bit build used another revision of the source.

## Published source

- id Software: Quake III Arena (`q3map`, `common`, `qcommon`) and the Return to Castle Wolfenstein and Wolfenstein: Enemy Territory
  source releases. The tool library (`cmdlib`, `bspfile`, `polylib`, `mathlib`, `scriplib`, `threads`, `mutex`), the shared engine
  code (`q_shared`, `q_parse`, `com_files`, `com_memory`) and much of the map-compiler code descend from them; where the binary agrees,
  their text is kept as published.
- GtkRadiant and q3map2, which show later states of the same tool family.
- zlib 1.1.4 and minizip (unzip 0.15).

## Other builds of the same code family

- Call of Duty 2 for Xbox 360: linker maps of several 2005 builds (single player and multiplayer). They name engine functions and
  objects shared with the tool (`universal`, `xanim`, `gfx_d3d`, `script`, `qcommon`).
- Call of Duty 2 for Mac (1.3): debug symbols (STABS) with function names, parameter and local types and structure layouts of the
  shared engine code.
- Call of Duty: World at War mod tools: the 2008 `cod2rad` build with its link map, a later version of this same program. It is the
  main witness for tool-specific function and file names.
- Call of Duty 4 for Xbox 360 (2007): debug information with types, enums and local names of later versions of shared code.
- The Call of Duty 2 map compiler `cod2map.exe` (2006), whose reconstruction shares the `cod2map/`, `common/` and engine files used here.
- The earlier Call of Duty and United Offensive tools (`q3map`, `flare`) and their byte-identical reconstructions, the predecessors of
  this code.

Later builds can differ from the 2006 program. Their evidence was used only where the compiled image agrees with it. Reconstructions
and decompilations by others were not used as evidence.
