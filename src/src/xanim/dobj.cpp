/*
===========================================================================
Call of Duty 2 (2005) - skeletal objects (xanim/dobj), as linked into cod2rad (2006).
===========================================================================
*/
#include <string.h>
#include "../universal/assertive.h"
#include "../universal/com_math.h"
#include "../../common/q_shared.h"
#include "dobj.h"
int marker_dobj;
static unsigned int g_empty = 0;

void PrintMsg( const char *fmt, ... );
const char *SL_ConvertToString( unsigned int stringValue );
unsigned int SL_FindString( const char *str );
unsigned int SL_GetStringOfLen( const char *str, unsigned int user, unsigned int len, int type );
int XModelGetBoneIndex( const XModel *model, unsigned int name );
void XModelGetBounds( const XModel *model, float mins[3], float maxs[3] );
const char *XModelGetName( const XModel *model );
int XModelGetSurfaces( const XModel *model, XSurface_s ***surfaces, int lod, int **partBits );

/* Dead-code reconstruction (not original source).
 * Complete original CoD2 Mac and paired Xbox SP g_empty lifecycle.
 * Tool membership is inferred; no new state or caller is introduced.
 */
void SL_RemoveRefToStringOfLen( unsigned int stringValue, unsigned int len );
#line 23
void DObjInit( void )
{
	int duplicatePartBits[DOBJ_MAX_PART_BITS + 1];
	memset( duplicatePartBits, 0, sizeof( duplicatePartBits ) );
	g_empty = SL_GetStringOfLen( (char *)duplicatePartBits, 0, DOBJ_MAX_PART_BITS * sizeof( int ) + 1, 12 );
}

/*
=============
DObjShutdown
=============
*/
#line 37
void DObjShutdown( void )
{
	if ( g_empty )
	{
		SL_RemoveRefToStringOfLen( g_empty, DOBJ_MAX_PART_BITS * sizeof( int ) + 1 );
		g_empty = 0;
	}
}

/*
=============
DObjAbort
=============
*/
#line 52
void DObjAbort( void )
{
	g_empty = 0;
}

/*
=============
NormalizeQuatTrans
=============
*/
inline void NormalizeQuatTrans( DObjAnimMat *mat )
{
	float r;

	r = Vec4LengthSq( mat->quat );
	if ( r != 0.0f )
	{
		mat->transWeight = 2.0f / r;
	}
	else
	{
		mat->quat[3] = 1.0f;
		mat->transWeight = 2.0f;
	}
#line 42
}

/*
=============
LocalMatrixTransformVectorQuatTransEquals
=============
*/
inline void LocalMatrixTransformVectorQuatTransEquals( float inout[3], const DObjAnimMat *in )
{
	vec3_t axis[3];
	float temp[2];

	LocalConvertQuatToMat( in, axis );
	temp[0] = inout[0] * axis[0][0] + inout[1] * axis[1][0] + inout[2] * axis[2][0] + in->trans[0];
	temp[1] = inout[0] * axis[0][1] + inout[1] * axis[1][1] + inout[2] * axis[2][1] + in->trans[1];
	inout[2] = inout[0] * axis[0][2] + inout[1] * axis[1][2] + inout[2] * axis[2][2] + in->trans[2];
	inout[0] = temp[0];
	inout[1] = temp[1];
}

/*
=============
LocalQuatMultiplyEquals
=============
*/
inline void LocalQuatMultiplyEquals( float a[4], const float b[4] )
{
	float temp[3];

	temp[0] = a[0] * b[3] + a[3] * b[0] + a[2] * b[1] - a[1] * b[2];
	temp[1] = a[1] * b[3] - a[2] * b[0] + a[3] * b[1] + a[0] * b[2];
	temp[2] = a[2] * b[3] + a[1] * b[0] - a[0] * b[1] + a[3] * b[2];
	a[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	a[0] = temp[0];
	a[1] = temp[1];
	a[2] = temp[2];
}

/*
=============
LocalQuatMultiplyReverseEquals
=============
*/
inline void LocalQuatMultiplyReverseEquals( const float a[4], float b[4] )
{
	float temp[3];

	temp[0] = a[0] * b[3] + a[3] * b[0] + a[2] * b[1] - a[1] * b[2];
	temp[1] = a[1] * b[3] - a[2] * b[0] + a[3] * b[1] + a[0] * b[2];
	temp[2] = a[2] * b[3] + a[1] * b[0] - a[0] * b[1] + a[3] * b[2];
	b[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	b[0] = temp[0];
	b[1] = temp[1];
	b[2] = temp[2];
}

#line 202
/*
=============
DObjGetBoneIndexInternal
=============
*/
static int DObjGetBoneIndexInternal( const DObj_s *obj, unsigned int name )
{
	int numModels;
	int boneIndex;
	int modelIndex;
	XModel *model;
	int localBoneIndex;

	assert( obj );

	numModels = obj->numModels;
	boneIndex = 0;
	for ( modelIndex = 0; modelIndex < numModels; modelIndex++ )
	{
		model = obj->models[modelIndex];
		localBoneIndex = XModelGetBoneIndex( model, name );
		if ( localBoneIndex >= 0 )
			return boneIndex + localBoneIndex;

		assertWithInt( model->parts->numBones >= 0, model->parts->numBones );
		boneIndex += model->parts->numBones;
	}
	return -1;
}

#line 238
/*
=============
DObjCreateDuplicateParts
=============
*/
static void DObjCreateDuplicateParts( const DObj_s *obj )
{
	int duplicatePartBits[DOBJ_MAX_PART_BITS * sizeof( int ) + DOBJ_MAX_PARTS * 2 * sizeof( unsigned char ) + 1];
	int emptyPartBits[DOBJ_MAX_PART_BITS + 1];
	char *duplicateParts;
	int len;
	int boneIndex;
	int modelIndex;
	XModel *model;
	int numBones;
	unsigned short *boneNames;
	bool bRootMeld;
	int localBoneIndex;
	int parentIndex;
	int index;

#line 259
	assert( !obj->duplicateParts );
#line 260
	assert( obj->numModels > 0 );

#line 262
	assert( obj->numBones <= DOBJ_MAX_PARTS );
#line 263
	assert( (DOBJ_MAX_PART_BITS * sizeof( int ) + obj->numBones * 2 * sizeof( unsigned char ) + 1) <= sizeof( duplicatePartBits ) );

	duplicateParts = (char *)&duplicatePartBits[DOBJ_MAX_PART_BITS];
	memset( duplicatePartBits, 0, DOBJ_MAX_PART_BITS * sizeof( int ) );
	len = 0;
	boneIndex = obj->models[0]->parts->numBones;
	for ( modelIndex = 1; modelIndex < obj->numModels; modelIndex++, boneIndex += model->parts->numBones )
	{
		model = obj->models[modelIndex];
		if ( obj->modelParents[modelIndex] != UNDEFINED_PART )
			continue;
		boneNames = model->parts->hierarchy->names;
		numBones = model->parts->numBones;

#line 282
		assert( numBones );
#line 283
		assert( numBones < DOBJ_MAX_PARTS );

		bRootMeld = false;

		for ( localBoneIndex = 0; localBoneIndex < numBones; localBoneIndex++ )
		{
			parentIndex = DObjGetBoneIndexInternal( obj, boneNames[localBoneIndex] );

#line 291
			assertWithInt( parentIndex >= 0, parentIndex );
			if ( parentIndex == boneIndex + localBoneIndex )
				continue;

			if ( !localBoneIndex )
				bRootMeld = true;

#line 299
			assert( boneIndex + localBoneIndex + 1 < 256 );
#line 300
			assert( parentIndex + 1 < 256 );
#line 301
			assert( parentIndex < boneIndex + localBoneIndex );
			index = boneIndex + localBoneIndex;
			duplicateParts[len] = index + 1;
			duplicatePartBits[index >> 5] |= 1 << (index & 31);

#line 306
			assert( duplicateParts[len] );
			len++;
			duplicateParts[len] = parentIndex + 1;
#line 309
			assert( duplicateParts[len] );
			len++;
		}
		if ( !bRootMeld )
		{
			PrintMsg( "WARNING: Attempting to meld model, but root part '%s' of model '%s' not found in model '%s' or any of its descendants\n",
					  SL_ConvertToString( boneNames[0] ), model->name, obj->models[0]->name );
		}
	}
	if ( !g_empty )
	{
		memset( emptyPartBits, 0, sizeof( emptyPartBits ) );
		g_empty = SL_GetStringOfLen( (char *)emptyPartBits, 0, DOBJ_MAX_PART_BITS * sizeof( int ) + 1, 12 );
#line 322
		assert( g_empty );
	}

	if ( len )
	{
		duplicateParts[len] = 0;
		((DObj_s *)obj)->duplicateParts = SL_GetStringOfLen( (char *)duplicatePartBits, 0, DOBJ_MAX_PART_BITS * sizeof( int ) + len + 1, 12 );
	}
	else
	{
		((DObj_s *)obj)->duplicateParts = g_empty;
	}
#line 334
}

/*
Dead-code reconstruction (not original source).
Original bodies and sibling assertion contracts corroborate the hierarchy
and status routines. Earlier shared literals support inferred inclusion
here; the nonprofiling form is reconstructed.
*/

#line 345
void DObjGetHierarchyBits( DObj_s *obj, int boneIndex, int partBits[DOBJ_MAX_PART_BITS] )
{
	int numModels;
	int j;
	XModelParts_s *model;
	const unsigned char *duplicateParts;
	unsigned char *parentList;
	int localBoneIndex;
	const unsigned char *pos;
	int newBoneIndex;
	int startIndex[DOBJ_MAX_SUBMODELS];
	const int *duplicatePartBits;

#line 360
	assert( obj );

	assert( boneIndex >= 0 );
	assert( boneIndex < obj->numBones );

	for ( j = 0; j < DOBJ_MAX_PART_BITS; j++ )
		partBits[j] = 0;

	numModels = obj->numModels;
	assert( numModels > 0 );

	if ( !obj->duplicateParts )
		DObjCreateDuplicateParts( obj );

	assert( obj->duplicateParts );

	duplicatePartBits = (const int *)SL_ConvertToString( obj->duplicateParts );
	duplicateParts = (const unsigned char *)( duplicatePartBits + DOBJ_MAX_PART_BITS );

	j = 0;
	startIndex[0] = 0;

	for ( ;; )
	{
		model = obj->models[j]->parts;
		newBoneIndex = startIndex[j] + model->numBones;
		if ( boneIndex < newBoneIndex )
			break;
		j++;
		if ( j == numModels )
			return;

		startIndex[j] = newBoneIndex;
	}

	parentList = model->hierarchy->parentList;

	for ( ;; )
	{
		localBoneIndex = boneIndex - startIndex[j];

#line 406
		assert( localBoneIndex >= 0 );

		partBits[boneIndex >> 5] |= 1 << (boneIndex & 31);

		if ( !((duplicatePartBits[boneIndex >> 5] >> (boneIndex & 31)) & 1) )
		{
			localBoneIndex -= model->numRootBones;
			if ( localBoneIndex >= 0 )
			{
				boneIndex -= parentList[localBoneIndex];
				continue;
			}

			boneIndex = obj->modelParents[j];
			if ( boneIndex == UNDEFINED_PART )
				return;
		}
		else
		{
#line 428
			pos = duplicateParts;
			for ( ;; )
			{
				assert( *pos );
				if ( boneIndex == *pos - 1 )
				{
					boneIndex = pos[1] - 1;
					break;
				}
				pos += 2;
			}
		}

		do
		{
			j--;
			assert( j >= 0 );

			localBoneIndex = boneIndex - startIndex[j];
		}
		while ( localBoneIndex < 0 );

		model = obj->models[j]->parts;
		parentList = model->hierarchy->parentList;
	}
}

/*
=============
DObjCompleteHierarchyBits
=============
*/
#line 463
void DObjCompleteHierarchyBits( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS] )
{
	int j;
	XModelParts_s *model;
	const unsigned char *duplicateParts;
	unsigned char *parentList;
	int localBoneIndex;
	const unsigned char *pos;
	int newBoneIndex;
	int startIndex[DOBJ_MAX_SUBMODELS];
	const int *duplicatePartBits;
	int boneIndex;
	int numModels;

#line 479
	assert( obj );
	assert( obj->numBones > 0 );

	boneIndex = obj->numBones - 1;

	numModels = obj->numModels;
	assert( numModels > 0 );

	if ( !obj->duplicateParts )
		DObjCreateDuplicateParts( obj );

	assert( obj->duplicateParts );

	duplicatePartBits = (const int *)SL_ConvertToString( obj->duplicateParts );
	duplicateParts = (const unsigned char *)( duplicatePartBits + DOBJ_MAX_PART_BITS );

	j = 0;
	startIndex[0] = 0;

#line 500
	for ( ;; )
	{
		model = obj->models[j]->parts;
		newBoneIndex = startIndex[j] + model->numBones;
		if ( boneIndex < newBoneIndex )
			break;
		j++;
		assert( j != numModels );
		startIndex[j] = newBoneIndex;
	}

	parentList = model->hierarchy->parentList;

	for ( ;; )
	{
		localBoneIndex = boneIndex - startIndex[j];
		if ( localBoneIndex < 0 )
		{
			j--;
			if ( j < 0 )
				return;

#line 525
			model = obj->models[j]->parts;
			parentList = model->hierarchy->parentList;
			continue;
		}

		if ( !((partBits[boneIndex >> 5] >> (boneIndex & 31)) & 1) )
		{
			boneIndex--;
			continue;
		}

		if ( !((duplicatePartBits[boneIndex >> 5] >> (boneIndex & 31)) & 1) )
		{
			localBoneIndex -= model->numRootBones;
			if ( localBoneIndex >= 0 )
			{
				newBoneIndex = boneIndex - parentList[localBoneIndex];
			}
			else
			{
				newBoneIndex = obj->modelParents[j];
				if ( newBoneIndex == UNDEFINED_PART )
				{
					boneIndex--;
					continue;
				}
			}
		}
		else
		{
			pos = duplicateParts;
			for ( ;; )
			{
				assert( *pos );
				if ( boneIndex == *pos - 1 )
				{
					newBoneIndex = pos[1] - 1;
					break;
				}
				pos += 2;
			}
		}

		assert( (unsigned)newBoneIndex < obj->numBones );
		partBits[newBoneIndex >> 5] |= 1 << (newBoneIndex & 31);
		boneIndex--;
	}
}

/*
=============
DObjSkelIsBoneUpToDate
=============
*/
#line 580
int DObjSkelIsBoneUpToDate( DObj_s *obj, int boneIndex )
{
	DSkel *skel;

	assert( obj );

	skel = obj->skel;
	assert( skel );

	return (skel->skelPartBits[boneIndex >> 5] >> (boneIndex & 31)) & 1;
}

/*
=============
DObjSkelAreBonesUpToDate
=============
*/
#line 598
int DObjSkelAreBonesUpToDate( const DObj_s *obj, int *partBits )
{
	DSkel *skel;
	int i;

	assert( obj );

	skel = obj->skel;
	assert( skel );

	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
	{
		if ( ~skel->skelPartBits[i] & partBits[i] )
			return 0;
	}
	return 1;
}

#line 623
/*
=============
DObjCalcSkel
=============
*/
void DObjCalcSkel( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS] )
{
	DSkel *skel;
	int ignorePartBits[DOBJ_MAX_PART_BITS];
	int controlPartBits[DOBJ_MAX_PART_BITS];
	int calcPartBits[DOBJ_MAX_PART_BITS];
	bool allSet;
	int i;
	const int *duplicatePartBits;
	const unsigned char *duplicateParts;
	const unsigned char *pos;
	int numModels;
	int modelIndex;
	int boneIndex;
	XModelParts_s *model;
	unsigned char modelParent;
	DObjAnimMat *sourceMat;
	DObjAnimMat *childMat;
	const DObjAnimMat *parentMat;
	int boneCount;
	int boneIndexHigh;
	int boneIndexLow;
	int parentIndex;
	const unsigned char *parentList;
	const float *trans;

#line 654
	assert( obj );

	skel = obj->skel;
#line 657
	assert( skel );

	allSet = true;
	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
	{
		ignorePartBits[i] = skel->skelPartBits[i] | ~partBits[i];
		if ( ~ignorePartBits[i] )
			allSet = false;
	}
	if ( allSet )
		return;

	if ( !obj->duplicateParts )
		DObjCreateDuplicateParts( obj );

#line 677
	assert( obj->duplicateParts );
	duplicatePartBits = (const int *)SL_ConvertToString( obj->duplicateParts );
	duplicateParts = (const unsigned char *)&duplicatePartBits[DOBJ_MAX_PART_BITS];

	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
	{
		skel->skelPartBits[i] |= partBits[i];
		controlPartBits[i] = skel->controlPartBits[i] & ~ignorePartBits[i];
		calcPartBits[i] = controlPartBits[i] | duplicatePartBits[i] | ignorePartBits[i];
		if ( controlPartBits[i] & duplicatePartBits[i] )
		{
			DObjDumpInfo( obj );
			for ( boneIndex = 0; boneIndex < obj->numBones; boneIndex++ )
			{
				boneIndexHigh = boneIndex >> 5;
				boneIndexLow = 1 << ( boneIndex & 31 );
				if ( ( controlPartBits[boneIndexHigh] & boneIndexLow ) && ( duplicatePartBits[boneIndexHigh] & boneIndexLow ) )
					break;
			}

#line 701
			assertFail( va( "control/meld conflict on bone %d - see the console log for details", boneIndex ) );
		}
	}

	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
		controlPartBits[i] |= ~calcPartBits[i];

	numModels = obj->numModels;
	sourceMat = skel->mat;
	childMat = sourceMat;
	boneIndex = 0;
	pos = duplicateParts;

	for ( modelIndex = 0; modelIndex < numModels; modelIndex++ )
	{
		model = obj->models[modelIndex]->parts;
		modelParent = obj->modelParents[modelIndex];
		if ( modelParent == UNDEFINED_PART )
		{
			for ( boneCount = model->numRootBones; boneCount; boneCount--, childMat++, boneIndex++ )
			{
				boneIndexHigh = boneIndex >> 5;
				boneIndexLow = 1 << ( boneIndex & 31 );
				if ( controlPartBits[boneIndexHigh] & boneIndexLow )
				{
#line 734
					assert( boneIndex != (*pos) - 1 );

#line 736
					assert( !(ignorePartBits[boneIndexHigh] & boneIndexLow) );
#line 737
					assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );

					NormalizeQuatTrans( childMat );

#line 741
					assertVec4NotNaN( childMat->quat );
#line 742
					assertVec3NotNaN( childMat->trans );
				}
				else if ( boneIndex == (*pos) - 1 )
				{
					pos += 2;
					if ( ignorePartBits[boneIndexHigh] & boneIndexLow )
					{
						if ( skel->skelPartBits[boneIndexHigh] & boneIndexLow )
						{

#line 755
							assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 756
							assertVec4NotNaN( childMat->quat );
#line 757
							assertVec3NotNaN( childMat->trans );
						}
						continue;
					}

#line 763
					assert( childMat == sourceMat + boneIndex );

					parentIndex = pos[-1] - 1;
#line 766
					assert( skel->skelPartBits[parentIndex >> 5] & (1 << (parentIndex & 31)) );
#line 767
					assert( skel->animPartBits[parentIndex >> 5] & (1 << (parentIndex & 31)) );
#line 768
					assert( parentIndex < boneIndex );

					*childMat = sourceMat[parentIndex];

#line 773
					assertVec4NotNaN( childMat->quat );
#line 774
					assertVec3NotNaN( childMat->trans );
				}
				else
				{
#line 778
					assert( ignorePartBits[boneIndexHigh] & boneIndexLow );
					if ( skel->skelPartBits[boneIndexHigh] & boneIndexLow )
					{

#line 782
						assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 783
						assertVec4NotNaN( childMat->quat );
#line 784
						assertVec3NotNaN( childMat->trans );
					}
				}
			}
		}
		else
		{
			parentMat = &sourceMat[modelParent];
			for ( boneCount = model->numRootBones; boneCount; boneCount--, childMat++, boneIndex++ )
			{
				boneIndexHigh = boneIndex >> 5;
				boneIndexLow = 1 << ( boneIndex & 31 );

#line 797
				assert( modelParent < boneIndex );

#line 800
				assert( boneIndex != (*pos) - 1 );

				if ( controlPartBits[boneIndexHigh] & boneIndexLow )
				{
#line 804
					assert( modelParent < boneIndex );
#line 805
					assert( !(ignorePartBits[boneIndexHigh] & boneIndexLow) );
#line 806
					assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 807
					assert( skel->skelPartBits[modelParent >> 5] & (1 << (modelParent & 31)) );
#line 808
					assert( skel->animPartBits[modelParent >> 5] & (1 << (modelParent & 31)) );

					if ( !(calcPartBits[boneIndexHigh] & boneIndexLow) )
						LocalQuatMultiplyEquals( childMat->quat, parentMat->quat );
					else
						LocalQuatMultiplyReverseEquals( parentMat->quat, childMat->quat );

#line 815
					assertVec4NotNaN( childMat->quat );
#line 816
					assertVec3NotNaN( childMat->trans );

					NormalizeQuatTrans( childMat );
					LocalMatrixTransformVectorQuatTransEquals( childMat->trans, parentMat );

#line 821
					assertVec3NotNaN( childMat->trans );
				}
				else
				{
#line 825
					assert( ignorePartBits[boneIndexHigh] & boneIndexLow );
					if ( skel->skelPartBits[boneIndexHigh] & boneIndexLow )
					{

#line 829
						assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 830
						assertVec4NotNaN( childMat->quat );
#line 831
						assertVec3NotNaN( childMat->trans );
					}
				}
			}
		}

		trans = model->trans;
		parentList = model->hierarchy->parentList;
		for ( boneCount = model->numBones - model->numRootBones; boneCount; boneCount--, childMat++, trans += 3, parentList++, boneIndex++ )
		{
			boneIndexHigh = boneIndex >> 5;
			boneIndexLow = 1 << ( boneIndex & 31 );
			if ( controlPartBits[boneIndexHigh] & boneIndexLow )
			{
#line 851
				assert( boneIndex != (*pos) - 1 );

#line 853
				assert( !(ignorePartBits[boneIndexHigh] & boneIndexLow) );
#line 854
				assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 855
				assert( skel->skelPartBits[(boneIndex - (*parentList)) >> 5] & (1 << ((boneIndex - (*parentList)) & 31)) );
#line 856
				assert( skel->animPartBits[(boneIndex - (*parentList)) >> 5] & (1 << ((boneIndex - (*parentList)) & 31)) );

				if ( !(calcPartBits[boneIndexHigh] & boneIndexLow) )
					LocalQuatMultiplyEquals( childMat->quat, ( childMat - *parentList )->quat );
				else
					LocalQuatMultiplyReverseEquals( ( childMat - *parentList )->quat, childMat->quat );

#line 863
				assertVec4NotNaN( childMat->quat );
#line 864
				assertVec3NotNaN( childMat->trans );

				NormalizeQuatTrans( childMat );
				Vec3Add( childMat->trans, trans, childMat->trans );
				LocalMatrixTransformVectorQuatTransEquals( childMat->trans, childMat - *parentList );

#line 870
				assertVec3NotNaN( childMat->trans );
			}
			else if ( boneIndex == (*pos) - 1 )
			{
				pos += 2;
				if ( ignorePartBits[boneIndexHigh] & boneIndexLow )
				{
					if ( skel->skelPartBits[boneIndexHigh] & boneIndexLow )
					{

#line 883
						assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 884
						assertVec4NotNaN( childMat->quat );
#line 885
						assertVec3NotNaN( childMat->trans );
					}
					continue;
				}

#line 891
				assert( childMat == sourceMat + boneIndex );

				parentIndex = pos[-1] - 1;
#line 894
				assert( skel->skelPartBits[parentIndex >> 5] & (1 << (parentIndex & 31)) );
#line 895
				assert( skel->animPartBits[parentIndex >> 5] & (1 << (parentIndex & 31)) );
#line 896
				assert( parentIndex < boneIndex );

				*childMat = sourceMat[parentIndex];

#line 901
				assertVec4NotNaN( childMat->quat );
#line 902
				assertVec3NotNaN( childMat->trans );
			}
			else
			{
#line 906
				assert( ignorePartBits[boneIndexHigh] & boneIndexLow );
				if ( skel->skelPartBits[boneIndexHigh] & boneIndexLow )
				{

#line 910
					assert( skel->animPartBits[boneIndexHigh] & boneIndexLow );
#line 911
					assertVec4NotNaN( childMat->quat );
#line 912
					assertVec3NotNaN( childMat->trans );
				}
			}
		}
	}

#line 918
	assert( !(*pos) );

	for ( boneIndex = 0; boneIndex < obj->numBones; boneIndex++ )
	{
		if ( skel->animPartBits[boneIndex >> 5] & ( 1 << ( boneIndex & 31 ) ) )
		{

#line 925
			assertVec4NotNaN( sourceMat[boneIndex].quat );
#line 926
			assertVec3NotNaN( sourceMat[boneIndex].trans );
		}
	}
#line 929
}

#line 933
/*
=============
DObjSetTree
=============
*/
void DObjSetTree( DObj_s *obj, XAnimTree_s *tree )
{
	int size, offset;
	unsigned char *pAge;
	unsigned char age;

	obj->tree = tree;
	if ( !tree )
	{
		obj->animToModel = NULL;
		return;
	}
	assert( tree->anims );
	size = tree->anims->size;
	offset = (char *)&tree->infoArray[size] - (char *)tree;
	obj->animToModel = (unsigned short *)((char *)tree + offset);
	pAge = (unsigned char *)&obj->animToModel[size];
	age = *pAge + 1;
	if ( !age )
	{
		age = 1;
		memset( pAge + 1, 0, size );
	}
	*pAge = age;
}

#line 963
/*
=============
DObjComputeBounds
=============
*/
static void DObjComputeBounds( DObj_s *obj )
{
	float mins[3];
	float maxs[3];
	float modelMin[3];
	float modelMax[3];
	int numModels;
	int modelIndex;

	assert( obj );
	Vec3Set( mins, 0.0f, 0.0f, 0.0f );
	Vec3Set( maxs, 0.0f, 0.0f, 0.0f );
	numModels = obj->numModels;
	for ( modelIndex = 0; modelIndex < numModels; modelIndex++ )
	{
		if ( obj->models[modelIndex] )
		{
			XModelGetBounds( obj->models[modelIndex], modelMin, modelMax );
			Vec3Add( mins, modelMin, mins );
			Vec3Add( maxs, modelMax, maxs );
		}
	}
	Vec3Copy( mins, obj->mins );
	Vec3Copy( maxs, obj->maxs );
}

#line 1006
/*
=============
DObjCreate
=============
*/
void DObjCreate( DObjModel_s *dobjModels, unsigned int numModels, XAnimTree_s *tree, char *buf, unsigned int entnum )
{
	DObj_s *obj;
	int i;
	int newNumModels;
	int boneIndex;
	DObjModel_s *modelInfo;
	XModel *model;
	int numBones;
	const char *boneName;
	unsigned int name;
	int modelIndex;
	int localBoneIndex;

	assert( dobjModels );
	assert( numModels > 0 );
	assert( (unsigned)numModels <= DOBJ_MAX_SUBMODELS );

	obj = (DObj_s *)buf;
	assert( obj );
	obj->skel = NULL;
	obj->timeStamp = 0;
	obj->duplicateParts = 0;
	obj->ignoreCollision = 0;
	DObjSetTree( obj, tree );
	if ( tree )
		tree->entnum = entnum;
	newNumModels = 0;
	boneIndex = 0;
	for ( i = 0, modelInfo = dobjModels; i < numModels; i++, modelInfo++ )
	{
		model = modelInfo->model;
		obj->models[newNumModels] = model;
		obj->modelParents[newNumModels] = UNDEFINED_PART;
		obj->matOffset[newNumModels] = boneIndex;
		if ( modelInfo->ignoreCollision )
			obj->ignoreCollision |= 1 << i;
		if ( i )
		{
			numBones = model->parts->numBones;
#line 1064
			assert( numBones );
			assert( numBones < DOBJ_MAX_PARTS );
			boneName = modelInfo->boneName;
			if ( boneName && boneName[0] )
			{
				name = SL_FindString( boneName );
				if ( name )
				{
					for ( modelIndex = 0; modelIndex < newNumModels; modelIndex++ )
					{
						localBoneIndex = XModelGetBoneIndex( obj->models[modelIndex], name );
						if ( localBoneIndex >= 0 )
						{
							obj->modelParents[newNumModels] = localBoneIndex + obj->matOffset[modelIndex];
							goto setmodel;
						}
					}
				}
				PrintMsg( "WARNING: Part '%s' not found in model '%s' or any of its descendants\n", boneName, obj->models[0]->name );
#line 1086
				assert( obj->modelParents[newNumModels] == UNDEFINED_PART );
			}
		}
setmodel:
		if ( model )
		{
			int nextBoneIndex = boneIndex + model->parts->numBones;
			if ( nextBoneIndex >= DOBJ_MAX_PARTS )
			{
				Com_Error( ERR_DROP, "dobj for xmodel '%s' has more than %d bones", obj->models[0]->name, DOBJ_MAX_PARTS - 1 );
				break;
			}
			boneIndex = nextBoneIndex;
		}
		newNumModels++;
	}
#line 1103
	assert( newNumModels == (unsigned char)newNumModels );
	obj->numModels = newNumModels;
	assert( boneIndex == (unsigned char)boneIndex );
	obj->numBones = boneIndex;

	assert( newNumModels > 0 );
	DObjComputeBounds( obj );
}

/* Dead-code reconstruction (not original source).
 * Complete original CoD2 Xbox SP clone/free family, corroborated by the Mac
 * free body. Tool membership and nonprofiling spelling are inferred.
 */
void SL_AddRefToString( unsigned int stringValue );

#line 1120
void DObjClone( const DObj_s *from, XAnimTree_s *tree, char *buf )
{
	DObj_s *obj;

	obj = (DObj_s *)buf;
#line 1126
	assert( obj );
	memcpy( obj, from, sizeof( DObj_s ) );
	obj->skel = NULL;
	if ( obj->duplicateParts && obj->duplicateParts != g_empty )
		SL_AddRefToString( obj->duplicateParts );
	DObjSetTree( obj, tree );
}

/*
=============
DObjFree
=============
*/
#line 1142
void DObjFree( DObj_s *obj )
{
	XAnimTree_s *tree;

#line 1147
	assert( obj );
	tree = obj->tree;
	if ( tree )
	{
#line 1152
		assert( tree->anims );
		assert( obj->animToModel );
		obj->animToModel = NULL;
		obj->tree = NULL;
	}
#line 1159
	assert( g_empty );
	if ( obj->duplicateParts )
	{
		if ( obj->duplicateParts != g_empty )
		{
			SL_RemoveRefToStringOfLen( obj->duplicateParts,
				DOBJ_MAX_PART_BITS * sizeof( int ) + strlen( SL_ConvertToString( obj->duplicateParts ) + DOBJ_MAX_PART_BITS * sizeof( int ) ) + 1 );
		}
		obj->duplicateParts = 0;
	}
}

/* Dead-code reconstruction (not original source).
 * Complete original CoD2 Xbox SP creation-parameter extraction, including
 * all six original assertion contracts. Tool inclusion is inferred.
 */
int XModelNumBones( const XModel *model );
unsigned short *XModelBoneNames( XModel *model );

#line 123
bool DObjIgnoreCollision( const DObj_s *obj, int modelIndex )
{
	return ( obj->ignoreCollision & ( 1 << modelIndex ) ) != 0;
}

#line 1168
void DObjGetCreateParms( const DObj_s *obj, DObjModel_s dobjModels[DOBJ_MAX_SUBMODELS],
	unsigned short *numModels, XAnimTree_s **tree, unsigned short *entnum )
{
	int modelIndex;
	int parentModelIndex;
	int boneIndex;

#line 1176
	assert( obj );
	assert( obj->numModels > 0 && obj->numModels <= DOBJ_MAX_SUBMODELS );
	assert( dobjModels );
	assert( numModels );
	assert( tree );

	*numModels = obj->numModels;
	*tree = obj->tree;
	*entnum = obj->tree ? obj->tree->entnum : 0;
	for ( modelIndex = 0; modelIndex < obj->numModels; modelIndex++ )
	{
		dobjModels[modelIndex].model = obj->models[modelIndex];
		dobjModels[modelIndex].boneName = NULL;
		dobjModels[modelIndex].ignoreCollision = DObjIgnoreCollision( obj, modelIndex );
		if ( obj->modelParents[modelIndex] == UNDEFINED_PART )
			continue;
		for ( parentModelIndex = modelIndex - 1; parentModelIndex >= 0; parentModelIndex-- )
		{
			if ( obj->modelParents[modelIndex] >= obj->matOffset[parentModelIndex] )
			{
				boneIndex = obj->modelParents[modelIndex] - obj->matOffset[parentModelIndex];
#line 1204
				assert( boneIndex < XModelNumBones( obj->models[parentModelIndex] ) );
				dobjModels[modelIndex].boneName = SL_ConvertToString( XModelBoneNames( obj->models[parentModelIndex] )[boneIndex] );
				break;
			}
		}
	}
}

/*
Dead-code reconstruction (not original source)

This complete skeleton-allocation/status family follows the timestamp-paired
original CoD2 Xbox SP bodies, immediately before DObjCreateSkel. Original CoD2
Mac bodies independently corroborate allocation size, the mutating existence
check, and clearing. Inclusion in the original tool is inferred from this
source family and neighboring source-version agreement, without an independent
retained literal witness. The sizeof expression is reconstructed for the
existing DSkel definition, whose mat[1] already contains one DObjAnimMat.
*/

#line 1223
int DObjGetAllocSkelSize( const DObj_s *obj )
{
	return sizeof( DSkel ) + (obj->numBones - 1) * sizeof( DObjAnimMat );
}

/*
=============
DObjSkelExists
=============
*/
#line 1236
int DObjSkelExists( const DObj_s *obj, int timeStamp )
{
	if ( obj->timeStamp == timeStamp )
		return obj->skel != NULL;
	obj->skel = NULL;
	return 0;
}

/*
=============
DObjSkelExistsConst
=============
*/
int DObjSkelExistsConst( const DObj_s *obj, int timeStamp )
{
	if ( obj->timeStamp == timeStamp )
		return obj->skel != NULL;
	return 0;
}

/*
=============
DObjSkelClear
=============
*/
#line 1261
void DObjSkelClear( const DObj_s *obj )
{
	obj->timeStamp = 0;
	obj->skel = NULL;
}

#line 1270
/*
=============
DObjCreateSkel
=============
*/
void DObjCreateSkel( const DObj_s *obj, char *buf, int timeStamp )
{
	DSkel *skel;
	int i;

	skel = (DSkel *)buf;
	assert( skel );
	obj->skel = skel;
	obj->timeStamp = timeStamp;
	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
	{
		skel->animPartBits[i] = 0;
		skel->controlPartBits[i] = 0;
		skel->skelPartBits[i] = 0;
	}
}

/* Dead-code reconstruction (not original source).
 * Original CoD2 Mac bodies and paired Xbox SP assertions establish this
 * complete model/bounds accessor interval. Tool membership is inferred.
 */
#line 1301
int DObjGetNumModels( const DObj_s *obj )
{
	return obj->numModels;
}

/*
=============
DObjGetModel
=============
*/
#line 1312
XModel *DObjGetModel( const DObj_s *obj, int modelIndex )
{
	return obj->models[modelIndex];
}

/*
=============
DObjGetBounds
=============
*/
#line 1323
void DObjGetBounds( const DObj_s *obj, float mins[3], float maxs[3] )
{
	assert( obj );
	Vec3Copy( obj->mins, mins );
	Vec3Copy( obj->maxs, maxs );
}

#line 1332
/*
=============
DObjGetRotTransArray
=============
*/
DObjAnimMat *DObjGetRotTransArray( const DObj_s *obj )
{
	assert( obj );
	if ( obj->skel )
		return obj->skel->mat;
	return NULL;
}

#line 1347
/*
=============
DObjGetSkelMatrices
=============
*/
void DObjGetSkelMatrices( const DObj_s *obj, const int *partBits, DObjSkelMat *mats )
{
	int boneCount;
	DObjAnimMat *mat;
	int boneIndex;

	boneCount = obj->numBones;
	assert( boneCount <= DOBJ_MAX_PARTS );

	mat = DObjGetRotTransArray( obj );
	assert( mat );
	for ( boneIndex = 0; boneIndex < boneCount; boneIndex++, mat++ )
	{
		if ( partBits[boneIndex >> 5] & ( 1 << ( boneIndex & 31 ) ) )
			LocalConvertQuatToSkelMat( mat, &mats[boneIndex] );
	}
}

/*
Dead-code reconstruction (not original source).
The complete rotation/translation index setters and their assertion contracts
are reconstructed from the original CoD2 Xbox SP dobj.cpp object. These unused
procedures are discarded by the tool link; their source inclusion is inferred.
*/

/* Dead-code reconstruction (not original source).
 * Original CoD2 Mac bodies and paired Xbox SP assertion contracts.
 */
#line 1380
int DObjGetMatOffset( const DObj_s *obj, int modelIndex )
{
	assert( obj );
	return obj->matOffset[modelIndex];
}

/*
=============
DObjGetBoneInfo
=============
*/
#line 1393
void DObjGetBoneInfo( const DObj_s *obj, XBoneInfo_s **boneInfo )
{
	int size;
	int i;
	int j;
	XModel *model;

	for ( j = 0; j < obj->numModels; j++ )
	{
		model = obj->models[j];
		size = model->parts->numBones;
		for ( i = 0; i < size; i++ )
			*boneInfo++ = &model->boneInfo[i];
	}
}

/*
=============
DObjSetRotTransIndex
=============
*/
#line 1416
int DObjSetRotTransIndex( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS], int boneIndex )
{
	int bit;
	int index;

#line 1423
	assert( obj );
	assert( obj->skel );
	assert( boneIndex >= 0 );
	assert( boneIndex < obj->numBones );

	bit = 1 << ( boneIndex & 31 );
	index = boneIndex >> 5;
	if ( !( partBits[index] & bit ) )
		return 0;
	if ( obj->skel->skelPartBits[index] & bit )
		return 0;
	obj->skel->animPartBits[index] |= bit;
	return 1;
}

/*
=============
DObjSetControlRotTransIndex
=============
*/
#line 1447
int DObjSetControlRotTransIndex( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS], int boneIndex )
{
	int bit;
	int index;

#line 1454
	assert( obj );
	assert( obj->skel );
	assert( boneIndex >= 0 );
	assert( boneIndex < obj->numBones );

	bit = 1 << ( boneIndex & 31 );
	index = boneIndex >> 5;
	if ( !( partBits[index] & bit ) )
		return 0;
	if ( obj->skel->skelPartBits[index] & bit )
		return 0;
	obj->skel->animPartBits[index] |= bit;
	obj->skel->controlPartBits[index] |= bit;
	return 1;
}

/* Dead-code reconstruction (not original source).
 * Complete original CoD2 Mac surface-count helper with paired Xbox assertion.
 */
#line 1480
int DObjGetNumSurfaces( const DObj_s *obj, char *lods )
{
	int numSurfaces;
	int j;
	XModelLodInfo_s *lodInfo;

#line 1487
	assert( lods );
	numSurfaces = 0;
	for ( j = obj->numModels - 1; j >= 0; j-- )
	{
		if ( lods[j] < 0 )
			continue;
		lodInfo = &obj->models[j]->lodInfo[lods[j]];
		if ( lodInfo->surfs )
			numSurfaces += lodInfo->numsurfs;
	}
	return numSurfaces;
}

#line 1504
/*
=============
DObjGetSurface
=============
*/
XSurface_s *DObjGetSurface( const DObj_s *obj, int modelIndex, int surfaceIndex, int lod )
{
	assert( lod >= 0 );
	return obj->models[modelIndex]->lodInfo[lod].surfs->surfs[surfaceIndex];
}

#line 1517
/*
=============
DObjGetSurfaceName
=============
*/
const char *DObjGetSurfaceName( DObj_s *obj, int modelIndex, int subMatIndex, int lod )
{
	unsigned short name;

	assert( lod >= 0 );
	assert( (unsigned)subMatIndex < obj->models[modelIndex]->lodInfo[lod].numsurfs );
	name = obj->models[modelIndex]->lodInfo[lod].surfNames[subMatIndex];
	if ( name )
		return SL_ConvertToString( name );
	return "DEFAULT";
}

#line 1538
/*
=============
DObjGetSurfaces
=============
*/
int DObjGetSurfaces( const DObj_s *obj, DSurface_s *surfaces, int partBits[DOBJ_MAX_PART_BITS], char *lods )
{
	int numModels;
	int surfCount;
	int modelIndex;
	XModel *model;
	XModelLodInfo_s *lodInfo;
	XModelSurfs_s *modelSurfs;
	int numBoneBits;
	int numSurfs;
	int surfIndex;
	int i;
	int boneIndex;
	int bitIndex;
	int shift;
	int invShift;
	int initialTargBoneIndexHigh;
	XSurface_s **surfs;
	int *surfPartBits;
	int *debugPartBits;

	memset( partBits, 0, DOBJ_MAX_PART_BITS * sizeof( int ) );
	numModels = obj->numModels;
	surfCount = 0;
	for ( modelIndex = 0; modelIndex < numModels; modelIndex++ )
	{
		if ( lods[modelIndex] < 0 )
			continue;
		model = obj->models[modelIndex];
		lodInfo = &model->lodInfo[lods[modelIndex]];
		modelSurfs = lodInfo->surfs;
		if ( !modelSurfs )
			continue;
		numBoneBits = ( model->parts->numBones - 1 ) >> 5;
#line 1578
		assert( (unsigned)numBoneBits < DOBJ_MAX_PART_BITS );
		numSurfs = lodInfo->numsurfs;
		if ( surfCount + numSurfs > DOBJ_MAX_SURFS )
		{
			PrintMsg( "ERROR: models with more than %i total surfaces\n", DOBJ_MAX_SURFS );
			for ( i = 0; i < numModels; i++ )
			{
				model = obj->models[i];
				PrintMsg( "  model '%s' lod %i has %i surfaces\n", XModelGetName( model ), lods[i], XModelGetSurfaces( model, &surfs, lods[i], &debugPartBits ) );
			}
			Com_Error( ERR_DROP, "Max surfs exceeded - see console for details" );
		}
		for ( surfIndex = 0; surfIndex < numSurfs; surfIndex++ )
		{
			surfaces[surfCount].modelIndex = modelIndex;
			surfaces[surfCount].surfaceIndex = surfIndex;
			surfCount++;
		}
		boneIndex = obj->matOffset[modelIndex];
		surfPartBits = modelSurfs->partBits;
		initialTargBoneIndexHigh = boneIndex >> 5;
		shift = boneIndex & 31;
		if ( shift )
		{
			invShift = 32 - shift;
			partBits[initialTargBoneIndexHigh] |= surfPartBits[0] << shift;
			bitIndex = initialTargBoneIndexHigh + 1;
			for ( i = 0; i < numBoneBits; i++ )
				partBits[bitIndex++] |= ( (unsigned)surfPartBits[i] >> invShift ) | ( surfPartBits[i + 1] << shift );
			partBits[bitIndex] |= (unsigned)surfPartBits[i] >> invShift;
		}
		else
		{
			for ( i = 0; i <= numBoneBits; i++ )
				partBits[initialTargBoneIndexHigh + i] |= surfPartBits[i];
		}
	}
	return surfCount;
}

#line 1617
/* Dead-code reconstruction (not original source).
 * Original CoD2 Xbox SP assertion strings and body, with Mac body corroboration.
 */
int SL_IsLowercaseString( unsigned int stringValue );
#line 1632
int DObjGetBoneIndex( const DObj_s *obj, unsigned int boneName )
{
#line 1636
	assert( boneName );
#line 1640
	assertMsg( SL_IsLowercaseString( boneName ), va( "%s", SL_ConvertToString( boneName ) ) );
	return DObjGetBoneIndexInternal( obj, boneName );
}

#line 1653
/*
=============
DObjGetBoneName
=============
*/
const char *DObjGetBoneName( const DObj_s *obj, int boneIndex )
{
	int numModels;
	int offset;
	int modelIndex;
	XModel *model;
	int numBones;
	const unsigned short *names;
	int index;

	assert( obj );

	numModels = obj->numModels;
	offset = 0;

#line 1675
	for ( modelIndex = 0; modelIndex < numModels; modelIndex++ )
	{
		model = obj->models[modelIndex];
		names = model->parts->hierarchy->names;
		numBones = model->parts->numBones;
		index = boneIndex - offset;
		assert( index >= 0 );
		if ( index < numBones )
			return SL_ConvertToString( names[index] );
		assertWithInt( numBones >= 0, numBones );
		offset += numBones;
	}
	return NULL;
}

/*
Dead-code reconstruction (not original source).
Original type records preserve the trace result layout; original function
bodies corroborate the inverse transform. Their inclusion here is inferred.
*/
struct DObjTrace_s
{
    float fraction;
    int surfaceflags;
    vec3_t normal;
    unsigned short partName;
    unsigned short partGroup;
};

void LocalInvMatrixTransformVectorQuatTrans( const vec3_t in, const DObjAnimMat *mat, vec3_t out )
{
    vec3_t temp;
    vec3_t axis[3];

    Vec3Sub( in, mat->trans, temp );
    LocalConvertQuatToMat( mat, axis );
#line 1747
    out[0] = temp[0] * axis[0][0] + temp[1] * axis[0][1] + temp[2] * axis[0][2];
    out[1] = temp[0] * axis[1][0] + temp[1] * axis[1][1] + temp[2] * axis[1][2];
    out[2] = temp[0] * axis[2][0] + temp[1] * axis[2][1] + temp[2] * axis[2][2];
}


/*
Dead-code reconstruction (not original source).
Original bodies and sibling diagnostics corroborate this nonprofiling line
trace. Inclusion here is inferred from shared constant placement.
*/
#line 1763
void DObjTraceline( DObj_s *obj, vec3_t start, vec3_t end,
                   unsigned char *priorityMap, DObjTrace_s *trace )
{
    vec3_t delta, center, diff;
    float invL2;
    XModel *model;
    XModelParts_s *modelParts;
    float d2;
    int size;
    DObjAnimMat *boneMatrix;
    DObjAnimMat *hitBoneMatrix;
    vec3_t axis[3];
    float sphereFraction;
    float diff2;
    vec3_t localStart;
    vec3_t localEnd;
    float enterFrac;
    float leaveFrac;
    float solidHitFrac;
    float dist1;
    float dist2;
    float dist;
    int t;
    float *bounds;
    unsigned char bStartSolid;
    unsigned char bEndSolid;
    float sign;
    int localBoneIndex;
    float hitSign;
    int hitT;
    int traceHitT;
    int globalBoneIndex;
    int j;
    unsigned int lowestPriority;
    unsigned int currentPriority;
    unsigned short *names;
    const unsigned char *pos;
    XBoneInfo_s *boneInfo;
    int ignoreCollision;
    unsigned char parentIndex;
    XBoneHierarchy_s *hierarchy;
    unsigned short classification;
    float deltaLengthSq;
    unsigned short classificationArray[DOBJ_MAX_PARTS];
    DSkel *skel;

    trace->surfaceflags = 0;
    trace->partName = 0;
    trace->partGroup = 0;
    Vec3Clear( trace->normal );
    Vec3Sub( end, start, delta );
    deltaLengthSq = Vec3LengthSq( delta );
    if ( deltaLengthSq == 0.0f )
        return;

    boneMatrix = DObjGetRotTransArray( obj );
    if ( !boneMatrix )
        return;

    invL2 = 1.0f / deltaLengthSq;
    skel = obj->skel;
#line 1838
    assert( skel );
#line 1840
    assert( obj->duplicateParts );
    pos = (const unsigned char *)SL_ConvertToString( obj->duplicateParts ) + DOBJ_MAX_PART_BITS * sizeof( int );
#line 1844
    assertVec3NotNaN( start );
    assertVec3NotNaN( end );

    hitT = -1;
    traceHitT = -1;
    hitSign = 0.0f;
    globalBoneIndex = 0;
    lowestPriority = 2;
    solidHitFrac = trace->fraction;
    hitBoneMatrix = NULL;
    for ( j = 0; j < obj->numModels; j++ )
    {
        model = obj->models[j];
        modelParts = model->parts;
        hierarchy = modelParts->hierarchy;
        size = modelParts->numBones;
        names = hierarchy->names;
        ignoreCollision = obj->ignoreCollision & (1 << j);
        for ( localBoneIndex = 0; localBoneIndex < size;
              localBoneIndex++, globalBoneIndex++, boneMatrix++ )
        {
            classification = modelParts->partClassification[localBoneIndex];
            currentPriority = priorityMap[classification];
            if ( pos[0] - 1 == globalBoneIndex )
            {
                pos += 2;
                if ( currentPriority == 1 )
                {
                    classification = classificationArray[pos[-1] - 1];
                    currentPriority = priorityMap[classification];
                }
            }
            else if ( currentPriority == 1 )
            {
                if ( localBoneIndex < modelParts->numRootBones )
                {
                    parentIndex = obj->modelParents[j];
                    if ( parentIndex == UNDEFINED_PART )
                        classification = 0;
                    else
                        classification = classificationArray[parentIndex];
                }
                else
                {
                    classification = classificationArray[globalBoneIndex -
                        hierarchy->parentList[localBoneIndex - modelParts->numRootBones]];
                }
                currentPriority = priorityMap[classification];
            }
            classificationArray[globalBoneIndex] = classification;

            if ( ignoreCollision )
                continue;
            boneInfo = &model->boneInfo[localBoneIndex];
            if ( boneInfo->radiusSquared == 0.0f )
                continue;
#line 1904
            assert( skel->skelPartBits[globalBoneIndex >> 5] & (1 << (globalBoneIndex & 31)) );
            if ( currentPriority < lowestPriority )
                continue;
#line 1909
            assertVec4NotNaN( boneMatrix->quat );
            assertVec3NotNaN( boneMatrix->trans );

            LocalMatrixTransformVectorQuatTrans( boneInfo->offset, boneMatrix, center );
            Vec3Sub( start, center, diff );
            sphereFraction = -Vec3Dot( delta, diff ) * invL2;
            if ( sphereFraction < 1.0f )
            {
                if ( sphereFraction > 0.0f )
                {
                    Vec3Mad( diff, sphereFraction, delta, diff );
                    d2 = Vec3LengthSq( diff );
                }
                else
                {
                    d2 = Vec3LengthSq( diff );
                }
            }
            else
            {
                Vec3Sub( end, center, diff );
                d2 = Vec3LengthSq( diff );
            }

            diff2 = boneInfo->radiusSquared - d2;
            if ( diff2 <= 0.0f )
                continue;
            if ( currentPriority == lowestPriority &&
                 sphereFraction - (float)sqrt( diff2 * invL2 ) >= trace->fraction )
                continue;

            LocalInvMatrixTransformVectorQuatTrans( start, boneMatrix, localStart );
            LocalInvMatrixTransformVectorQuatTrans( end, boneMatrix, localEnd );
#line 1947
            assertVec3NotNaN( localStart );
            assertVec3NotNaN( localEnd );

            enterFrac = 0.0f;
            leaveFrac = currentPriority == lowestPriority ? trace->fraction : solidHitFrac;
            bStartSolid = true;
            bEndSolid = true;
            sign = -1.0f;
            bounds = boneInfo->bounds[0];
            for ( ;; )
            {
#line 1963
                assertVec3NotNaN( bounds );
                for ( t = 0; t < 3; t++ )
                {
                    dist1 = (localStart[t] - bounds[t]) * sign;
                    dist2 = (localEnd[t] - bounds[t]) * sign;
                    if ( dist1 > 0.0f )
                    {
                        if ( dist2 > 0.0f )
                            goto nextBone;
                        bStartSolid = false;
                        dist = dist1 - dist2;
#line 1977
                        assert( dist > 0 );
                        if ( dist1 > dist * enterFrac )
                        {
                            enterFrac = dist1 / dist;
                            if ( enterFrac >= leaveFrac )
                                goto nextBone;
                            hitSign = sign;
                            hitT = t;
                        }
                    }
                    else if ( dist2 > 0.0f )
                    {
                        bEndSolid = false;
                        dist = dist1 - dist2;
#line 1991
                        assert( dist < 0 );
                        if ( dist1 > dist * leaveFrac )
                        {
                            leaveFrac = dist1 / dist;
                            if ( enterFrac >= leaveFrac )
                                goto nextBone;
                        }
                    }
                }
                if ( sign == 1.0f )
                    break;
                sign = 1.0f;
                bounds = boneInfo->bounds[1];
            }

            if ( bStartSolid )
            {
                if ( !bEndSolid )
                    continue;
                if ( Vec2Dot( delta, start ) > 0.0f )
                    continue;
                trace->fraction = 0.0f;
                trace->partName = names[localBoneIndex];
                trace->partGroup = classification;
                if ( delta[0] == 0.0f && delta[1] == 0.0f )
                    trace->normal[2] = -SIGN( delta[2] );
                else
                {
                    Vec2Copy( start, trace->normal );
                    Vec2Normalize( trace->normal );
                }
                return;
            }

            if ( currentPriority == lowestPriority )
            {
                if ( enterFrac >= trace->fraction )
                    continue;
            }
            else
            {
                lowestPriority = currentPriority;
            }
            trace->fraction = enterFrac;
#line 2047
            sanityCheckWithFloat( trace->fraction >= 0.0f && trace->fraction <= 1.0f, trace->fraction );
            trace->partName = names[localBoneIndex];
            trace->partGroup = classification;
#line 2050
            assert( hitT >= 0 );
            assert( hitT < 3 );
            traceHitT = hitT;
            hitBoneMatrix = boneMatrix;
nextBone:
            ;
        }
    }

    if ( hitBoneMatrix )
    {
#line 2061
        assert( traceHitT >= 0 );
        assert( traceHitT < 3 );
        LocalConvertQuatToMat( hitBoneMatrix, axis );
        Vec3Scale( axis[traceHitT], hitSign, trace->normal );
    }
}

/* Dead-code reconstruction (not original source).
 * Complete original CoD2 Mac and paired Xbox SP geometry-trace helper.
 * The shared trace_t declaration is provided by xmodel.h.
 */
#line 2085
int XModelTraceLine( const XModel *model, trace_t *results, const DObjAnimMat *boneMtxList,
                    vec3_t localStart, vec3_t localEnd, int contentmask );

/*
=============
DObjGeomTraceline
=============
*/
#line 2076
void DObjGeomTraceline( DObj_s *obj, vec3_t localStart, vec3_t localEnd, int contentmask, DObjTrace_s *results )
{
	trace_t trace;
	DObjAnimMat *boneMtxList;
	XModelParts_s *modelParts;
	int modelIndex;
	int boneIndex;
	unsigned short *names;

	trace.fraction = results->fraction;
	results->partName = 0;
	results->partGroup = 0;
#line 2091
	sanityCheckWithFloat( trace.fraction >= 0.0f && trace.fraction <= 1.0f, trace.fraction );
	Vec3Clear( trace.normal );
	trace.surfaceFlags = 0;
	boneMtxList = DObjGetRotTransArray( obj );
	if ( boneMtxList )
	{
		for ( modelIndex = 0; modelIndex < obj->numModels; modelIndex++ )
		{
			modelParts = obj->models[modelIndex]->parts;
			names = modelParts->hierarchy->names;
			boneIndex = XModelTraceLine( obj->models[modelIndex], &trace, boneMtxList, localStart, localEnd, contentmask );
			if ( boneIndex >= 0 )
				results->partName = names[boneIndex];
			boneMtxList += modelParts->numBones;
		}
	}
	results->fraction = trace.fraction;
#line 2114
	sanityCheckWithFloat( results->fraction >= 0.0f && results->fraction <= 1.0f, results->fraction );
	results->surfaceflags = trace.surfaceFlags;
	Vec3Copy( trace.normal, results->normal );
}

float XModelGetLodOutDist( const XModel *model );
int XModelGetLodForDist( const XModel *model, float dist );

/*
=============
DObjGetLodForDist
=============
*/
#line 2125
int DObjGetLodForDist( const DObj_s *obj, int modelIndex, float dist )
{
	return XModelGetLodForDist( obj->models[modelIndex], dist );
}

/*
=============
DObjGetLodOutDist
=============
*/
#line 2131
float DObjGetLodOutDist( const DObj_s *obj )
{
	int modelIndex;
	float lodOutDistCur;
	float lodOutDistMax;

	lodOutDistMax = 0.0f;
	for ( modelIndex = 0; modelIndex < obj->numModels; modelIndex++ )
	{
		lodOutDistCur = XModelGetLodOutDist( obj->models[modelIndex] );
		if ( lodOutDistMax < lodOutDistCur )
			lodOutDistMax = lodOutDistCur;
	}
	return lodOutDistMax;
}

#line 2152
/*
=============
DObjCalcAnim
=============
*/
void DObjCalcAnim( const DObj_s *obj, int *partBits )
{
	DSkel *skel;
	int setPartBits[DOBJ_MAX_PART_BITS];
	bool allSet;
	int i;
	int boneIndex;
	DObjAnimMat *mat;
	int modelIndex;
	XModelParts_s *parts;
	int boneCount;
	const short *quats;

	assert( obj );

	skel = obj->skel;
	assert( skel );

	allSet = true;
	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
	{
		setPartBits[i] = skel->animPartBits[i] | ~partBits[i];
		if ( ~setPartBits[i] )
			allSet = false;
	}
	if ( allSet )
		return;

	for ( i = 0; i < DOBJ_MAX_PART_BITS; i++ )
		skel->animPartBits[i] |= partBits[i];

	boneIndex = 0;
	mat = skel->mat;
	for ( modelIndex = 0; modelIndex < obj->numModels; modelIndex++ )
	{
		parts = obj->models[modelIndex]->parts;
		for ( boneCount = parts->numRootBones; boneCount; boneCount-- )
		{
			if ( !( setPartBits[boneIndex >> 5] & ( 1 << ( boneIndex & 31 ) ) ) )
			{
				Vec3Set( mat->quat, 0.0f, 0.0f, 0.0f );
				mat->quat[3] = 1.0f;
				Vec3Set( mat->trans, 0.0f, 0.0f, 0.0f );
			}
			mat++;
			boneIndex++;
		}
		quats = parts->quats;
		boneCount = parts->numBones - parts->numRootBones;
		while ( boneCount )
		{
			if ( !( setPartBits[boneIndex >> 5] & ( 1 << ( boneIndex & 31 ) ) ) )
			{
				mat->quat[0] = quats[0] * ( 1.0f / 32767 );
				mat->quat[1] = quats[1] * ( 1.0f / 32767 );
				mat->quat[2] = quats[2] * ( 1.0f / 32767 );
				mat->quat[3] = quats[3] * ( 1.0f / 32767 );
				Vec3Set( mat->trans, 0.0f, 0.0f, 0.0f );
			}
			boneCount--;
			mat++;
			boneIndex++;
			quats += 4;
		}
	}
}

/*
=============
DObjDumpInfo
=============
*/
void DObjDumpInfo( const DObj_s *obj )
{
	int numModels;
	int boneIndex;
	int modelIndex;
	XModel *model;
	int numBones;
	const unsigned char *duplicate;

	if ( !obj )
	{
		PrintMsg( "No Dobj\n" );
		return;
	}
	PrintMsg( "\nModels:\n" );
	numModels = obj->numModels;
	boneIndex = 0;
	for ( modelIndex = 0; modelIndex < numModels; modelIndex++ )
	{
		model = obj->models[modelIndex];
		PrintMsg( "%d: '%s'\n", boneIndex, model->name );
		boneIndex += model->parts->numBones;
	}
	PrintMsg( "\nBones:\n" );
	numBones = obj->numBones;
	for ( boneIndex = 0; boneIndex < numBones; boneIndex++ )
		PrintMsg( "Bone %d: '%s'\n", boneIndex, DObjGetBoneName( obj, boneIndex ) );
	if ( obj->duplicateParts )
	{
		PrintMsg( "\nPart duplicates:\n" );
		for ( duplicate = (const unsigned char *)SL_ConvertToString( obj->duplicateParts ) + DOBJ_MAX_PART_BITS * sizeof( int ); *duplicate; duplicate += 2 )
			PrintMsg( "%d ('%s') -> %d ('%s')\n", duplicate[0] - 1, DObjGetBoneName( obj, duplicate[0] - 1 ), duplicate[1] - 1,
					  DObjGetBoneName( obj, duplicate[1] - 1 ) );
	}
	else
	{
		PrintMsg( "\nNo part duplicates.\n" );
	}
	PrintMsg( "\n" );
}

/* Dead-code reconstruction (not original source).
 * Original CoD2 Mac and paired Xbox SP tree and bone-count accessors.
 */
#line 1696
XAnimTree_s *DObjGetTree( const DObj_s *obj )
{
	assert( obj );
	return obj->tree;
}

/*
=============
DObjNumBones
=============
*/
#line 1728
int DObjNumBones( const DObj_s *obj )
{
	return obj->numBones;
}


/* Dead-code reconstruction (not original source).
 * Complete original CoD2 Mac/Xbox contents, local-tag, and model setters.
 * FastSinCos and vec3_origin use the existing ordinary com_math provider.
 * Source inclusion, nonprofiling syntax, and placement are inferred.
 */
int XModelGetContents( const XModel *model );
void FastSinCos( float radians, float *sinOut, float *cosOut );
extern const vec3_t vec3_origin;
#line 2242
int DObjHasContents( DObj_s *obj, int contentmask )
{
	int i;
	for ( i = 0; i < obj->numModels; i++ )
	{
		if ( XModelGetContents( obj->models[i] ) & contentmask )
			return 1;
	}
	return 0;
}

/*
=============
DObjSetLocalTagInternal
=============
*/
#line 2261
void DObjSetLocalTagInternal( const DObj_s *obj, const vec3_t trans, const vec3_t angles, int boneIndex )
{
	DObjAnimMat *rotTrans;
	float sy, cy, sp, cp, sr, cr;

	rotTrans = DObjGetRotTransArray( obj );
	if ( !rotTrans )
		return;
	rotTrans += boneIndex;
	if ( angles )
	{
		FastSinCos( angles[1] * ( M_PI / 360.0 ), &sy, &cy );
		FastSinCos( angles[0] * ( M_PI / 360.0 ), &sp, &cp );
		FastSinCos( angles[2] * ( M_PI / 360.0 ), &sr, &cr );
		rotTrans->quat[0] = sr * cp * cy - cr * sp * sy;
		rotTrans->quat[1] = cr * sp * cy + sr * cp * sy;
		rotTrans->quat[2] = cr * cp * sy - sr * sp * cy;
		rotTrans->quat[3] = cr * cp * cy + sr * sp * sy;
	}
	else
	{
		Vec3Clear( rotTrans->quat );
		rotTrans->quat[3] = 1.0f;
	}
	rotTrans->transWeight = 0.0f;
	Vec3Copy( trans, rotTrans->trans );
}

/*
=============
DObjSetControlTagAngles
=============
*/
#line 2307
int DObjSetControlTagAngles( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS], unsigned int tagName, vec3_t angles )
{
	int boneIndex;
	boneIndex = DObjGetBoneIndex( obj, tagName );
	if ( boneIndex < 0 || !DObjSetControlRotTransIndex( obj, partBits, boneIndex ) )
		return 0;
	DObjSetLocalTagInternal( obj, vec3_origin, angles, boneIndex );
	return 1;
}

/*
=============
DObjSetLocalTag
=============
*/
#line 2327
int DObjSetLocalTag( const DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS], unsigned int tagName, const vec3_t trans, const vec3_t angles )
{
	int boneIndex;
	boneIndex = DObjGetBoneIndex( obj, tagName );
	if ( boneIndex < 0 || !DObjSetRotTransIndex( obj, partBits, boneIndex ) )
		return 0;
	DObjSetLocalTagInternal( obj, trans, angles, boneIndex );
	return 1;
}

/*
=============
DObjSetLocalBoneIndex
=============
*/
#line 2347
int DObjSetLocalBoneIndex( DObj_s *obj, int partBits[DOBJ_MAX_PART_BITS], int boneIndex, const vec3_t trans, const vec3_t angles )
{
	if ( !DObjSetRotTransIndex( obj, partBits, boneIndex ) )
		return 0;
	DObjSetLocalTagInternal( obj, trans, angles, boneIndex );
	return 1;
}

/*
=============
DObjSetModel
=============
*/
#line 2362
void DObjSetModel( DObj_s *obj, const XModel *model )
{
	obj->skel = &model->parts->skel;
	obj->numBones = model->parts->numBones;
	obj->models[0] = (XModel *)model;
}
