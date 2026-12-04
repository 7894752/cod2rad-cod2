# Inferred names

Every function of the program has a name in this source. Where a related original build of the same code family records the
name, that spelling is used; the binary itself carries no symbol table. The table counts the witness used for each of the
594 identified functions (553 project functions plus the identified runtime and library functions):

| Witness | Functions |
| --- | ---: |
| CoD: World at War cod2rad link map (2008) | 202 |
| CoD2 Mac 1.3 debug symbols (STABS) | 130 |
| published Quake III / RTCW / ET / GtkRadiant / zlib source | 95 |
| CoD2 Xbox 360 linker maps (2005) | 82 |
| descriptive (no witness) | 81 |
| compiler-generated | 3 |
| a string in cod2rad.exe | 1 |

A spelling found in a sibling build (for example the World at War version of the same tool) is evidence for the name, not
proof that the 2006 CoD2 binary used it. Names from the published sources follow those sources exactly.

## Descriptive names (81 functions)

No original build that was available records these functions. Their names describe what the code does, in the style of the
surrounding Quake / Call of Duty code:

| Function | Address | Source file |
| --- | --- | --- |
| `ShaderInfoForShaderNoCreate` | `0x00411670` | `src/cod2map/materials.cpp` |
| `SwapMaterialFile` | `0x004116F0` | `src/cod2map/materials.cpp` |
| `ShaderInfoForShader` | `0x004118F0` | `src/cod2map/materials.cpp` |
| `PCL_BounceFraction` | `0x00406F20` | `src/cod2rad/cmdline.cpp` |
| `GatherSurfaceIncidentEnergyForCoincidentLight` | `0x004078D0` | `src/cod2rad/compile.cpp` |
| `AllocLightTransportBlock` | `0x00407940` | `src/cod2rad/compile.cpp` |
| `AddLightTransport` | `0x004079D0` | `src/cod2rad/compile.cpp` |
| `ClearLightTransports` | `0x00407BF0` | `src/cod2rad/compile.cpp` |
| `GetSampleUnscatteredLuminance` | `0x00407CA0` | `src/cod2rad/compile.cpp` |
| `AddBouncedLight` | `0x00408610` | `src/cod2rad/compile.cpp` |
| `BounceLightFromSample` | `0x00408840` | `src/cod2rad/compile.cpp` |
| `AddBouncedLightToLightmap` | `0x00408C10` | `src/cod2rad/compile.cpp` |
| `FreeLightTransports` | `0x00408CC0` | `src/cod2rad/compile.cpp` |
| `GetTriangleTexCoords` | `0x00409AF0` | `src/cod2rad/geometry.cpp` |
| `IntersectSegmentWithTriangle` | `0x00409D10` | `src/cod2rad/geometry.cpp` |
| `TraceTriangleIsClear` | `0x00409E40` | `src/cod2rad/geometry.cpp` |
| `TraceLeafTrianglesAreClear` | `0x00409EC0` | `src/cod2rad/geometry.cpp` |
| `TraceWalkIsClear_r` | `0x0040A070` | `src/cod2rad/geometry.cpp` |
| `TraceWorldIsClear` | `0x0040A260` | `src/cod2rad/geometry.cpp` |
| `GetTriangleSplitCost` | `0x0040A400` | `src/cod2rad/geometry.cpp` |
| `CompareGridSamplePoints` | `0x0040CB90` | `src/cod2rad/lightgrid.cpp` |
| `IsPointBelowMap` | `0x0040CEC0` | `src/cod2rad/lightgrid.cpp` |
| `AddLightGridEntry` | `0x0040D340` | `src/cod2rad/lightgrid.cpp` |
| `GatherLightingForGridPoint` | `0x0040D740` | `src/cod2rad/lightgrid.cpp` |
| `SetLightGridColors` | `0x0040D8F0` | `src/cod2rad/lightgrid.cpp` |
| `CompareLightGridEntries` | `0x0040DBF0` | `src/cod2rad/lightgrid.cpp` |
| `SetupGridTraceDirections` | `0x0040DC10` | `src/cod2rad/lightgrid.cpp` |
| `PerLightmapCallbackWrapper` | `0x0040E2B0` | `src/cod2rad/lighting.cpp` |
| `ForEachLightmap` | `0x0040E310` | `src/cod2rad/lighting.cpp` |
| `GetSampleSecondaryColor` | `0x0040E590` | `src/cod2rad/lighting.cpp` |
| `GammaCorrectPrimaryVisibility` | `0x0040E7F0` | `src/cod2rad/lighting.cpp` |
| `EncodeGammaCorrectedFloatInByte` | `0x0040EFF0` | `src/cod2rad/lighting.cpp` |
| `InitBleedingSamples` | `0x0040F250` | `src/cod2rad/lighting.cpp` |
| `FixLightmapBleeding` | `0x0040F3F0` | `src/cod2rad/lighting.cpp` |
| `Lmap_GetAveragePrimaryVisibility` | `0x0040F410` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_GetSampleAreaX2_Secondary` | `0x0040F690` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_GetSampleAreaX2_Primary` | `0x0040F6B0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_SetUnusedPrimaryVisibility` | `0x0040F6F0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_AddUnusedPrimaryVisibility` | `0x0040F750` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_ScaleUnusedPrimaryVisibility` | `0x0040F7B0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_CopySample_Secondary` | `0x0040F810` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_CopySample_Primary` | `0x0040F870` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_ScaleSample_Secondary` | `0x0040F8D0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_ScaleSample_Primary` | `0x0040F940` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_AddWeightedSample_Secondary` | `0x0040F9A0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_AddWeightedSample_Primary` | `0x0040FA50` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_BleedLightmap` | `0x0040FAF0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_FixUnusedSubsamples` | `0x0040FD70` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_FixBleedingForLightmap` | `0x0040FDC0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Lmap_FixBilinearBleeding` | `0x004100A0` | `src/cod2rad/lightmap_bleed.cpp` |
| `Map_IntForKey` | `0x00410B40` | `src/cod2rad/mapio.cpp` |
| `SwapShortBlock` | `0x00402250` | `src/common/bspfile.c` |
| `SwapShadowAabbTrees` | `0x00402300` | `src/common/bspfile.c` |
| `SwapMaterials` | `0x00402450` | `src/common/bspfile.c` |
| `SwapTriangleSoups` | `0x00402520` | `src/common/bspfile.c` |
| `SwapOccluders` | `0x00402610` | `src/common/bspfile.c` |
| `SwapCollisionPartitions` | `0x00402710` | `src/common/bspfile.c` |
| `SwapCollisionAabbs` | `0x004027F0` | `src/common/bspfile.c` |
| `SwapLightGridEntries` | `0x00402900` | `src/common/bspfile.c` |
| `SwapPathData` | `0x004029C0` | `src/common/bspfile.c` |
| `GetBspExtension` | `0x004062F0` | `src/common/bspfile.c` |
| `GetPolyExtension` | `0x00406340` | `src/common/bspfile.c` |
| `CollVec_ComputePlane` | `0x00407560` | `src/common/collvec.cpp` |
| `CollVec_ComputeTrianglePlanes` | `0x00407670` | `src/common/collvec.cpp` |
| `SetTargetPlatform` | `0x004140A0` | `src/common/targetplatform.cpp` |
| `CheckTargetPlatformSet` | `0x00414170` | `src/common/targetplatform.cpp` |
| `Error` | `0x004063B0` | `src/libs/cmdlib/cmdlib.cpp` |
| `PreviousPathComponent` | `0x00406660` | `src/libs/cmdlib/cmdlib.cpp` |
| `FS_InitToolFilesystem` | `0x004069B0` | `src/libs/cmdlib/cmdlib_fs.cpp` |
| `ReadBlend` | `0x00417DA0` | `src/src/gfx_d3d/r_xsurface_load_obj.cpp` |
| `??1MapFileInfo@@QAE@XZ` | `0x0041C640` | `src/src/universal/assertive.cpp` |
| `OutOfMemory` | `0x0041CA60` | `src/src/universal/assertive.cpp` |
| `??0StringInfo@@QAE@PBDHPAU0@@Z` | `0x0041CA80` | `src/src/universal/assertive.cpp` |
| `Sys_Mkdir` | `0x004259E0` | `src/src/win32/win_shared.cpp` |
| `Sys_DefaultCDPath` | `0x004259F0` | `src/src/win32/win_shared.cpp` |
| `Sys_ListFilteredFiles` | `0x00425A70` | `src/src/win32/win_shared.cpp` |
| `Sys_ListFiles` | `0x00425C90` | `src/src/win32/win_shared.cpp` |
| `Sys_FreeFileList` | `0x00425EE0` | `src/src/win32/win_shared.cpp` |
| `Sys_DirectoryHasContents` | `0x00425F20` | `src/src/win32/win_shared.cpp` |
| `DObjGetSkelMatrices` | `0x00415890` | `src/src/xanim/dobj.cpp` |
| `XModelLoadSurfaces` | `0x0041C2D0` | `src/src/xanim/xmodel_load_obj.cpp` |

## Data names

Named data definitions and linker-visible data symbols: 1844 compiler-generated, 1001 descriptive (no witness), 154 linked library, 89 published Quake III / RTCW / ET / GtkRadiant / zlib source, 61 CoD2 Mac 1.3 debug symbols (STABS), 35 CoD: World at War cod2rad link map (2008), 26 CoD2 Xbox 360 linker maps (2005), 15 CoD4 Xbox 360 debug information (2007), 1 a string in cod2rad.exe.
Compiler-generated and library symbols keep their generated names. Descriptive data names follow the same rule as functions.
