/*
===========================================================================
Call of Duty 2 (2005) - box trace against trace extents (qcommon/cm_tracebox), as linked into cod2rad.
===========================================================================
*/
#ifndef CM_TRACEBOX_H
#define CM_TRACEBOX_H

struct TraceExtents
{
	float start[3];
	float end[3];
	float invDelta[3];
};

void CM_CalcTraceEntents( TraceExtents *extents );
int CM_TraceBox( const TraceExtents *extents, const float *mins, const float *maxs, float fraction );

#endif
