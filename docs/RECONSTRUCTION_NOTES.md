# Reconstruction notes

What the byte comparison proves, what it leaves open, and which source forms were kept for a recorded reason.

## What is proven

Every project function compiles with the original compiler and flags to the original instruction bytes, relocation targets, jump
tables and exception-handling data, and the complete linked image equals the original byte for byte apart from the stamped metadata
(see [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)). That fixes the program's behaviour, data layout, the order of functions and data
inside each object and the order of the objects themselves.

## What is a choice

Byte identity does not prove the source text. Many spellings compile to the same instructions: local variable names, the order of
some declarations, whether a helper is a macro or an inline function, comments and blank lines. Where evidence exists (published
Quake-family source, assertion strings in the binary, symbols of related builds) the source follows it; otherwise the most ordinary
form that reproduces the bytes was chosen. Assertion line numbers are part of the image; the source reproduces them with `#line`
directives where the reconstructed text does not have the original line count.

The source was reviewed against a fixed standard: no `volatile` or forced-inlining tricks, no inline assembly beyond the rounding
helpers below, no invented helper functions or casts that exist only to steer the compiler, one definition per name. Each place that
looks unusual but stays is listed below with its reason.

## Build facts that shape the code

- Visual C++ 7.1 13.10.3077, `/O2 /Ob2 /Oy- /GF /Gy /MT /GS /G7`, C++ with `/EHsc` for the C++ units, no whole-program optimization.
- The source tree is compiled from `e:\projects\cod2src` with the original relative and drive-less paths, because the paths appear
  in assertion strings and the debug directory.
- Objects are linked in the original order, including five units without code; the import libraries are of the ages the original
  Rich header records.

## Dead-code reconstructions

The original contains code that nothing in the program calls or reads (functions kept by the linker, data left in an object).
Where the surviving evidence does not recover such code, the source carries a minimal documented reconstruction that compiles to
the same bytes, marked in place with "Dead-code reconstruction (not original source)". Each one is listed here with its own note:

- `src/common/bspfile.c` line 401: legacy disk-light endian conversion. Existing dlight_t and numLights/lights declarations retain this format. Original CoDMP R_LoadLights consumes 72-byte records with the corresponding 32-bit fields. The discarded helper identity and membership here are inferred.
- `src/cod2rad/compile.cpp` line 84: The complete direction-weight converter and hemisphere sampler below follow original CoD4 cod4rad x86/x64 native bodies. Function/local names and the CoD2 compile.cpp placement are reconstructed; their original spellings and CoD2 tool membership are not recovered. The four directions agree with surfaceBasis above. Literal spellings reproduce the observed float values.
- `src/cod2rad/harmonics.cpp` line 2: see the comment in place.
- `src/cod2rad/harmonics.cpp` line 181: see the comment in place.
- `src/common/mutex.c` line 1: Complete published Quake III tools mutex provider. Its presence as an unused cod2rad project unit is a reconstruction hypothesis. Function order is inferred; each complete donor function body and declaration is preserved.
- `src/src/xanim/dobj.cpp` line 24: Complete original CoD2 Mac and paired Xbox SP g_empty lifecycle. Tool membership is inferred; no new state or caller is introduced.
- `src/src/xanim/dobj.cpp` line 278: Original bodies and sibling assertion contracts corroborate the hierarchy and status routines. Earlier shared literals support inferred inclusion here; the nonprofiling form is reconstructed.
- `src/src/xanim/dobj.cpp` line 1030: Complete original CoD2 Xbox SP clone/free family, corroborated by the Mac free body. Tool membership and nonprofiling spelling are inferred.
- `src/src/xanim/dobj.cpp` line 1085: Complete original CoD2 Xbox SP creation-parameter extraction, including all six original assertion contracts. Tool inclusion is inferred.
- `src/src/xanim/dobj.cpp` line 1138: see the comment in place.
- `src/src/xanim/dobj.cpp` line 1216: Original CoD2 Mac bodies and paired Xbox SP assertions establish this complete model/bounds accessor interval. Tool membership is inferred.
- `src/src/xanim/dobj.cpp` line 1290: The complete rotation/translation index setters and their assertion contracts are reconstructed from the original CoD2 Xbox SP dobj.cpp object. These unused procedures are discarded by the tool link; their source inclusion is inferred.
- `src/src/xanim/dobj.cpp` line 1296: Original CoD2 Mac bodies and paired Xbox SP assertion contracts.
- `src/src/xanim/dobj.cpp` line 1383: Complete original CoD2 Mac surface-count helper with paired Xbox assertion.
- `src/src/xanim/dobj.cpp` line 1518: Original CoD2 Xbox SP assertion strings and body, with Mac body corroboration.
- `src/src/xanim/dobj.cpp` line 1570: Original type records preserve the trace result layout; original function bodies corroborate the inverse transform. Their inclusion here is inferred. struct DObjTrace_s
- `src/src/xanim/dobj.cpp` line 1598: Original bodies and sibling diagnostics corroborate this nonprofiling line trace. Inclusion here is inferred from shared constant placement.
- `src/src/xanim/dobj.cpp` line 1872: Complete original CoD2 Mac and paired Xbox SP geometry-trace helper. The shared trace_t declaration is provided by xmodel.h.
- `src/src/xanim/dobj.cpp` line 2075: Original CoD2 Mac and paired Xbox SP tree and bone-count accessors.
- `src/src/xanim/dobj.cpp` line 2097: Complete original CoD2 Mac/Xbox contents, local-tag, and model setters. FastSinCos and vec3_origin use the existing ordinary com_math provider. Source inclusion, nonprofiling syntax, and placement are inferred.
- `src/src/script/scr_memorytree.cpp` line 95: see the comment in place.
- `src/src/script/scr_memorytree.cpp` line 134: see the comment in place.
- `src/src/script/scr_stringlist.cpp` line 92: see the comment in place.
- `src/src/script/scr_stringlist.cpp` line 155: This complete ordinary game string API population is named by the paired CoD2 Xbox maps. The source contracts, local types, constant arguments and array dimensions are corroborated by the complete CoD2 Mac native bodies and unit 57 STABS. Paired Xbox SP diagnostics preserve stringValue (194), sys == SCR_SYS_GAME (1061), user (1100), from/to (1142/1143), count (1230). PC bodies omit console profiling/critical sections and the separate debug
- `src/src/script/scr_stringlist.cpp` line 174: see the comment in place.
- `src/src/script/scr_stringlist.cpp` line 342: see the comment in place.
- `src/src/script/scr_stringlist.cpp` line 392: Paired CoD2 SP Xbox SL_IsLowercaseString checks stringValue at source line 434, then compares each original byte with the char result of tolower. This complete provider has no separate debug accounting or global state.
- `src/src/script/scr_stringlist.cpp` line 633: see the comment in place.
- `src/src/script/scr_stringlist.cpp` line 788: see the comment in place.
- `src/src/script/scr_stringlist.cpp` line 887: The paired CoD2 SP Xbox map and complete bodies identify this ownership family. Source diagnostics are from that build: user at 1100 and from/to at 1142/1143. Mac SL_ShutdownSystem establishes the PC hash walk without console critical sections or the separate script-debug reference registry. All of these game interfaces are dead in cod2rad.
- `src/src/script/scr_stringlist.cpp` line 1028: The paired CoD2 SP Xbox map and complete bodies preserve the canonical filename family, including count at source line 1230. Original CoD2 Mac unit 57 records the unsigned c local, the 1024-byte buffer and this error format. Nothing in cod2rad calls this family.
- `src/src/xanim/xmodel.cpp` line 14: Fallback model storage, corroborated by original type records and sibling symbols. The source declaration and inclusion here are inferred. struct XModelDefault
- `src/src/xanim/xmodel.cpp` line 32: Optimization-state setter corroborated by a sibling implementation. The local state declaration and its inclusion here are inferred.
- `src/src/xanim/xmodel.cpp` line 175: Original function records and sibling diagnostics corroborate the line trace and local transforms. Their inclusion here is inferred from shared constant placement; these functions are discarded from the tool.
- `src/src/xanim/xmodel.cpp` line 297: see the comment in place.
- `src/src/xanim/xmodel_load_obj.cpp` line 657: Reconstructed from the complete original CoD2 Mac PPC and i386 routine in xanim/xmodel_load_obj.cpp. Its inclusion in cod2rad is inferred; the original Windows declaration and the inner component-loop local name are not preserved.
- `src/src/xanim/xmodel_utils.cpp` line 31: The original game utility unit defines these accessors before the surface accessor. Its checks share the utility file name with the live surface checks.
- `src/src/xanim/xmodel_utils.cpp` line 80: The original game utility unit also defines these accessors and the test-LOD setter. The base-pose accessor translates an offset in skeletal matrices into an offset in animation matrices; the original checks do not round that offset.
- `src/common/threads.c` line 2: Published thread provider; its thread-wait import affects import order even when its functions are discarded. Inclusion and procedure order are inferred, and the recursion guard uses external linkage.
- `src/src/universal/com_memory.cpp` line 242: Published page-touch routine, corroborated by original memory-access bounds and checksum output. Its inclusion here is inferred.
- `src/src/universal/com_memory.cpp` line 929: A sibling executable preserves these five debug-memory wrapper bodies. Original symbols corroborate their allocator interface; inclusion here is inferred.
- `src/src/universal/com_shared.cpp` line 173: Original function and type records corroborate this published clock routine and its calendar structure. Its inclusion here is inferred.
- `src/src/win32/win_shared.cpp` line 27: Verbatim Q3 win32/win_shared.c:41-54. Original CoD2 Mac win_shared.cpp
- `src/src/universal/com_math.h` line 36: The original Xbox SIGN(float) selects +1 or -1. The Mac selector is attributed to com_math.h:45 inside DObjTraceline; the exact C spelling and definition line are unrecovered. This form keeps the existing PC I_fsel comparison, including its unordered-input behavior. __inline float SIGN( float f )

## Reviewed constructs that stay

A standards check runs over the whole source and refuses machine-shaped constructs. These 17 places are kept, each with the
reason recorded in review:

- `src/common/cmdlib.h` (compiler pragma, `pragma intrinsic`): published Quake-family code: Q3 common/cmdlib.h:49 #pragma intrinsic( memset, memcpy )
- `src/src/universal/com_math.cpp` (compiler pragma, `pragma optimize`): published Quake-family code: Q3 common/mathlib.c:30 #pragma optimize( "p", on )
- `src/common/q_round.h` (inline assembly, `__asm`): measured VC7 necessity: FloorToInt / RoundToInt / CeilToInt are hand x87 sequences (fld qword bias -> local; fld value; fsub|fadd qword local; fistp) that round with the current FPU control word; VC7.1 converts float->int only through __ftol2 (no /QIfist), so no C spelling emits fistp (same proof as the registered com_math.h ftol entry). Original cod2rad, all inlined into accepted functions: FloorToInt = fsub 0.49999999906867743 (9 sites, e.g. ForEachAreaInTriangle 0x40B20B, GetLightingSample 0x40DF9A), CeilToInt = fadd 0.49999999906867743 (ForEachAreaInTriangle 0x40B241/0x40B267), RoundToInt = fadd 2^-30 (PickAabbSplitPlane 0x4016E9); scan: Same helper family and exception in the predecessor UO q3map (common/q_round.h, original UO 0x412BE0 / 0x414B30 / 0x41FE00).
- `src/cod2map/vis.h` (duplicate definition, `ON_EPSILON`): Published Quake III layout kept: q3map/vis.h:32 defines ON_EPSILON 0.1 for the vis tool and common/polylib.h:32-34 guards its own ON_EPSILON 0.1 with #ifndef so a tool header can tighten it ("you can define on_epsilon in the makefile as tighter"). CoD keeps both (vis.h 0.1f); merging them would change the vis value type and the guard semantics.
- `src/cod2map/vis.h` (duplicate definition, `MAX_POINTS_ON_WINDING`): Published Quake III duplicate kept: q3map/vis.h:48 and common/polylib.h:29 each define MAX_POINTS_ON_WINDING (64); CoD raised both to 1024 consistently. Donor-verbatim structure, identical values, no steering role.
- `src/common/threads.c` (duplicate definition, `USED`): Published Quake III per-platform pattern kept: common/threads.c and common/mutex.c each #define USED inside every platform section and test #ifndef USED for the fallback (3 definitions per file in Q3). File-local marker macros, not a shared type.
- `src/cod2map/qbsp.h` (reviewed form, `outbase[32]`): Donor-verbatim Q3 q3map/qbsp.h:219 "extern char outbase[32];" - an output base-name buffer, not MAX_KEY/MAX_PATCH_SIZE.
- `src/cod2rad/cmdline.h` (reviewed form, `baseGame[64]`): Game directory name buffer, only ever filled by strcpy(options.baseGame, "main") (cmdline.cpp:64) and never bounded by a constant; nothing ties it to MAX_QPATH, and MAX_RAD_LIGHT_DEFS / MAX_SEPERATORS are unrelated counts. Plain buffer size kept.
- `src/common/bspfile.c` (reviewed form, `b3 = ( l >> 16 ) & 255`): Byte-swap shift count (bit offset of the byte being extracted), not a contents/surface flag or any other named constant; the published Q3/RTCW q_shared.c LongSwap/Long64Swap extract bytes the same way.
- `src/common/bspfile.c` (reviewed form, `while (s >= e && *s <= 32)`): Donor-verbatim Q3 common/bspfile.c:366 (StripTrailing): 32 is the ASCII space bound for whitespace, not MAX_KEY/MAX_PATCH_SIZE.
- `src/common/threads.c` (reviewed form, `numthreads > 32`): Donor-verbatim Q3 common/threads.c:120 thread-count clamp "if (numthreads < 1 || numthreads > 32)"; not MAX_KEY/MAX_PATCH_SIZE.
- `src/libs/cmdlib/cmdlib.cpp` (reviewed form, `char    temp[128];`): Donor-verbatim Q3 common/cmdlib.c:811 (DefaultPath) local path buffer; not MAX_PORTALS_ON_LEAF.
- `src/libs/cmdlib/cmdlib.cpp` (reviewed form, `char text[4096];`): Donor-verbatim Q3 common/cmdlib.c:180 (_printf) message buffer; not a BSP lump limit.
- `src/src/universal/q_shared.cpp` (reviewed form, `b3 = ( l >> 16 ) & 255;`): Byte-swap shift count (bit offset of the byte being extracted), not a contents/surface flag or any other named constant; the published Q3/RTCW q_shared.c LongSwap/Long64Swap extract bytes the same way.
- `src/src/universal/q_shared.cpp` (reviewed form, `b5 = ( l >> 32 ) & 255;`): Byte-swap shift count (bit offset of the byte being extracted), not a contents/surface flag or any other named constant; the published Q3/RTCW q_shared.c LongSwap/Long64Swap extract bytes the same way.
- `src/src/universal/q_shared.cpp` (reviewed form, `c >= 0x20 && c <= 0x7E`): Donor-verbatim Q3 q_shared.c:658/859 printable-ASCII range test (Q_CleanStr / Q_PrintStrlen); not CONTENTS_WATER/SURF_NOMARKS.
- `src/src/universal/com_files.cpp` (overloaded name, `GetBspExtension`): two real functions in different linkage, not one function defined twice: common/bspfile.c GetBspExtension is the C tool function (live, 0x004062F0); src/universal/com_files.cpp is the shared CoD2 game-tree file, whose C++ GetBspExtension (gfx_driver based) is unreferenced in this tool and removed by the linker. CoD2 Xbox 360 linker maps name it in com_files.obj (Oct 09 2005 CoD2MP.map 0004:0021b1c0 ?GetBspExtension@@YAPBDXZ; cod2_704 CoD2MP.map 0003:00215a00), so the game file carried it.
