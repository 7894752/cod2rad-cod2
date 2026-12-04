/*
===========================================================================
Call of Duty 2 (2005) - script memory tree allocator (script/scr_memorytree).
===========================================================================
*/
#ifndef SCR_MEMORYTREE_H
#define SCR_MEMORYTREE_H

#define MT_NODE_SIZE		8

struct scrMemTreePub_t
{
	char *mt_buffer;
};

extern scrMemTreePub_t scrMemTreePub;

void MT_Init( void );
unsigned short MT_AllocIndex( int numBytes, int type );
void MT_FreeIndex( unsigned int nodeNum, int numBytes );
unsigned char *MT_InitForceAlloc( void );
void MT_ForceAllocIndex( unsigned char *allocBits, unsigned int nodeNum, int numBytes );
void MT_FinishForceAlloc( unsigned char *allocBits );

#endif
