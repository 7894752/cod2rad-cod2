extern "C" {
#include "../common/cmdlib.h"
#include "../common/mathlib.h"
#include "../src/qcommon/qfiles.h"
#include "shaders.h"
}
#include "../common/q_shared.h"
#include "../src/gfx_d3d/r_image_load_obj.h"
#include "../src/universal/assertive.h"
#include "../src/universal/surfaceflags.h"
#include "../common/targetplatform.h"
#include "../src/universal/com_memory.h"
#include "../src/universal/com_math.h"

#define	MAX_SHADER_INFO		4096
#define MATERIAL_TOOLFLAG_CENTER_TEXCOORDS	0x80
#define MATERIAL_TOOLFLAG_OCCLUDER	1

typedef struct MaterialInfoObj_s {
#ifdef _WIN64
	unsigned int	nameOffset;
	unsigned int	refImageNameOffset;
#else
	const char		*name;
	const char		*refImageName;
#endif
	unsigned short	hashIndex;
	unsigned short	sortedIndex;
	unsigned char	gameFlags;
	unsigned char	sortKey;
	unsigned char	textureAtlasRowCount;
	unsigned char	textureAtlasColumnCount;
	float			maxDeformMove;
	unsigned char	deformFlags;
	unsigned char	usage;
	unsigned short	toolFlags;
	unsigned int	locale;
	unsigned short	autoTexScaleWidth;
	unsigned short	autoTexScaleHeight;
	float			tessSize;
	int				surfaceFlags;
	int				contents;
} MaterialInfoObj;

static shaderInfo_t	shaderInfo[MAX_SHADER_INFO];
static int			numShaderInfo;
/* This unreferenced global is retained in .bss and affects data layout. */
#line 42
MaterialInfoObj		materialFile; /* Name is a recorded guess. */

float				defaultSubdivisions = 0;
extern "C" int	FS_ReadFile( const char *qpath, void **buffer );
extern "C" void	FS_FreeFile( void *buffer );
float	LittleFloatRead_Util( int l );

/*
===============
ShaderInfoForShaderNoCreate
===============
*/
shaderInfo_t *ShaderInfoForShaderNoCreate( const char *shader ) {
	int		i;

	for ( i = 0 ; i < numShaderInfo ; i++ ) {
		if ( !strcmp( shader, shaderInfo[i].shader ) ) {
			return &shaderInfo[i];
		}
	}
	return NULL;
}

/*
===============
SwapMaterialFile
===============
*/
#line 68
void SwapMaterialFile( MaterialInfoObj *info ) {
	assert( info );

	Swap_InitBigEndian();
	info->hashIndex = LittleShort_Util( info->hashIndex );
	info->sortedIndex = LittleShort_Util( info->sortedIndex );
	info->locale = LittleLong_Util( info->locale );
	info->toolFlags = LittleShort_Util( info->toolFlags );
	info->maxDeformMove = LittleFloatRead_Util( *(int *)&info->maxDeformMove );
	info->autoTexScaleWidth = LittleShort_Util( info->autoTexScaleWidth );
	info->autoTexScaleHeight = LittleShort_Util( info->autoTexScaleHeight );
	info->tessSize = LittleFloatRead_Util( FloatAsInt( &info->tessSize ) );
	info->surfaceFlags = LittleLong_Util( info->surfaceFlags );
	info->contents = LittleLong_Util( info->contents );
	Swap_Init();
}

/*
===============
AlphaMaskForMaterial
===============
*/
static unsigned char *AlphaMaskForMaterial( const MaterialInfoObj *info, int *width, int *height ) {
	int			invert;
	int			threshold;
	GfxRawImage	image;
	int			bytes;
	unsigned char	*mask;
	int			pixel;

	switch ( info->toolFlags & 0x70 ) {
	case 0x30:
		invert = 0;
		threshold = 1;
		break;
	case 0x40:
		invert = 0;
		threshold = 128;
		break;
	case 0x50:
		invert = 255;
		threshold = 128;
		break;
	default:
		return NULL;
	}

#ifdef _WIN64
	Image_GetRawPixels( (const char *)info + info->refImageNameOffset, &image );
#else
	Image_GetRawPixels( info->refImageName, &image );
#endif
	if ( !image.pixels ) {
		return NULL;
	}

	if ( width ) {
		*width = image.width;
	}
	if ( height ) {
		*height = image.height;
	}

	bytes = ( image.width * image.height + 7 ) >> 3;
	mask = (unsigned char *)::operator new( bytes );
	if ( !mask ) {
		Error( "Couldn't allocate %i bytes for an alpha mask\n", bytes );
	}
	memset( mask, 0, bytes );
	for ( pixel = 0; pixel < image.width * image.height; pixel++ ) {
		if ( ( invert ^ image.pixels[pixel].a ) >= threshold ) {
			mask[pixel >> 3] |= 1 << ( pixel & 7 );
		}
	}

	Z_FreeInternal( image.pixels );
	return mask;
}

/*
===============
ShaderInfoForShader
===============
*/
#line 152
shaderInfo_t *ShaderInfoForShader( const char *shader ) {
	shaderInfo_t	*si;
	char			filename[MAX_OS_PATH];
	MaterialInfoObj	*info;

	si = ShaderInfoForShaderNoCreate( shader );
	if ( si ) {
		return si;
	}

	si = &shaderInfo[numShaderInfo];
	numShaderInfo++;

	assert( targetPlatform );
	assert( targetPlatform->materialDirectory );
	assert( targetPlatform->materialDirectory[0] );
	sprintf( filename, "%s/%s", targetPlatform->materialDirectory, shader );
	if ( FS_ReadFile( filename, (void **)&info ) < 0 ) {
		if ( !strcmp( shader, "$default" ) ) {
			Error( "Cannot find material '$default'" );
		}
		return ShaderInfoForShader( "$default" );
	}

	if ( !targetPlatform->littleEndian ) {
		SwapMaterialFile( info );
	}
#ifndef _WIN64
	info->name += (int)info;
	info->refImageName += (int)info;
#endif

	strcpy( si->shader, shader );
	si->surfaceFlags = info->surfaceFlags;
	si->contents = info->contents;
	si->toolFlags = info->toolFlags;
	si->hasLightmap = ( info->gameFlags >> 1 ) & 1;
	si->isOccluder = info->toolFlags & MATERIAL_TOOLFLAG_OCCLUDER;
	si->subdivisions = info->tessSize;
	if ( si->subdivisions == 0 ) {
		si->subdivisions = defaultSubdivisions;
	}
	si->smoothingGroup = 0;
	si->centerTexCoords = ( info->toolFlags & MATERIAL_TOOLFLAG_CENTER_TEXCOORDS ) != 0;
	si->noDraw = ( si->surfaceFlags & SURF_NODRAW ) != 0;
	si->noLightmapMerge = ( info->contents & CONTENTS_NONCOLLIDING ) || ( info->toolFlags & 0x70 ) == 0x20;
	si->width = info->autoTexScaleWidth;
	si->height = info->autoTexScaleHeight;
	si->alphaMask = AlphaMaskForMaterial( info, &si->width, &si->height );

	FS_FreeFile( info );

	return si;
}
