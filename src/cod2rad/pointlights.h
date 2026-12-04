/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - point and spot lights.
===========================================================================
*/
#ifndef POINTLIGHTS_H
#define POINTLIGHTS_H

#include "../src/gfx_d3d/r_image_load_obj.h"

enum GfxLightType
{
	GFX_LIGHT_TYPE_NONE,
	GFX_LIGHT_TYPE_DIR,
	GFX_LIGHT_TYPE_POINT,
};

struct RadLightDef
{
	const char *name;
	int type;
	GfxRawImage cookie;
	GfxRawImage falloff;
};

struct RadPointLight
{
	float origin[3];
	float radius;
	float distanceScale;
	float color[3];
	RadLightDef *def;
	bool isSpot;
	float direction[3];
	float cosOuter;
	float coneScale;
	float coneBias;
	int exponent;
};

#define MAX_RAD_LIGHT_DEFS 64
#define MAX_RAD_POINT_LIGHTS 2048

struct _plGlob
{
	int defCount;
	RadLightDef defs[MAX_RAD_LIGHT_DEFS];
	int lightCount;
	RadPointLight lights[MAX_RAD_POINT_LIGHTS];
};

extern _plGlob pointLightGlob;

void AddPointLight( const float origin[3], float radius, const float color[3], const char *defName );
void AddSpotLight( const float origin[3], float radius, const float color[3], const char *defName,
				   const float direction[3], float cosOuter, float cosInner, int exponent );
int GetPointLightCount( void );
int PointLightEvaluatePoint( int thread, int lightIndex, const float point[3], const float normal[3],
							 float direction[3], float color[3], float *cosAngle );

#endif
