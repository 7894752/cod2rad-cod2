/*
===========================================================================
Call of Duty 2 (2005) - script memory tree (src/script/scr_memorytree.cpp),
as linked into cod2rad (2006).
===========================================================================
*/
#include <string.h>
#include "../universal/assertive.h"
int marker_scr_memorytree;
enum
{
	MEMORY_NODE_BITS = 16,
	MEMORY_NODE_COUNT = 1 << MEMORY_NODE_BITS,
};

#include "scr_memorytree.h"
#define NUM_BUCKETS			256

#define ERR_DROP			1

enum
{
	MT_TYPE_EMPTY,
	MT_TYPE_THREAD,
	MT_TYPE_VECTOR,
	MT_TYPE_NOTETRACK,
	MT_TYPE_ANIM_TREE,
	MT_TYPE_SMALL_ANIM_TREE,
	MT_TYPE_EXTERNAL,
};

struct MemoryNode
{
	unsigned short prev;
	unsigned short next;
	unsigned int padding;
};

/*
=============
__declspec
=============
*/
typedef struct __declspec(align(128))
{
	MemoryNode nodes[MEMORY_NODE_COUNT];
	unsigned char leftBits[NUM_BUCKETS];
	unsigned char numBits[NUM_BUCKETS];
	unsigned char logBits[NUM_BUCKETS];
	unsigned short head[MEMORY_NODE_BITS + 1];
	int totalAlloc;
	int totalAllocBuckets;
} scrMemTreeGlob_t;

struct scrMemTreeDebugGlob_t
{
	unsigned char mt_usage[MEMORY_NODE_COUNT];
	unsigned char mt_usage_size[MEMORY_NODE_COUNT];
};

extern "C" void Com_Error( int code, const char *fmt, ... );
extern "C" void *Z_VirtualAllocInternal( int size );
extern "C" void Z_VirtualFreeInternal( void *ptr );
const char *SL_DebugConvertToString( unsigned int stringValue );

static const char *mt_type_names[] =
{
	"empty",
	"thread",
	"vector",
	"notetrack",
	"anim tree",
	"small anim tree",
	"external",
	"temp",
	"surface",
	"anim part",
	"model part",
	"model part map",
	"duplicate parts",
	"script parse",
	"script string",
	"class",
	"tag info",
	"animscripted",
	"config string",
	"debugger string",
};

scrMemTreePub_t scrMemTreePub;
static scrMemTreeGlob_t scrMemTreeGlob;
static scrMemTreeDebugGlob_t scrMemTreeDebugGlob;

/*
Dead-code reconstruction (not original source)

MT_GetSubTreeSize and MT_DumpTree are complete original CoD2 APIs, independently
present in the Mac i386 and paired Xbox SP images. The Xbox diagnostic body
uses the same source-file literal as MT_GetScore, before MT_GetScore in the
original unit. Their membership in the original tool is inferred from that
retained first-file-user position. Exact original lexical source is not known.
The existing allocator globals, node types and type-name table are reused.
*/
void Com_Printf( const char *format, ... );

#line 125
static int MT_GetSubTreeSize( int nodeNum )
{
	MemoryNode *node;

	if ( !nodeNum )
		return 0;
	node = &scrMemTreeGlob.nodes[nodeNum];
	return MT_GetSubTreeSize( node->prev ) + MT_GetSubTreeSize( node->next ) + 1;
}

#line 200
/*
=============
MT_NodeInfoString
=============
*/
static const char *MT_NodeInfoString( unsigned int nodeNum )
{
	int type;

	type = scrMemTreeDebugGlob.mt_usage[nodeNum];
	if ( !type )
		return "<FREE>";
	return va( "%s: '%s' (%d)", mt_type_names[type], SL_DebugConvertToString( nodeNum ), scrMemTreeDebugGlob.mt_usage_size[nodeNum] );
}

/*
Dead-code reconstruction (not original source)

The complete Xbox debug diagnostic includes allocated-node/type reporting and
three assertions; the Mac release body preserves the subtree and final-total
reporting core. The tool already has the same debug arrays and type-name table.
The allocation-count temporary name and array-bound spelling are inferred.
The assertion lines below are observed Xbox lines, not recovered tool lines.
*/
#line 150
void MT_DumpTree( void )
{
	int size;
	int subTreeSize;
	int totalAlloc = 0;
	int totalAllocBuckets = 0;
	int totalBuckets;
	int allocatedBuckets[sizeof( mt_type_names ) / sizeof( mt_type_names[0] )];
	unsigned int nodeNum;

	memset( allocatedBuckets, 0, sizeof( allocatedBuckets ) );
	Com_Printf( "********************************\n" );
	for ( nodeNum = 0; nodeNum < MEMORY_NODE_COUNT; ++nodeNum )
	{
		int type = scrMemTreeDebugGlob.mt_usage[nodeNum];
		if ( type )
		{
			Com_Printf( "%s\n", MT_NodeInfoString( nodeNum ) );
			size = scrMemTreeDebugGlob.mt_usage_size[nodeNum];
			++totalAlloc;
			allocatedBuckets[type] += 1 << size;
			totalAllocBuckets += 1 << size;
		}
	}
#line 177
	assert( scrMemTreeGlob.totalAlloc == totalAlloc );
	assert( scrMemTreeGlob.totalAllocBuckets == totalAllocBuckets );

	Com_Printf( "********************************\n" );
	totalBuckets = scrMemTreeGlob.totalAllocBuckets;
	for ( size = 0; size <= MEMORY_NODE_BITS; ++size )
	{
		subTreeSize = MT_GetSubTreeSize( scrMemTreeGlob.head[size] );
		totalBuckets += subTreeSize * ( 1 << size );
		Com_Printf( "%d subtree has %d * %d = %d free buckets\n",
			size, subTreeSize, 1 << size, subTreeSize * ( 1 << size ) );
	}

	Com_Printf( "********************************\n" );
	for ( int type = 1; type < sizeof( mt_type_names ) / sizeof( mt_type_names[0] ); ++type )
		Com_Printf( "'%s' allocated: %d\n", mt_type_names[type], allocatedBuckets[type] );

	Com_Printf( "********************************\n" );
	Com_Printf( "total memory alloc buckets: %d (%d instances)\n",
		scrMemTreeGlob.totalAllocBuckets, scrMemTreeGlob.totalAlloc );
	Com_Printf( "total memory free buckets: %d\n",
		( 1 << MEMORY_NODE_BITS ) - 1 - scrMemTreeGlob.totalAllocBuckets );
	Com_Printf( "********************************\n" );
#line 207
	assert( totalBuckets == (1 << MEMORY_NODE_BITS) - 1 );
}

/*
=============
MT_InitBits
=============
*/
static void MT_InitBits( void )
{
	int i;
	int bits;
	int temp;

	for ( i = 0; i < NUM_BUCKETS; i++ )
	{
		bits = 0;
		for ( temp = i; temp; temp >>= 1 )
		{
			if ( temp & 1 )
				bits++;
		}
		scrMemTreeGlob.numBits[i] = bits;

		for ( bits = 8; i & ( ( 1 << bits ) - 1 ); bits-- )
			;
		scrMemTreeGlob.leftBits[i] = bits;

		bits = 0;
		for ( temp = i; temp; temp >>= 1 )
			bits++;
		scrMemTreeGlob.logBits[i] = bits;
	}
}

#line 248
/*
=============
MT_GetScore
=============
*/
static int MT_GetScore( int num )
{
	unsigned int low;
	unsigned int high;
	int score;
	int bits;

	assert( num );
	num = MEMORY_NODE_COUNT - num;
	assert( num );
	low = (unsigned char)num;
	high = ( num >> 8 ) & 0xFF;
	score = num - scrMemTreeGlob.numBits[high] - scrMemTreeGlob.numBits[low];
	bits = scrMemTreeGlob.leftBits[low];
	if ( !low )
		bits += scrMemTreeGlob.leftBits[high];
	return ( 1 << bits ) + score;
}

#line 272
/*
=============
MT_AddMemoryNode
=============
*/
static void MT_AddMemoryNode( int newNode, int size )
{
	unsigned short *parentNode;
	int node;
	int newScore;
	int nodeNum;
	int level;
	int score;

#line 289
	assert( size >= 0 && size <= MEMORY_NODE_BITS );

	parentNode = &scrMemTreeGlob.head[size];
	node = *parentNode;
	if ( node )
	{
		newScore = MT_GetScore( newNode );
		nodeNum = 0;
		level = MEMORY_NODE_COUNT;
		do
		{
#line 302
			assert( newNode != node );
			score = MT_GetScore( node );

			assert( score != newScore );
			if ( score < newScore )
			{
				for ( ;; )
				{

					assert( node == *parentNode );
					assert( node != newNode );
					*parentNode = newNode;
					scrMemTreeGlob.nodes[newNode] = scrMemTreeGlob.nodes[node];
					if ( !node )
						return;

					level >>= 1;

#line 321
					assert( node != nodeNum );
					if ( node < nodeNum )
					{
						parentNode = &scrMemTreeGlob.nodes[newNode].prev;
						nodeNum -= level;
					}
					else
					{
						parentNode = &scrMemTreeGlob.nodes[newNode].next;
						nodeNum += level;
					}
					newNode = node;
					node = *parentNode;
				}
			}

			level >>= 1;

			assert( newNode != nodeNum );
			if ( newNode < nodeNum )
			{
				parentNode = &scrMemTreeGlob.nodes[node].prev;
				nodeNum -= level;
			}
			else
			{
				parentNode = &scrMemTreeGlob.nodes[node].next;
				nodeNum += level;
			}
			node = *parentNode;
		}
		while ( node );
	}

	*parentNode = newNode;
	scrMemTreeGlob.nodes[newNode].prev = 0;
	scrMemTreeGlob.nodes[newNode].next = 0;
}

#line 356
/*
=============
MT_RemoveMemoryNode
=============
*/
static bool MT_RemoveMemoryNode( int oldNode, int size )
{
	int node;
	unsigned short *parentNode;
	int prevScore;
	int nextScore;
	int nodeNum;
	int level;
	MemoryNode oldNodeValue;
	MemoryNode tempNodeValue;
	assert( size >= 0 && size <= MEMORY_NODE_BITS );

	nodeNum = 0;
	level = MEMORY_NODE_COUNT;
	parentNode = &scrMemTreeGlob.head[size];
	for ( node = *parentNode; node; node = *parentNode )
	{
		if ( oldNode == node )
		{
			oldNodeValue = scrMemTreeGlob.nodes[oldNode];
			for ( ;; )
			{
				if ( !oldNodeValue.prev )
				{
					oldNode = oldNodeValue.next;
					*parentNode = oldNode;
					if ( !oldNode )
						return true;
					parentNode = &scrMemTreeGlob.nodes[oldNode].next;
				}
				else if ( !oldNodeValue.next )
				{
					oldNode = oldNodeValue.prev;
					*parentNode = oldNode;
					parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
				}
				else
				{
					prevScore = MT_GetScore( oldNodeValue.prev );
					nextScore = MT_GetScore( oldNodeValue.next );

#line 406
					assert( prevScore != nextScore );
					if ( prevScore < nextScore )
					{
						oldNode = oldNodeValue.next;
						*parentNode = oldNode;
						parentNode = &scrMemTreeGlob.nodes[oldNode].next;
					}
					else
					{
						oldNode = oldNodeValue.prev;
						*parentNode = oldNode;
						parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
					}
				}

				assert( oldNode );
				tempNodeValue = oldNodeValue;
				oldNodeValue = scrMemTreeGlob.nodes[oldNode];
				scrMemTreeGlob.nodes[oldNode] = tempNodeValue;
			}
		}

		if ( oldNode == nodeNum )
			return false;
		level >>= 1;
		if ( oldNode < nodeNum )
		{
			parentNode = &scrMemTreeGlob.nodes[node].prev;
			nodeNum -= level;
		}
		else
		{
			parentNode = &scrMemTreeGlob.nodes[node].next;
			nodeNum += level;
		}
	}
	return false;
}

#line 446
/*
=============
MT_RemoveHeadMemoryNode
=============
*/
static void MT_RemoveHeadMemoryNode( int size )
{
	int oldNode;
	unsigned short *parentNode;
	int prevScore;
	int nextScore;
	MemoryNode oldNodeValue;
	MemoryNode tempNodeValue;
	assert( size >= 0 && size <= MEMORY_NODE_BITS );

	parentNode = &scrMemTreeGlob.head[size];
	oldNode = *parentNode;
#line 462
	oldNodeValue = scrMemTreeGlob.nodes[oldNode];
	for ( ;; )
	{
		if ( !oldNodeValue.prev )
		{
			oldNode = oldNodeValue.next;
			*parentNode = oldNode;
			if ( !oldNode )
				return;
			parentNode = &scrMemTreeGlob.nodes[oldNode].next;
		}
		else if ( !oldNodeValue.next )
		{
			oldNode = oldNodeValue.prev;
			*parentNode = oldNode;
			parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
		}
		else
		{
			prevScore = MT_GetScore( oldNodeValue.prev );
			nextScore = MT_GetScore( oldNodeValue.next );

#line 488
			assert( prevScore != nextScore );
			if ( prevScore < nextScore )
			{
				oldNode = oldNodeValue.next;
				*parentNode = oldNode;
				parentNode = &scrMemTreeGlob.nodes[oldNode].next;
			}
			else
			{
				oldNode = oldNodeValue.prev;
				*parentNode = oldNode;
				parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
			}
		}

		assert( oldNode );
		tempNodeValue = oldNodeValue;
		oldNodeValue = scrMemTreeGlob.nodes[oldNode];
		scrMemTreeGlob.nodes[oldNode] = tempNodeValue;
	}
}

/*
=============
MT_Init
=============
*/
void MT_Init( void )
{
	int i;

	scrMemTreePub.mt_buffer = (char *)scrMemTreeGlob.nodes;
	MT_InitBits();
	memset( scrMemTreeGlob.head, 0, sizeof( scrMemTreeGlob.head ) );
	scrMemTreeGlob.nodes[0].prev = 0;
	scrMemTreeGlob.nodes[0].next = 0;
	for ( i = 0; i < MEMORY_NODE_BITS; i++ )
		MT_AddMemoryNode( 1 << i, i );
	scrMemTreeGlob.totalAlloc = 0;
	scrMemTreeGlob.totalAllocBuckets = 0;
	memset( scrMemTreeDebugGlob.mt_usage, 0, sizeof( scrMemTreeDebugGlob.mt_usage ) );
	memset( scrMemTreeDebugGlob.mt_usage_size, 0, sizeof( scrMemTreeDebugGlob.mt_usage_size ) );
}

/*
=============
MT_Error
=============
*/
static void MT_Error( const char *funcName, int numBytes )
{
	Com_Error( ERR_DROP, "%s: failed allocation of %d bytes for script usage", funcName, numBytes );
}

#line 550
/*
=============
MT_GetSize
=============
*/
static int MT_GetSize( int numBytes )
{
	int numBuckets;
	assert( numBytes > 0 );
	if ( numBytes < MEMORY_NODE_COUNT )
	{
		numBuckets = ( numBytes + MT_NODE_SIZE - 1 ) / MT_NODE_SIZE - 1;
		if ( numBuckets <= NUM_BUCKETS - 1 )
			return scrMemTreeGlob.logBits[numBuckets];
		return scrMemTreeGlob.logBits[numBuckets >> 8] + 8;
	}
	MT_Error( "MT_GetSize: max allocation exceeded", numBytes );
	return 0;
}

#line 569
/*
=============
MT_AllocIndex
=============
*/
unsigned short MT_AllocIndex( int numBytes, int type )
{
	int nodeNum;
	int size;
	int newSize;

	size = MT_GetSize( numBytes );
	assert( size >= 0 && size <= MEMORY_NODE_BITS );
	for ( newSize = size; ; newSize++ )
	{
		if ( newSize > MEMORY_NODE_BITS )
		{
			MT_Error( "MT_AllocIndex", numBytes );
			return 0;
		}
		nodeNum = scrMemTreeGlob.head[newSize];
		if ( nodeNum ) break;
	}
	MT_RemoveHeadMemoryNode( newSize );
	while ( newSize != size )
	{
		newSize--;
		MT_AddMemoryNode( nodeNum + ( 1 << newSize ), newSize );
	}
	assertWithInt( nodeNum >= 0 && nodeNum < MEMORY_NODE_COUNT, nodeNum );
	scrMemTreeGlob.totalAlloc++;
	scrMemTreeGlob.totalAllocBuckets += 1 << size;

#line 604
	assert( type );
	assertWithString( !scrMemTreeDebugGlob.mt_usage[nodeNum], MT_NodeInfoString( nodeNum ) );
	assertWithString( !scrMemTreeDebugGlob.mt_usage_size[nodeNum], MT_NodeInfoString( nodeNum ) );
	scrMemTreeDebugGlob.mt_usage[nodeNum] = type;
	scrMemTreeDebugGlob.mt_usage_size[nodeNum] = size;
	return nodeNum;
}

#line 627
/*
=============
MT_FreeIndex
=============
*/
void MT_FreeIndex( unsigned int nodeNum, int numBytes )
{
	int size;
	int lowBit;

	size = MT_GetSize( numBytes );
	assert( size >= 0 && size <= MEMORY_NODE_BITS );
	assert( nodeNum > 0 && nodeNum < MEMORY_NODE_COUNT );

	scrMemTreeGlob.totalAlloc--;
	scrMemTreeGlob.totalAllocBuckets -= 1 << size;

#line 645
	assert( scrMemTreeDebugGlob.mt_usage[nodeNum] );
	assertWithString( scrMemTreeDebugGlob.mt_usage_size[nodeNum] == size, MT_NodeInfoString( nodeNum ) );
	scrMemTreeDebugGlob.mt_usage[nodeNum] = 0;
	scrMemTreeDebugGlob.mt_usage_size[nodeNum] = 0;

	for ( ;; )
	{

		assert( size <= MEMORY_NODE_BITS );
		lowBit = 1 << size;

		assert( nodeNum == (nodeNum & ~(lowBit - 1)) );
		if ( size == MEMORY_NODE_BITS || !MT_RemoveMemoryNode( nodeNum ^ lowBit, size ) )
			break;
		nodeNum &= ~lowBit;
		size++;
	}
	MT_AddMemoryNode( nodeNum, size );
}

#line 669
/*
=============
MT_SafeFreeIndex
=============
*/
static void MT_SafeFreeIndex( unsigned int nodeNum )
{
	int size;
	int lowBit;
	unsigned int nodeIndex;
	assert( nodeNum > 0 && nodeNum < MEMORY_NODE_COUNT );

	nodeIndex = nodeNum;
	for ( size = 0; ; size++ )
	{
#line 686
		assert( size <= MEMORY_NODE_BITS );
		lowBit = 1 << size;

		assert( nodeIndex == (nodeIndex & ~(lowBit - 1)) );
		if ( MT_RemoveMemoryNode( nodeIndex, size ) )
			break;
		if ( size == MEMORY_NODE_BITS )
		{
			nodeIndex = nodeNum;
			for ( size = 0; ; size++ )
			{
#line 709
				assert( size <= MEMORY_NODE_BITS );
				lowBit = 1 << size;

				assert( nodeIndex == (nodeIndex & ~(lowBit - 1)) );
				if ( size == MEMORY_NODE_BITS || !MT_RemoveMemoryNode( nodeIndex ^ lowBit, size ) )
					break;
				nodeIndex &= ~lowBit;
			}
			MT_AddMemoryNode( nodeIndex, size );
			return;
		}
		nodeIndex &= ~lowBit;
	}
	MT_AddMemoryNode( nodeIndex, size );
}

/*
=============
MT_InitForceAlloc
=============
*/
unsigned char *MT_InitForceAlloc( void )
{
	memset( scrMemTreeDebugGlob.mt_usage, 0, sizeof( scrMemTreeDebugGlob.mt_usage ) );
	scrMemTreeGlob.totalAlloc = 0;
	scrMemTreeGlob.totalAllocBuckets = 0;
	memset( scrMemTreeDebugGlob.mt_usage_size, 0, sizeof( scrMemTreeDebugGlob.mt_usage_size ) );
	return (unsigned char *)Z_VirtualAllocInternal( MEMORY_NODE_COUNT / 8 );
}

#line 758
/*
=============
MT_ForceAllocIndex
=============
*/
void MT_ForceAllocIndex( unsigned char *allocBits, unsigned int nodeNum, int numBytes )
{
	int size;
	int count;

	size = MT_GetSize( numBytes );
	assert( size >= 0 && size <= MEMORY_NODE_BITS );

	scrMemTreeGlob.totalAlloc++;
	scrMemTreeGlob.totalAllocBuckets += 1 << size;

#line 776
	assertWithString( !scrMemTreeDebugGlob.mt_usage[nodeNum], MT_NodeInfoString( nodeNum ) );
	assertWithString( !scrMemTreeDebugGlob.mt_usage_size[nodeNum], MT_NodeInfoString( nodeNum ) );
	scrMemTreeDebugGlob.mt_usage[nodeNum] = MT_TYPE_EXTERNAL;
	scrMemTreeDebugGlob.mt_usage_size[nodeNum] = size;

	for ( count = 1 << size; count; count-- )
	{
		allocBits[nodeNum >> 3] |= 1 << ( nodeNum & 7 );
		nodeNum++;
	}
}

/*
=============
MT_FinishForceAlloc
=============
*/
void MT_FinishForceAlloc( unsigned char *allocBits )
{
	int nodeNum;

	for ( nodeNum = 1; nodeNum < MEMORY_NODE_COUNT; nodeNum++ )
	{
		if ( !( allocBits[nodeNum >> 3] & ( 1 << ( nodeNum & 7 ) ) ) )
			MT_SafeFreeIndex( nodeNum );
	}
	Z_VirtualFreeInternal( allocBits );
}
