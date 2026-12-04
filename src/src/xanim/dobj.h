/*
===========================================================================
Skeletal object types and interfaces.
===========================================================================
*/
#ifndef DOBJ_H
#define DOBJ_H

#include "xmodel.h"

#define DOBJ_MAX_SUBMODELS		8
#define DOBJ_MAX_SURFS			64
#define UNDEFINED_PART			255

struct XAnim_s
{
	const char *debugName;
	unsigned int size;
};

struct XAnimTree_s
{
	XAnim_s *anims;
	int info_usage;
	XAnimTree_s *prev;
	XAnimTree_s *next;
	unsigned short entnum;
	bool bAbs;
	bool bUseGoalWeight;
	unsigned short infoArray[1];
};

struct DObjModel_s
{
	XModel *model;
	const char *boneName;
	int ignoreCollision;
};

struct DSurface_s
{
	short modelIndex;
	short surfaceIndex;
};

struct DObj_s
{
	XAnimTree_s *tree;
	mutable DSkel *skel;
	mutable int timeStamp;
	unsigned short *animToModel;
	unsigned short duplicateParts;
	int locked;
	unsigned char numModels;
	unsigned char numBones;
	unsigned char ignoreCollision;
	XModel *models[DOBJ_MAX_SUBMODELS];
	unsigned char modelParents[DOBJ_MAX_SUBMODELS];
	unsigned char matOffset[DOBJ_MAX_SUBMODELS];
	float mins[3];
	float maxs[3];
};

void DObjCreate( DObjModel_s *dobjModels, unsigned int numModels, XAnimTree_s *tree, char *buf, unsigned int entnum );
void DObjCreateSkel( const DObj_s *obj, char *buf, int timeStamp );
DObjAnimMat *DObjGetRotTransArray( const DObj_s *obj );
void DObjGetSkelMatrices( const DObj_s *obj, const int *partBits, DObjSkelMat *mats );
XSurface_s *DObjGetSurface( const DObj_s *obj, int modelIndex, int surfaceIndex, int lod );
const char *DObjGetSurfaceName( DObj_s *obj, int modelIndex, int subMatIndex, int lod );
int DObjGetSurfaces( const DObj_s *obj, DSurface_s *surfaces, int partBits[DOBJ_MAX_PART_BITS], char *lods );
const char *DObjGetBoneName( const DObj_s *obj, int index );
void DObjCalcAnim( const DObj_s *obj, int *partBits );
void DObjCalcSkel( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS] );
void DObjDumpInfo( const DObj_s *obj );

#endif
