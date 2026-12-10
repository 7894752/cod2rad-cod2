/*
Dead-code reconstruction (not original source)
<crtdbg.h> keeps array new (CRT new2.obj) without a project copy of "bad allocation".
The complete five-function algorithm below is reconstructed from the original
CoD4 x86/x64 tool bodies. Its membership in the original CoD2 unit is unproved.
Function/local names, const vec3_t spelling, flat allocation shapes and linkage
remain hypotheses. Allocators use external linkage; math helpers use static.
Ordinary array new infers the older CoD2 CRT's observed null-return contract.
A throwing custom handler can differ from the later nothrow form.
The coefficient identifiers and assertion expressions are observed in the later
tools. Their lines 221/264 are not recovered CoD2 lines; this reconstruction uses
the existing project assertion framework at its actual source locations.
The strict even-step recurrence and pointer-sized clear preserve observed
behavior. Evidence and all remaining guesses are recorded in the private packet.
*/
#include "cmdline.h"
#include "../common/q_shared.h"
#include "../src/universal/assertive.h"
#include <crtdbg.h>

/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - recovered harmonics data.
===========================================================================
*/
/*
The table values come from the original image. Their identifiers describe the
sequences; the original table identifiers have not been recovered. The two
shortened large factorial values are preserved. The bitmap counter name and
integer type are preserved in later tool symbols.
*/
static const double factorial[17] =
{
	1.0, 1.0, 2.0, 6.0, 24.0, 120.0, 720.0, 5040.0, 40320.0, 362880.0, 3628800.0, 39916800.0, 479001600.0,
	6227020800.0, 87178291200.0, 130767436800.0, 2092278988800.0
};

static const double oddFactorial[9] =
{
	1.0, 1.0, 3.0, 15.0, 105.0, 945.0, 10395.0, 135135.0, 2027025.0
};

int bmpFileIndex;

#define HSH_COEFF_COUNT_MEM 9
#define SH_COEFF_COUNT_MEM 81

/*
=============
HarmonicNormalizationFactor
=============
*/
static double HarmonicNormalizationFactor( int degree, int order, double solidAngle )
{
	return sqrt( ( ( 2 * degree + 1 ) * factorial[degree - order] )
		/ ( solidAngle * factorial[degree + order] ) );
}

/*
=============
EvaluateAssociatedLegendre
=============
*/
static double EvaluateAssociatedLegendre( int degree, int order, double coordinate )
{
	double diagonal = oddFactorial[order];

	if ( order > 0 )
	{
		double radialSquared = 1.0 - coordinate * coordinate;

		if ( order & 1 )
			diagonal *= sqrt( radialSquared );
		for ( int step = 2; step < order; step += 2 )
			diagonal *= radialSquared;
	}

	if ( degree == order )
		return diagonal;

	double previous = diagonal;
	double current = ( 2 * order + 1 ) * coordinate * diagonal;
	for ( int k = order + 2; k <= degree; ++k )
	{
		double next = ( ( 2 * k - 1 ) * coordinate * current
			- ( k + order - 1 ) * previous ) / ( k - order );
		previous = current;
		current = next;
	}
	return current;
}

static float EvaluateHarmonicBasis( int degree, int order, double solidAngle,
	double phi, double coordinate )
{
	int absoluteOrder = abs( order );
	double normalization = HarmonicNormalizationFactor( degree, absoluteOrder, solidAngle );
	double polynomial = EvaluateAssociatedLegendre( degree, absoluteOrder, coordinate );

	if ( order == 0 )
		return (float)( normalization * polynomial );

	double angular;
	if ( order > 0 )
		angular = cos( order * phi );
	else
		angular = sin( -order * phi );

	return (float)( sqrt( 2.0 ) * normalization * angular * polynomial );
}

/*
=============
AllocateHemisphericalHarmonicBasis
=============
*/
float *AllocateHemisphericalHarmonicBasis( const vec3_t *directions, int directionCount )
{
	float *coefficients = new float[directionCount * HSH_COEFF_COUNT_MEM];
	if ( !coefficients )
		ErrorMsg( "Couldn't allocate %i bytes for %i hemispherical harmonic basis vectors",
			sizeof( float ) * directionCount * HSH_COEFF_COUNT_MEM, directionCount );

	memset( coefficients, 0, sizeof( coefficients ) );
	for ( int directionIndex = 0; directionIndex < directionCount; ++directionIndex )
	{
		double coordinate = 2 * directions[directionIndex][2] - 1;
		double phi = atan2( (double)directions[directionIndex][1],
			(double)directions[directionIndex][0] );
		int coeffIndex = 0;

		for ( int degree = 0; degree < 3; ++degree )
		{
			for ( int order = -degree; order <= degree; ++order )
			{
				coefficients[directionIndex * HSH_COEFF_COUNT_MEM + coeffIndex] =
					EvaluateHarmonicBasis( degree, order, 2 * M_PI, phi, coordinate );
				++coeffIndex;
			}
		}
		assert( coeffIndex == HSH_COEFF_COUNT_MEM );
	}
	return coefficients;
}

/*
=============
AllocateSphericalHarmonicBasis
=============
*/
float *AllocateSphericalHarmonicBasis( const vec3_t *directions, int directionCount )
{
	float *coefficients = new float[directionCount * SH_COEFF_COUNT_MEM];
	if ( !coefficients )
		ErrorMsg( "Couldn't allocate %i bytes for %i hemispherical harmonic basis vectors",
			sizeof( float ) * directionCount * SH_COEFF_COUNT_MEM, directionCount );

	memset( coefficients, 0, sizeof( coefficients ) );
	for ( int directionIndex = 0; directionIndex < directionCount; ++directionIndex )
	{
		double coordinate = directions[directionIndex][2];
		double phi = atan2( (double)directions[directionIndex][1],
			(double)directions[directionIndex][0] );
		int coeffIndex = 0;

		for ( int degree = 0; degree < 9; ++degree )
		{
			for ( int order = -degree; order <= degree; ++order )
			{
				coefficients[directionIndex * SH_COEFF_COUNT_MEM + coeffIndex] =
					EvaluateHarmonicBasis( degree, order, 4 * M_PI, phi, coordinate );
				++coeffIndex;
			}
		}
		assert( coeffIndex == SH_COEFF_COUNT_MEM );
	}
	return coefficients;
}

/*
Dead-code reconstruction (not original source)

The complete eight-function bitmap family below follows the contiguous original
CoD4 x86/x64 tool bodies immediately after the harmonic basis allocators. Its
presence in CoD2 remains inferred from the existing harmonic table/counter
interval and the early 255.0f and 1/32 literal placement. Names, const spelling
and linkage are descriptive reconstructions, not recovered original source.
The bitmap counter name/type/owner is authenticated by the later CoD5 MAP.

The real WinGDI bitmap structures and stdio declarations are already provided
by cmdline.h. The existing ftol(float) provider is used because the original
x86 conversions contain its float temporary, 2^-30 bias and FISTP sequence;
the x64 implementation instead uses floorf(value + 0.5f). No new assembly is
introduced. The ordinary Windows min/max expressions preserve the observed
ordered clamp decisions. Original source spelling and exceptional conversion
behavior across platforms are not claimed.

The point routine intentionally has no file output and no image initialization,
as in the complete original bodies. The hemispherical coefficient renderer
uses the positive square root directly, without the allocator's remapping.
*/
#include "../src/universal/com_math.h"

static void WriteHarmonicBitmapBytes( const byte *pixels, int width, int height )
{
	char filename[1024];
	sprintf( filename, "zz_%04i.bmp", bmpFileIndex );
	FILE *file = fopen( filename, "wb" );
	if ( !file )
		return;

	++bmpFileIndex;
	int pixelCount = width * height;
	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER infoHeader;
	memset( &fileHeader, 0, sizeof( fileHeader ) );
	memset( &infoHeader, 0, sizeof( infoHeader ) );

	fileHeader.bfType = 0x4D42;
	fileHeader.bfSize = sizeof( fileHeader ) + sizeof( infoHeader ) + 3 * pixelCount;
	fileHeader.bfOffBits = sizeof( fileHeader ) + sizeof( infoHeader );
	infoHeader.biSize = sizeof( infoHeader );
	infoHeader.biWidth = width;
	infoHeader.biHeight = height;
	infoHeader.biPlanes = 1;
	infoHeader.biBitCount = 24;

	fwrite( &fileHeader, sizeof( fileHeader ), 1, file );
	fwrite( &infoHeader, sizeof( infoHeader ), 1, file );
	fwrite( pixels, pixelCount, 3, file );
	fclose( file );
}

/*
=============
WriteHarmonicBitmapFloats
=============
*/
void WriteHarmonicBitmapFloats( const vec3_t *pixels, int width, int height )
{
	char filename[1024];
	sprintf( filename, "zz_%04i.bmp", bmpFileIndex );
	FILE *file = fopen( filename, "wb" );
	if ( !file )
		return;

	int pixelCount = width * height;
	++bmpFileIndex;
	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER infoHeader;
	memset( &fileHeader, 0, sizeof( fileHeader ) );
	memset( &infoHeader, 0, sizeof( infoHeader ) );

	fileHeader.bfType = 0x4D42;
	fileHeader.bfSize = sizeof( fileHeader ) + sizeof( infoHeader ) + 3 * pixelCount;
	fileHeader.bfOffBits = sizeof( fileHeader ) + sizeof( infoHeader );
	infoHeader.biSize = sizeof( infoHeader );
	infoHeader.biWidth = width;
	infoHeader.biHeight = height;
	infoHeader.biPlanes = 1;
	infoHeader.biBitCount = 24;

	fwrite( &fileHeader, sizeof( fileHeader ), 1, file );
	fwrite( &infoHeader, sizeof( infoHeader ), 1, file );
	for ( int pixelIndex = 0; pixelIndex < pixelCount; ++pixelIndex )
	{
		fputc( ftol( 255.0f * min( 1.0f, max( 0.0f, pixels[pixelIndex][2] ) ) ), file );
		fputc( ftol( 255.0f * min( 1.0f, max( 0.0f, pixels[pixelIndex][1] ) ) ), file );
		fputc( ftol( 255.0f * min( 1.0f, max( 0.0f, pixels[pixelIndex][0] ) ) ), file );
	}
	fclose( file );
}


enum { HARMONIC_BITMAP_SIDE = 32, HARMONIC_SPHERE_BITMAP_WIDTH = 2 * HARMONIC_BITMAP_SIDE };

/*
=============
PackHarmonicBitmapPixel
=============
*/
static void PackHarmonicBitmapPixel( const vec3_t rgb, byte *bgr )
{
	bgr[2] = (byte)ftol( 255.0f * min( 1.0f, max( 0.0f, rgb[0] ) ) );
	bgr[1] = (byte)ftol( 255.0f * min( 1.0f, max( 0.0f, rgb[1] ) ) );
	bgr[0] = (byte)ftol( 255.0f * min( 1.0f, max( 0.0f, rgb[2] ) ) );
}

/*
=============
WriteHarmonicDirectionHemisphere
=============
*/
void WriteHarmonicDirectionHemisphere( const vec3_t direction )
{
	byte image[HARMONIC_BITMAP_SIDE][HARMONIC_BITMAP_SIDE][3];
	memset( image, 0, sizeof( image ) );
	for ( int row = 0; row < (int)ARRAY_COUNT( image ); ++row )
	{
		float y = ( row + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE );
		y = y * 2.0f - 1.0f;
		for ( int column = 0; column < (int)ARRAY_COUNT( image[0] ); ++column )
		{
			float x = ( column + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE );
			x = x * 2.0f - 1.0f;
			float radialSquared = 1.0f - ( x * x + y * y );
			if ( radialSquared < 0.0f )
				continue;
			float z = sqrt( radialSquared );
			float value = direction[0] * x + direction[1] * y + direction[2] * z;
			if ( value > 0.0f )
			{
				vec3_t rgb = { value, value, value };
				PackHarmonicBitmapPixel( rgb, image[row][column] );
			}
		}
	}
	WriteHarmonicBitmapBytes( &image[0][0][0], ARRAY_COUNT( image[0] ), ARRAY_COUNT( image ) );
}

/*
=============
WriteHarmonicDirectionSphere
=============
*/
void WriteHarmonicDirectionSphere( const vec3_t direction )
{
	byte image[HARMONIC_BITMAP_SIDE][HARMONIC_SPHERE_BITMAP_WIDTH][3];
	memset( image, 0, sizeof( image ) );
	for ( int row = 0; row < (int)ARRAY_COUNT( image ); ++row )
	{
		float y = ( row + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE ) * 2.0f - 1.0f;
		for ( int column = 0; column < (int)ARRAY_COUNT( image[0] ) / 2; ++column )
		{
			float x = ( column + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE ) * 2.0f - 1.0f;
			float radialSquared = 1.0f - ( x * x + y * y );
			if ( radialSquared < 0.0f )
				continue;
			float z = sqrt( radialSquared );
			float value = direction[0] * x + direction[1] * y + direction[2] * z;
			if ( value > 0.0f )
			{
				vec3_t rgb = { value, value, value };
				PackHarmonicBitmapPixel( rgb, image[row][column] );
			}

			z = -z;
			value = direction[0] * x + direction[1] * y + direction[2] * z;
			if ( value > 0.0f )
			{
				vec3_t rgb = { value, value, value };
				PackHarmonicBitmapPixel( rgb, image[row][column + ARRAY_COUNT( image[0] ) / 2] );
			}
		}
	}
	WriteHarmonicBitmapBytes( &image[0][0][0], ARRAY_COUNT( image[0] ), ARRAY_COUNT( image ) );
}

/*
=============
RasterizeHarmonicDirectionPoints
=============
*/
void RasterizeHarmonicDirectionPoints( const vec3_t *directions, int directionCount )
{
	byte image[HARMONIC_BITMAP_SIDE][HARMONIC_SPHERE_BITMAP_WIDTH][3];
	for ( int directionIndex = 0; directionIndex < directionCount; ++directionIndex )
	{
		int column = ftol( ( directions[directionIndex][0] + 1.0f ) * 0.5f * HARMONIC_BITMAP_SIDE );
		int row = ftol( ( directions[directionIndex][1] + 1.0f ) * 0.5f * HARMONIC_BITMAP_SIDE );
		if ( directions[directionIndex][2] < 0.0f )
			column += HARMONIC_BITMAP_SIDE;
		PackHarmonicBitmapPixel( colorRed, image[row][column] );
	}
}

/*
=============
WriteSphericalHarmonicBitmap
=============
*/
void WriteSphericalHarmonicBitmap( const float *coefficients[3], int bandCount )
{
	byte image[HARMONIC_BITMAP_SIDE][HARMONIC_SPHERE_BITMAP_WIDTH][3];
	memset( image, 0, sizeof( image ) );
	for ( int row = 0; row < (int)ARRAY_COUNT( image ); ++row )
	{
		float y = ( row + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE ) * 2.0f - 1.0f;
		for ( int column = 0; column < (int)ARRAY_COUNT( image[0] ) / 2; ++column )
		{
			float x = ( column + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE ) * 2.0f - 1.0f;
			float radialSquared = 1.0f - ( x * x + y * y );
			if ( radialSquared < 0.0f )
				continue;
			double z = sqrt( (double)radialSquared );
			double phi = atan2( y, x );
			vec3_t positive = { 0.0f, 0.0f, 0.0f };
			vec3_t negative = { 0.0f, 0.0f, 0.0f };
			for ( int degree = 0; degree < bandCount; ++degree )
			{
				for ( int order = -degree; order <= degree; ++order )
				{
					int index = degree * ( degree + 1 ) + order;
					float basis = EvaluateHarmonicBasis( degree, order, 4 * M_PI, phi, z );
					positive[0] += coefficients[0][index] * basis;
					positive[1] += coefficients[1][index] * basis;
					positive[2] += coefficients[2][index] * basis;

					basis = EvaluateHarmonicBasis( degree, order, 4 * M_PI, phi, -z );
					negative[0] += coefficients[0][index] * basis;
					negative[1] += coefficients[1][index] * basis;
					negative[2] += coefficients[2][index] * basis;
				}
			}
			PackHarmonicBitmapPixel( positive, image[row][column] );
			PackHarmonicBitmapPixel( negative, image[row][column + ARRAY_COUNT( image[0] ) / 2] );
		}
	}
	WriteHarmonicBitmapBytes( &image[0][0][0], ARRAY_COUNT( image[0] ), ARRAY_COUNT( image ) );
}

/*
=============
WriteHemisphericalHarmonicBitmap
=============
*/
void WriteHemisphericalHarmonicBitmap( const float *coefficients[3], int bandCount )
{
	byte image[HARMONIC_BITMAP_SIDE][HARMONIC_BITMAP_SIDE][3];
	memset( image, 0, sizeof( image ) );
	for ( int row = 0; row < (int)ARRAY_COUNT( image ); ++row )
	{
		float y = ( row + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE ) * 2.0f - 1.0f;
		for ( int column = 0; column < (int)ARRAY_COUNT( image[0] ); ++column )
		{
			float x = ( column + 0.5f ) * ( 1.0f / HARMONIC_BITMAP_SIDE ) * 2.0f - 1.0f;
			float radialSquared = 1.0f - ( x * x + y * y );
			if ( radialSquared < 0.0f )
				continue;
			double z = sqrt( (double)radialSquared );
			double phi = atan2( y, x );
			vec3_t rgb = { 0.0f, 0.0f, 0.0f };
			for ( int degree = 0; degree < bandCount; ++degree )
			{
				for ( int order = -degree; order <= degree; ++order )
				{
					int index = degree * ( degree + 1 ) + order;
					float basis = EvaluateHarmonicBasis( degree, order, 2 * M_PI, phi, z );
					rgb[0] += coefficients[0][index] * basis;
					rgb[1] += coefficients[1][index] * basis;
					rgb[2] += coefficients[2][index] * basis;
				}
			}
			PackHarmonicBitmapPixel( rgb, image[row][column] );
		}
	}
	WriteHarmonicBitmapBytes( &image[0][0][0], ARRAY_COUNT( image[0] ), ARRAY_COUNT( image ) );
}
