/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - point and spot lights.
===========================================================================
*/
#include "cmdline.h"
#include "pointlights.h"
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_round.h"

#include "geometry.h"
#include "lighting.h"
bool TraceStaticModels( const float start[3], const float end[3] );

_plGlob pointLightGlob;

/*
=============
RegisterLightDef
=============
*/
static RadLightDef *RegisterLightDef( const char *name )
{
	int defIndex;
	RadLightDef *def;

	for ( defIndex = 0; defIndex < pointLightGlob.defCount; defIndex++ )
	{
		def = &pointLightGlob.defs[defIndex];
		if ( !stricmp( def->name, name ) )
			return def;
	}

	if ( pointLightGlob.defCount == ARRAY_COUNT( pointLightGlob.defs ) )
		ErrorMsg( "More than %i lightDefs used by all lights combined; can't load '%s'\n", pointLightGlob.defCount, name );

	def = &pointLightGlob.defs[pointLightGlob.defCount];
	if ( !R_GetLightDefImages( name, &def->type, &def->falloff, &def->cookie ) )
		ErrorMsg( "Couldn't get light def images for '%s'\n", name );
	if ( def->falloff.height != 1 )
	{
		ErrorMsg( "Falloff image %s in light def %s has dimensions %ix%i; height should be 1\n",
			def->falloff.name, name, def->falloff.width, def->falloff.height );
	}
	def->name = strdup( name );
	pointLightGlob.defCount++;
	return def;
}

/*
=============
SetUpPointLight
=============
*/
static RadPointLight *SetUpPointLight( const float origin[3], float radius, const float color[3], const char *defName )
{
	RadPointLight *light;

	if ( pointLightGlob.lightCount == ARRAY_COUNT( pointLightGlob.lights ) )
		ErrorMsg( "More than %i lights in map", pointLightGlob.lightCount );

	light = &pointLightGlob.lights[pointLightGlob.lightCount];
	light->def = RegisterLightDef( defName );
	if ( !light->def )
		return 0;
	Vec3Copy( origin, light->origin );
	light->radius = radius;
	light->distanceScale = light->def->falloff.width / radius;
	Vec3Copy( color, light->color );
	DegammaColor( light->color );
	light->isSpot = false;
	pointLightGlob.lightCount++;
	return light;
}

/*
=============
AddPointLight
=============
*/
void AddPointLight( const float origin[3], float radius, const float color[3], const char *defName )
{
	SetUpPointLight( origin, radius, color, defName );
}

/*
=============
AddSpotLight
=============
*/
void AddSpotLight( const float origin[3], float radius, const float color[3], const char *defName,
				   const float direction[3], float cosOuter, float cosInner, int exponent )
{
	RadPointLight *light;

	light = SetUpPointLight( origin, radius, color, defName );
	if ( light )
	{
		light->isSpot = true;
		Vec3Copy( direction, light->direction );
		light->cosOuter = cosOuter;
		light->exponent = exponent;
		light->coneScale = 1.0f / ( cosInner - cosOuter );
		light->coneBias = -( light->coneScale * cosOuter );
	}
}

/*
=============
GetPointLightCount
=============
*/
int GetPointLightCount( void )
{
	return pointLightGlob.lightCount;
}

#line 124
/*
=============
PointLightEvaluatePoint
=============
*/
int PointLightEvaluatePoint( int thread, int lightIndex, const float point[3], const float normal[3],
							 float direction[3], float color[3], float *cosAngle )
{
	RadPointLight *light;
	float delta[3];
	float distanceSq;
	float distance;
	float sample;
	int index;
	float scale;
	float angle;
	float attenuation;
	float ramp;
	int i;
	float start[3];
	int result;
	float frac;
	const GfxRawPixel *pixel;
	float falloff[3];

	assertWithInt( lightIndex >= 0 && lightIndex < pointLightGlob.lightCount, lightIndex );
	light = &pointLightGlob.lights[lightIndex];

	assert( light->def );
	assertWithInt( light->def->type == GFX_LIGHT_TYPE_POINT, light->def->type );

	Vec3Sub( light->origin, point, delta );
	distanceSq = delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2];
	if ( distanceSq > light->radius * light->radius )
		return 0;
	distance = (float)sqrt( distanceSq );
	sample = distance * light->distanceScale - 0.5f;
	index = FloorToInt( sample );
	if ( index == light->def->falloff.width - 1 )
		return 0;

	if ( distance < 0.001f )
	{
		Vec3Clear( direction );
		if ( cosAngle )
			*cosAngle = 1.0f;
		attenuation = 1.0f;
		result = 2;
	}
	else
	{
		scale = 1.0f / distance;
		Vec3Scale( delta, scale, direction );
		if ( normal )
		{
			angle = Vec3Dot( direction, normal );
			if ( angle < 0.0f )
				return 0;
			if ( cosAngle )
				*cosAngle = angle;
		}
		attenuation = 1.0f;
		if ( light->isSpot )
		{
			angle = Vec3Dot( light->direction, direction );
			if ( angle <= light->cosOuter )
				return 0;
			ramp = angle * light->coneScale + light->coneBias;
			if ( ramp < 1.0f )
			{
				for ( i = 0; i < light->exponent; i++ )
					attenuation *= ramp;
			}
		}
		Vec3Mad( point, 0.125f, direction, start );
		if ( !TraceWorldIsClear( thread, start, light->origin ) )
			return 0;
		if ( normal && TraceStaticModels( start, light->origin ) )
			return 0;
		result = 1;
	}

	if ( index < 0 )
	{
		pixel = light->def->falloff.pixels;
		falloff[0] = pixel[0].r * ( 1.0f / 255.0f );
		falloff[1] = pixel[0].g * ( 1.0f / 255.0f );
		falloff[2] = pixel[0].b * ( 1.0f / 255.0f );
	}
	else
	{
		pixel = &light->def->falloff.pixels[index];
		frac = sample - index;
		falloff[0] = ( ( pixel[1].r * frac ) + pixel[0].r * ( 1.0f - frac ) ) * ( 1.0f / 255.0f );
		falloff[1] = ( ( pixel[1].g * frac ) + pixel[0].g * ( 1.0f - frac ) ) * ( 1.0f / 255.0f );
		falloff[2] = ( ( pixel[1].b * frac ) + pixel[0].b * ( 1.0f - frac ) ) * ( 1.0f / 255.0f );
	}
	color[0] = falloff[0] * light->color[0];
	color[1] = falloff[1] * light->color[1];
	color[2] = falloff[2] * light->color[2];
	Vec3Scale( color, attenuation, color );
	return result;
}
