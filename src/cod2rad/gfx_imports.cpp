/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - engine services the gfx_d3d image code imports.
===========================================================================
*/
#include "cmdline.h"
#include "../common/q_shared.h"
#include "../src/gfx_d3d/r_image_load_obj.h"

/*
=============
Image_ValidateHeader
=============
*/
bool Image_ValidateHeader( GfxImageFileHeader *imageFile, const char *filepath )
{
	if ( imageFile->tag[0] != 'I' || imageFile->tag[1] != 'W' || imageFile->tag[2] != 'i' )
	{
		Com_Printf( "^1ERROR: image '%s' is not a PC IW image\n", filepath );
		return false;
	}
	if ( imageFile->version != 5 )
	{
		Com_Printf( "^1ERROR: image '%s' is version %i but should be version %i\n", filepath, imageFile->version, 5 );
		return false;
	}
	return true;
}

/*
=============
R_Error
=============
*/
void R_Error( errorParm_t code, const char *fmt, ... )
{
	char text[1024];
	va_list ap;

	va_start( ap, fmt );
	_vsnprintf( text, sizeof( text ) - 1, fmt, ap );
	va_end( ap );
	text[sizeof( text ) - 1] = 0;
	Com_Error( code, "%s", text );
}
