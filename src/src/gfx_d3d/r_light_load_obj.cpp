/*
===========================================================================
Call of Duty 2 (2005) - light definition images (gfx_d3d), as linked into cod2rad (2006).
===========================================================================
*/
#include <string.h>
#include "../universal/assertive.h"
#include "r_image_load_obj.h"
int marker_r_light_load_obj;
typedef unsigned char byte;

extern "C" int FS_ReadFile( const char *qpath, void **buffer );
extern "C" void FS_FreeFile( void *buffer );
void Image_GetRawPixels( const char *imageName, GfxRawImage *image );

/*
=============
R_GetLightDefImage
=============
*/
static const byte *R_GetLightDefImage( const byte *data, GfxRawImage *image )
{
	const char *name;
	unsigned int length;

	name = (const char *)data + 1;
	length = strlen( name );
	if ( length )
		Image_GetRawPixels( name, image );
	else
		memset( image, 0, sizeof( *image ) );
	return (const byte *)name + length + 1;
}

#line 94
/*
=============
R_GetLightDefImages
=============
*/
bool R_GetLightDefImages( const char *name, int *lightType, GfxRawImage *falloffImage, GfxRawImage *cookieImage )
{
	const char *filename;
	int size;
	void *buffer;
	const byte *data;

	assert( name );
	filename = va( "lights/%s", name );
	size = FS_ReadFile( filename, &buffer );
	if ( size < 0 )
		return false;
	if ( !size )
	{
		FS_FreeFile( buffer );
		return false;
	}
	data = (const byte *)buffer;
	*lightType = data[0];
	data = R_GetLightDefImage( data + 1, cookieImage );
	R_GetLightDefImage( data, falloffImage );
	FS_FreeFile( buffer );
	return true;
}
