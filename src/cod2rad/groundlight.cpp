/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - ground lighting for static models.
===========================================================================
*/
#include "cmdline.h"
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_shared.h"
extern "C" {
#include "../common/bspfile.h"
}
#include "lighting.h"

struct GroundLitModel
{
	entity_t *entity;
	float origin[3];
	float traceLength;
	float normal[3];
	GroundLitModel *next;
};

static GroundLitModel *groundLitModels;

#line 28
/*
=============
CalculateLightingFromBelow
=============
*/
static bool CalculateLightingFromBelow( const float origin[3], float traceLength, const float normal[3],
										float color[3], float *visibility )
{
	WeightedSample hits[4];
	float hitNormal[3];
	float start[3];
	float direction[3];
	float sunScale;
	int hitCount;
	int hitIndex;
	float sampleColor[3];
	int y;
	int x;

	Vec3Mad( origin, traceLength * 0.5f, normal, start );
	Vec3Negate( normal, direction );
	hitCount = FindLightingSamplesAndNormalFromPointInDirWithLength( 0, start, direction, traceLength + 4.0f, hits, hitNormal );
	if ( !hitCount || hitCount == -1 )
		return false;

	sunScale = ClampFloat( Vec3Dot( hitNormal, options.sunDirection ), 0.0f, 1.0f );
	Vec3Clear( color );
	*visibility = 0.0f;
	for ( hitIndex = 0; hitIndex < hitCount; hitIndex++ )
	{
		assert( hits[hitIndex].sample );
		assert( hits[hitIndex].sample->vars );
		GetSampleSecondaryColor( hits[hitIndex].sample, sampleColor );
		Vec3Mad( color, hits[hitIndex].weight, sampleColor, color );
		for ( y = 0; y != ARRAY_COUNT( hits[hitIndex].sample->vars->primaryVisibility ); y++ )
		{
			for ( x = 0; x != ARRAY_COUNT( hits[hitIndex].sample->vars->primaryVisibility[y] ); x++ )
				*visibility += hits[hitIndex].sample->vars->primaryVisibility[y][x] * hits[hitIndex].weight;
		}
	}
	*visibility *= 0.25f;
	*visibility = ClampFloat( GammaCorrect( *visibility ) * sunScale, 0.0f, 1.0f );
	color[0] = ClampFloat( GammaCorrect( color[0] ), 0.0f, 1.0f );
	color[1] = ClampFloat( GammaCorrect( color[1] ), 0.0f, 1.0f );
	color[2] = ClampFloat( GammaCorrect( color[2] ), 0.0f, 1.0f );
	return true;
}

/*
=============
PackGroundLighting
=============
*/
static void PackGroundLighting( char *buffer, int bufferSize, float visibility, const float color[3] )
{
	int red;
	int green;
	int blue;
	int encodedVisibility;

	red = EncodeFloatInByte( color[0] );
	green = EncodeFloatInByte( color[1] );
	blue = EncodeFloatInByte( color[2] );
	encodedVisibility = EncodeFloatInByte( visibility );
	Com_sprintf( buffer, bufferSize, "%02x%02x%02x%02x", red, green, blue, encodedVisibility );
}

/*
=============
CalculateGroundLightingForAllStaticModels
=============
*/
void CalculateGroundLightingForAllStaticModels( void )
{
	GroundLitModel *model;

	for ( model = groundLitModels; model; model = groundLitModels )
	{
		float visibility;
		float color[3];
		char buffer[16];

		if ( CalculateLightingFromBelow( model->origin, model->traceLength, model->normal, color, &visibility ) )
		{
			PackGroundLighting( buffer, sizeof( buffer ), visibility, color );
			SetKeyValue( model->entity, "gndLt", buffer );
		}
		groundLitModels = model->next;
		delete model;
	}
}

/*
=============
AddStaticModelToGroundLitList
=============
*/
void AddStaticModelToGroundLitList( entity_t *entity, const float origin[3], float traceLength, const float normal[3] )
{
	GroundLitModel *model;

	model = new GroundLitModel;
	model->entity = entity;
	Vec3Copy( origin, model->origin );
	Vec3Copy( normal, model->normal );
	model->traceLength = traceLength;
	model->next = groundLitModels;
	groundLitModels = model;
}
