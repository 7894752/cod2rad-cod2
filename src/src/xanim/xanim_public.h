/* Skeletal animation matrices and transforms. */

#ifndef __XANIM_PUBLIC_H__
#define __XANIM_PUBLIC_H__

typedef struct DObjAnimMat_s
{
	float quat[4];
	float trans[3];
	float transWeight;
} DObjAnimMat;

typedef struct DObjSkelMat_s
{
	float axis[3][4];
	float origin[4];
} DObjSkelMat;

#define DOBJ_MAX_PART_BITS		4

struct DSkel
{
	int animPartBits[DOBJ_MAX_PART_BITS];
	int controlPartBits[DOBJ_MAX_PART_BITS];
	int skelPartBits[DOBJ_MAX_PART_BITS];
	DObjAnimMat mat[1];
};
#line 306
__inline void LocalConvertQuatToMat( const DObjAnimMat *mat, vec3_t axis[3] )
{
	vec3_t scaledQuat;
	float xx, xy, xz, xw;
	float yy, yz, yw;
	float zz, zw;

	Vec3Scale( mat->quat, mat->transWeight, scaledQuat );
	xx = scaledQuat[0] * mat->quat[0];
	xy = scaledQuat[0] * mat->quat[1];
	xz = scaledQuat[0] * mat->quat[2];
	xw = scaledQuat[0] * mat->quat[3];
	yy = scaledQuat[1] * mat->quat[1];
	yz = scaledQuat[1] * mat->quat[2];
	yw = scaledQuat[1] * mat->quat[3];
	zz = scaledQuat[2] * mat->quat[2];
	zw = scaledQuat[2] * mat->quat[3];
	axis[0][0] = 1.0f - (yy + zz);
	axis[0][1] = xy + zw;
	axis[0][2] = xz - yw;
	axis[1][0] = xy - zw;
	axis[1][1] = 1.0f - (xx + zz);
	axis[1][2] = yz + xw;
	axis[2][0] = xz + yw;
	axis[2][1] = yz - xw;
	axis[2][2] = 1.0f - (xx + yy);
	assertVec3NotNaN( axis[0] );
	assertVec3NotNaN( axis[1] );
	assertVec3NotNaN( axis[2] );
}

__inline void LocalConvertQuatToSkelMat( const DObjAnimMat *mat, DObjSkelMat *skelMat )
{
	vec3_t scaledQuat;
	float xx, xy, xz, xw;
	float yy, yz, yw;
	float zz, zw;

#line 348
	assertVec4NotNaN( mat->quat );
	Vec3Scale( mat->quat, mat->transWeight, scaledQuat );
	xx = scaledQuat[0] * mat->quat[0];
	xy = scaledQuat[0] * mat->quat[1];
	xz = scaledQuat[0] * mat->quat[2];
	xw = scaledQuat[0] * mat->quat[3];
	yy = scaledQuat[1] * mat->quat[1];
	yz = scaledQuat[1] * mat->quat[2];
	yw = scaledQuat[1] * mat->quat[3];
	zz = scaledQuat[2] * mat->quat[2];
	zw = scaledQuat[2] * mat->quat[3];
	skelMat->axis[0][0] = 1.0f - (yy + zz);
	skelMat->axis[0][1] = xy + zw;
	skelMat->axis[0][2] = xz - yw;
	skelMat->axis[0][3] = 0.0f;
	skelMat->axis[1][0] = xy - zw;
	skelMat->axis[1][1] = 1.0f - (xx + zz);
	skelMat->axis[1][2] = yz + xw;
	skelMat->axis[1][3] = 0.0f;
	skelMat->axis[2][0] = xz + yw;
	skelMat->axis[2][1] = yz - xw;
	skelMat->axis[2][2] = 1.0f - (xx + yy);
	skelMat->axis[2][3] = 0.0f;

#line 379
	assertVec3NotNaN( skelMat->axis[0] );
	assertVec3NotNaN( skelMat->axis[1] );
	assertVec3NotNaN( skelMat->axis[2] );
	Vec3Copy( mat->trans, skelMat->origin );
	skelMat->origin[3] = 1.0f;
}

__inline void LocalMatrixTransformVectorQuatTrans( const vec3_t in, const DObjAnimMat *mat, vec3_t out )
{
	vec3_t axis[3];

	LocalConvertQuatToMat( mat, axis );
	out[0] = in[0] * axis[0][0] + in[1] * axis[1][0] + in[2] * axis[2][0] + mat->trans[0];
	out[1] = in[0] * axis[0][1] + in[1] * axis[1][1] + in[2] * axis[2][1] + mat->trans[1];
	out[2] = in[0] * axis[0][2] + in[1] * axis[1][2] + in[2] * axis[2][2] + mat->trans[2];
}


#endif
