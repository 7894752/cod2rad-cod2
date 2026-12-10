/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - lit triangles and ray traces against the world.
===========================================================================
*/
#ifndef GEOMETRY_H
#define GEOMETRY_H

#include "threads.h"

#define MAX_MAP_TRIANGLES	0x100000

struct shaderInfo_s;

struct LitTriangle
{
	int traceCount[MAX_QUANTUM_THREADS];
	int indices[3];
	unsigned short modelIndex;
	unsigned short lightmapIndex;
	float plane[4];
	float edgePlanes[2][4];
	const shaderInfo_s *material;
};

struct TraceOutput
{
	LitTriangle *hit;
	float bary0;
	float bary1;
	float fraction;
};

void TraceWorld( int thread, const float start[3], const float end[3], TraceOutput *output );
bool TraceWorldIsClear( int thread, const float start[3], const float end[3] );
bool MaterialAlphaIsOpaque( const shaderInfo_s *si, const float st[2] );
bool IntersectSegmentWithTriangle( const float plane[4], const float edgePlanes[2][4], const float start[3], const float end[3],
								   float *bary0, float *bary1 );

#endif
