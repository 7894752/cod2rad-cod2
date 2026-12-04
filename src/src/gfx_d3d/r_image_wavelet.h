/*
===========================================================================
Call of Duty 2 (2005) - wavelet image decompression (gfx_d3d), as linked into cod2rad (2006).
The decode state layout and the three Huffman tables are identical to the ones in the CoD5 cod2rad.
===========================================================================
*/
#ifndef R_IMAGE_WAVELET_H
#define R_IMAGE_WAVELET_H

struct WaveletHuffmanDecode
{
	short value;
	short bits;
};

struct WaveletDecode
{
	unsigned short value;
	unsigned short bit;
	const unsigned char *data;
	int width;
	int height;
	int channels;
	int bpp;
	int mipLevel;
	bool dataInitialized;
};

void Wavelet_DecompressLevel( unsigned char *src, unsigned char *dst, WaveletDecode *decode );

#endif
