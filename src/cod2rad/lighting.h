/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - lightmap samples and lighting helpers.
===========================================================================
*/
#ifndef LIGHTING_H
#define LIGHTING_H

#define LIGHTMAP_NONE			31
#define LMAP_WIDTH_SECONDARY	512
#define LMAP_HEIGHT_SECONDARY	512
#define LMAP_WIDTH_PRIMARY		1024
#define LMAP_HEIGHT_PRIMARY		1024
#define LMAP_WIDTH_MIN			((LMAP_WIDTH_SECONDARY < LMAP_WIDTH_PRIMARY) ? LMAP_WIDTH_SECONDARY : LMAP_WIDTH_PRIMARY)
#define LMAP_HEIGHT_MIN			((LMAP_HEIGHT_SECONDARY < LMAP_HEIGHT_PRIMARY) ? LMAP_HEIGHT_SECONDARY : LMAP_HEIGHT_PRIMARY)
#define LMAP_WIDTH_MAX			((LMAP_WIDTH_SECONDARY > LMAP_WIDTH_PRIMARY) ? LMAP_WIDTH_SECONDARY : LMAP_WIDTH_PRIMARY)
#define LMAP_HEIGHT_MAX			((LMAP_HEIGHT_SECONDARY > LMAP_HEIGHT_PRIMARY) ? LMAP_HEIGHT_SECONDARY : LMAP_HEIGHT_PRIMARY)
#define LIGHTING_NO_BASE_INDEX	(-1)
#define MAX_LIGHTMAPS			((124 * 1024 * 1024) / ((LMAP_WIDTH_SECONDARY * LMAP_HEIGHT_SECONDARY * 4 * 3) + (LMAP_WIDTH_PRIMARY * LMAP_HEIGHT_PRIMARY * 1 * 1)))

struct LightTransportBlock;

struct LightingSampleVars
{
	float primaryVisibility[2][2];
	float incident[4][3];
	float gathered[3];
	float unscattered[3];
	LightTransportBlock *transports;
};

struct LightingSample
{
	LightingSampleVars *vars;
	float areaX2;
	float subarea[2][2];
};

struct LightingSubSample
{
	LightingSample *sample;
	int x;
	int y;
};

struct WeightedSample
{
	LightingSample *sample;
	float weight;
};

int FindLightingSamplesAndNormalFromPointInDirWithLength( int thread, const float start[3], const float direction[3],
														  float length, WeightedSample hits[], float normal[3] );
void GetSampleSecondaryColor( const LightingSample *sample, float color[3] );
void GetLightingSample( int lmapIndex, float sScaledByMin, float tScaledByMin, LightingSample **sample );
void GetLightingSubSample( int lmapIndex, float sScaledByMax, float tScaledByMax, LightingSubSample *subSample );
void AdjustLightingContrast( int sampleCount, int baseIndex, const float (*srcSamples)[3], float (*dstColors)[3] );
void ForEachLightmap( void (*callback)( LightingSample *samples, int lightmap, int thread ), int threads );
byte EncodeGammaCorrectedFloatInByte( float f );
float Degamma( float color );
void DegammaColor( float color[3] );
float GammaCorrect( float color );
unsigned char EncodeFloatInByte( float value );

#endif
