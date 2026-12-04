/*
===========================================================================
Target platform selection.
===========================================================================
*/

#ifndef __TARGETPLATFORM_H__
#define __TARGETPLATFORM_H__

enum
{
	PLATFORM_XENON,
	PLATFORM_PC,
	PLATFORM_COUNT
};

typedef struct TargetPlatformInfo
{
	int platformId;
	const char *cmdlineSwitch;
	int littleEndian;
	const char *dirName;
	const char *materialDirectory;
} TargetPlatformInfo;

#ifdef __cplusplus
extern "C" {
#endif

extern const TargetPlatformInfo *targetPlatform;

const TargetPlatformInfo *GetPlatformInfo( int platformId );
int SetTargetPlatform( const char *cmdlineSwitch );
const TargetPlatformInfo *FindPlatformInfo( int platformId );
void PrintPlatformList( void );
int CheckTargetPlatformSet( void );

#ifdef __cplusplus
}
#endif

#endif
