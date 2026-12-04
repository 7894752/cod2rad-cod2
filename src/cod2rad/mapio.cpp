/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - reading the compiled map and its entities.
===========================================================================
*/
#include "cmdline.h"
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_shared.h"

extern "C" {
#include "../common/bspfile.h"
#include "../common/targetplatform.h"
}

#include "lighting.h"
#include "pointlights.h"

struct XModel;
struct shaderInfo_s;

extern "C" struct shaderInfo_s *ShaderInfoForShader( const char *shader );
XModel *XModelPrecache( const char *name, void *(*Alloc)( int size ), void *(*AllocColl)( int size ) );
void AddTriangles( const dtriangleSoup_t *soup, int modelIndex, const orientation_t *orientation );
void AddStaticModelCollision( const XModel *model, const float scale[3], const orientation_t *orientation, float origin[3],
							  float *traceLength );
void AddStaticModelLightGridSample( const float origin[3] );
void AddStaticModelToGroundLitList( entity_t *entity, const float origin[3], float traceLength, const float normal[3] );
void InitGeometry( void );
void InitLightingSamples( void );
void BuildFinalLightmaps( void );
void Map_ReadPolyFile( const char *name );

/*
=============
ColorNormalizeMax
=============
*/
static float ColorNormalizeMax( float color[3] )
{
	float max;

	max = color[0];
	if ( max < color[1] )
		max = color[1];
	if ( max < color[2] )
		max = color[2];
	if ( max != 0.0f )
		Vec3Scale( color, 1.0f / max, color );
	return max;
}

#line 36
/*
=============
Map_ValueForKey
=============
*/
static const char *Map_ValueForKey( const entity_t *ent, const char *key )
{
	const epair_t *pair;

	assert( ent );
	assert( key );
	for ( pair = ent->epairs; pair; pair = pair->next )
	{
		if ( !stricmp( pair->key, key ) )
			return pair->value;
	}
	return NULL;
}

/*
=============
Map_VectorForKey
=============
*/
static bool Map_VectorForKey( const entity_t *ent, const char *key, float vector[3] )
{
	const char *value;

	value = Map_ValueForKey( ent, key );
	if ( !value )
		return false;
	if ( sscanf( value, "%g %g %g", &vector[0], &vector[1], &vector[2] ) == 3 )
		return true;
	if ( sscanf( value, "%g, %g, %g", &vector[0], &vector[1], &vector[2] ) == 3 )
		return true;
	if ( sscanf( value, "( %g %g %g )", &vector[0], &vector[1], &vector[2] ) == 3 )
		return true;
	if ( sscanf( value, "( %g, %g, %g )", &vector[0], &vector[1], &vector[2] ) == 3 )
		return true;
	WarningMsg( 2, "key '%s' has value '%s' which is not a vector\n", key, value );
	return false;
}

/*
=============
Map_FloatForKey
=============
*/
static float Map_FloatForKey( const entity_t *ent, const char *key )
{
	const char *value;

	value = Map_ValueForKey( ent, key );
	if ( !value )
		return 0.0f;
	return atof( value );
}

/*
=============
Map_FindEntityWithKeyValue
=============
*/
static const entity_t *Map_FindEntityWithKeyValue( const char *key, const char *value )
{
	int entityIndex;
	const entity_t *ent;
	const char *test;

	for ( entityIndex = 0; entityIndex < num_entities; entityIndex++ )
	{
		ent = &entities[entityIndex];
		test = Map_ValueForKey( ent, key );
		if ( test && !stricmp( value, test ) )
			return ent;
	}
	return NULL;
}

/*
=============
Map_IntForKey
=============
*/
static int Map_IntForKey( const entity_t *ent, const char *key )
{
	const char *value;

	value = Map_ValueForKey( ent, key );
	if ( !value )
		return 0;
	return atoi( value );
}

/*
=============
Map_GetEntityOrientation
=============
*/
static void Map_GetEntityOrientation( const entity_t *ent, orientation_t *orientation )
{
	float angles[3];

	if ( !Map_VectorForKey( ent, "origin", orientation->origin ) )
		Vec3Clear( orientation->origin );
	if ( !Map_VectorForKey( ent, "angles", angles ) )
		Vec3Clear( angles );
	AnglesToAxis( angles, orientation->axis );
}

/*
=============
Map_AddSurfaces
=============
*/
static void Map_AddSurfaces( const entity_t *ent, int modelIndex )
{
	orientation_t orientation;
	const dmodel_t *model;
	int surfaceIndex;

	if ( modelIndex < 0 )
		return;
	if ( modelIndex >= nummodels )
	{
		WarningMsg( 1, "ignoring bad model index %i\n", modelIndex );
		return;
	}
	Map_GetEntityOrientation( ent, &orientation );
	model = &dmodels[modelIndex];
	for ( surfaceIndex = 0; surfaceIndex < model->numSurfaces; surfaceIndex++ )
		AddTriangles( &dTriangleSoups[model->firstSurface + surfaceIndex], modelIndex, &orientation );
}

/*
=============
Map_SetOverrideableKeyValue
=============
*/
static void Map_SetOverrideableKeyValue( entity_t *ent, const char *key, bool commandLineSet, float minimum, float maximum,
									   float *value )
{
	const char *text;

	if ( commandLineSet )
	{
		PrintMsg( "\nusing command line %s %g\n\n", key, *value );
		return;
	}
	text = Map_ValueForKey( ent, key );
	if ( !text )
	{
		PrintMsg( "\nusing default %s %g\n\n", key, *value );
		return;
	}
	*value = atof( text );
	if ( *value < minimum )
	{
		PrintMsg( "map %s clamped from %g to %g\n\n", key, *value, minimum );
		*value = minimum;
	}
	else if ( *value > maximum )
	{
		PrintMsg( "map %s clamped from %g to %g\n\n", key, *value, maximum );
		*value = maximum;
	}
	else
	{
		PrintMsg( "\nusing map bounceFraction %g\n\n", options.bounceFraction );
	}
}

/*
=============
Map_WorldSpawn
=============
*/
static void Map_WorldSpawn( entity_t *ent )
{
	float sunlight;
	float sunColor[3];
	float diffuseFraction;
	float diffuseColor[3];
	float ambient;
	float ambientColor[3];
	float direct;
	float diffuse;
	int i;
	float ambientComponent;
	float diffuseComponent;
	float directComponent;
	float angles[3];

	Map_SetOverrideableKeyValue( ent, "bounceFraction", options.bounceFractionSet, 0.0f, 0.9f, &options.bounceFraction );
	Map_SetOverrideableKeyValue( ent, "contrastGain", options.contrastGainSet, 0.0f, 1.0f, &options.contrastGain );
	sunlight = Map_FloatForKey( ent, "sunlight" );
	if ( Map_VectorForKey( ent, "suncolor", sunColor ) )
		ColorNormalizeMax( sunColor );
	else
		Vec3Clear( sunColor );
	diffuseFraction = Map_FloatForKey( ent, "diffusefraction" );
	if ( Map_VectorForKey( ent, "sundiffusecolor", diffuseColor ) )
		ColorNormalizeMax( diffuseColor );
	else
		Vec3Clear( diffuseColor );
	ambient = Map_FloatForKey( ent, "ambient" );
	if ( Map_VectorForKey( ent, "_color", ambientColor ) )
		ColorNormalizeMax( ambientColor );
	else
		Vec3Clear( ambientColor );
	direct = ( 1.0f - diffuseFraction ) * ( sunlight - ambient );
	diffuse = ( sunlight - ambient ) * diffuseFraction;
	for ( i = 0; i < 3; i++ )
	{
		ambientComponent = ambient * ambientColor[i];
		diffuseComponent = diffuse * diffuseColor[i];
		directComponent = direct * sunColor[i];
		options.ambientColor[i] = Degamma( ambientComponent );
		if ( directComponent + diffuseComponent == 0.0f )
		{
			options.skyColor[i] = 0.0f;
			options.sunColor[i] = 0.0f;
		}
		else
		{
			options.skyColor[i] = ( Degamma( directComponent + diffuseComponent + ambientComponent ) - options.ambientColor[i] ) * diffuseComponent / ( directComponent + diffuseComponent );
			options.sunColor[i] = ( Degamma( directComponent + diffuseComponent + ambientComponent ) - options.ambientColor[i] ) * directComponent / ( directComponent + diffuseComponent );
		}
	}
	if ( Map_VectorForKey( ent, "sundirection", angles ) )
		AngleVectors( angles, options.sunDirection, NULL, NULL );
	Vec3Clear( ent->origin );
	Map_AddSurfaces( ent, 0 );
}

/*
=============
Map_BrushModel
=============
*/
static void Map_BrushModel( entity_t *ent, const char *modelName )
{
	int modelIndex;

	modelIndex = atoi( modelName + 1 );
	if ( modelIndex <= 0 )
	{
		WarningMsg( 1, "Entity %i has bad brush model %s\n", ent - entities, modelName );
		return;
	}
	Map_AddSurfaces( ent, modelIndex );
}

/*
=============
XModelAlloc
=============
*/
void *XModelAlloc( int size )
{
	void *buffer;

	buffer = new byte[size];
	memset( buffer, 0, size );
	return buffer;
}

/*
=============
Map_MiscModel
=============
*/
static void Map_MiscModel( entity_t *ent )
{
	enum { SHADOW_MODEL_NAME_CAPACITY = 128 };
	const char *model;
	const char *modelName;
	char shadowName[SHADOW_MODEL_NAME_CAPACITY];
	XModel *xmodel;
	orientation_t orientation;
	float origin[3];
	float scale;
	float modelScale[3];
	float traceLength;

	if ( Map_IntForKey( ent, "spawnflags" ) & 2 )
		return;
	model = Map_ValueForKey( ent, "model" );
	if ( !model )
		return;
	if ( strnicmp( model, "xmodel", sizeof( "xmodel" ) - 1 ) )
		return;
	if ( model[sizeof( "xmodel" ) - 1] != '/' && model[sizeof( "xmodel" ) - 1] != '\\' )
		return;
	modelName = model + sizeof( "xmodel/" ) - 1;
	strcpy( shadowName, "shadow_" );
	strcat( shadowName, modelName );
	xmodel = XModelPrecache( shadowName, XModelAlloc, XModelAlloc );
	if ( !xmodel )
	{
		xmodel = XModelPrecache( modelName, XModelAlloc, XModelAlloc );
		if ( !xmodel )
		{
			WarningMsg( 1, "failed to load misc_model '%s'\n", model );
			return;
		}
	}
	Map_GetEntityOrientation( ent, &orientation );
	scale = Map_FloatForKey( ent, "modelscale" );
	if ( scale == 0.0f )
		scale = 1.0f;
	Vec3Set( modelScale, scale, scale, scale );
	traceLength = 10.0f;
	AddStaticModelCollision( xmodel, modelScale, &orientation, origin, &traceLength );
	AddStaticModelLightGridSample( origin );
	AddStaticModelLightGridSample( orientation.origin );
	AddStaticModelToGroundLitList( ent, origin, traceLength, orientation.axis[2] );
}

/*
=============
Map_Light
=============
*/
static void Map_Light( entity_t *ent )
{
	float origin[3];
	const char *defName;
	float radius;
	float color[3];
	float intensity;
	const char *targetName;
	const entity_t *target;
	float targetOrigin[3];
	float direction[3];
	float distance;
	float fovOuter;
	float fovInner;
	float cosOuter;
	float cosInner;

	if ( !Map_VectorForKey( ent, "origin", origin ) )
		return;
	defName = Map_ValueForKey( ent, "def" );
	if ( !defName || !defName[0] )
		defName = "light_point_linear";
	radius = Map_FloatForKey( ent, "radius" );
	if ( radius == 0.0f )
	{
		WarningMsg( 1, "WARNING: ignoring light at (%.0f %.0f %.0f): no 'radius' key\n", origin[0], origin[1], origin[2] );
		return;
	}
	if ( !Map_VectorForKey( ent, "_color", color ) )
	{
		WarningMsg( 1, "WARNING: ignoring light at (%.0f %.0f %.0f): no '_color' key\n", origin[0], origin[1], origin[2] );
		return;
	}
	intensity = Map_FloatForKey( ent, "intensity" );
	if ( intensity <= 0.0f )
		intensity = 1.0f;
	ColorNormalizeMax( color );
	Vec3Scale( color, intensity, color );
	targetName = Map_ValueForKey( ent, "target" );
	if ( !targetName )
	{
		AddPointLight( origin, radius, color, defName );
		return;
	}
	target = Map_FindEntityWithKeyValue( "targetname", targetName );
	if ( !target )
	{
		WarningMsg( 1, "WARNING: ignoring spotlight at (%.0f %.0f %.0f): target entity '%s' not found\n", origin[0], origin[1],
					origin[2], targetName );
		return;
	}
	if ( !Map_VectorForKey( target, "origin", targetOrigin ) )
		return;
	Vec3Sub( origin, targetOrigin, direction );
	distance = Vec3Normalize( direction );
	fovOuter = Map_FloatForKey( ent, "fov_outer" );
	if ( fovOuter == 0.0f )
		cosOuter = distance / sqrt( distance * distance + 4096.0f );
	else
	{
		fovOuter *= M_PI / 180.0f;
		cosOuter = cos( fovOuter * 0.5f );
	}
	fovInner = Map_FloatForKey( ent, "fov_inner" );
	fovInner *= M_PI / 180.0f;
	cosInner = cos( fovInner * 0.5f );
	if ( cosInner < cosOuter )
	{
		WarningMsg( 1, "WARNING: ignoring spotlight at (%.0f %.0f %.0f): fov_inner > fov_outer\n", origin[0], origin[1], origin[2] );
		return;
	}
	AddSpotLight( origin, radius, color, defName, direction, cosOuter, cosInner, Map_IntForKey( ent, "exponent" ) );
}

#line 412
/*
=============
Map_FinishEntity
=============
*/
static void Map_FinishEntity( entity_t *ent )
{
	const char *classname;
	const char *model;

	classname = Map_ValueForKey( ent, "classname" );
	assert( classname );
	if ( !stricmp( classname, "worldspawn" ) )
	{
		Map_WorldSpawn( ent );
		return;
	}
	if ( !stricmp( classname, "misc_model" ) )
	{
		Map_MiscModel( ent );
		return;
	}
	if ( !stricmp( classname, "light" ) )
	{
		Map_Light( ent );
		return;
	}
	model = Map_ValueForKey( ent, "model" );
	if ( model && model[0] == '*' )
		Map_BrushModel( ent, model );
}

/*
=============
Map_LoadMaterials
=============
*/
static void Map_LoadMaterials( void )
{
	int materialIndex;
	const char *name;

	for ( materialIndex = 0; materialIndex < numShaders; materialIndex++ )
	{
		name = dshaders[materialIndex].material;
		if ( strcmp( name, "noshader" ) && !ShaderInfoForShader( name ) )
			WarningMsg( 1, "couldn't load material '%s'\n", name );
	}
}

/*
=============
Map_Read
=============
*/
bool Map_Read( const char *name )
{
	int entityIndex;

	LoadBSPFile( name );
	ParseEntities();
	InitGeometry();
	Map_LoadMaterials();
	for ( entityIndex = 0; entityIndex < num_entities; entityIndex++ )
		Map_FinishEntity( &entities[entityIndex] );
	InitLightingSamples();
	Map_ReadPolyFile( name );
	return true;
}

/*
=============
Map_Write
=============
*/
void Map_Write( const char *name )
{
	BuildFinalLightmaps();
	UnparseEntities();
	WriteBSPFile( name, targetPlatform->littleEndian );
}
