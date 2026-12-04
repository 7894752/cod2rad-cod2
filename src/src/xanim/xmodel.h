/* Model, collision, and skeletal data types. */
#ifndef XMODEL_H
#define XMODEL_H

#define DOBJ_MAX_PARTS		128
#define MAX_LODS			4

#include "xanim_public.h"

struct XSurface_s;
struct trXSkin_t;

struct XBoneHierarchy_s
{
	unsigned short *names;
	unsigned char parentList[1];
};

struct XModelParts_s
{
	short numBones;
	short numRootBones;
	XBoneHierarchy_s *hierarchy;
	short *quats;
	float *trans;
	unsigned char *partClassification;
	DSkel skel;
};

struct XModelSurfs_s
{
	XSurface_s **surfs;
	int partBits[4];
};

struct XModelLodInfo_s
{
	float dist;
	const char *filename;
	short numsurfs;
	unsigned short *surfNames;
	XModelSurfs_s *surfs;
};

struct XModelCollTri_s
{
	float plane[4];
	float svec[4];
	float tvec[4];
};

struct XModelCollSurf_s
{
	XModelCollTri_s *collTris;
	int numCollTris;
	float mins[3];
	float maxs[3];
	int boneIdx;
	int contents;
	int surfFlags;
};

/* Shared by DObj and XModel trace queries. */
struct trace_t
{
    float fraction;
    float normal[3];
    int surfaceFlags;
    int contents;
    const char *material;
    unsigned short entityNum;
    unsigned short partName;
    unsigned short partGroup;
    byte allsolid;
    byte startsolid;
};

#line 70
struct XBoneInfo_s
{
	float bounds[2][3];
	float offset[3];
	float radiusSquared;
};

struct XModel
{
	XModelParts_s *parts;
	XModelLodInfo_s lodInfo[MAX_LODS];
	XModelCollSurf_s *collSurfs;
	int numCollSurfs;
	int contents;
	XBoneInfo_s *boneInfo;
	float mins[3];
	float maxs[3];
	short numLods;
	short collLod;
	trXSkin_t *xskins;
	int memUsage;
	const char *name;
	unsigned char flags;
	bool bad;
};

int XModelBad( const XModel *model );
void XModelFree( XModel *model );
XModel *XModelPrecache( const char *name, void *(*Alloc)( int size ), void *(*AllocColl)( int size ) );
XModel *XModelLoad( const char *name, void *(*Alloc)( int size ), void *(*AllocColl)( int size ) );

#endif
