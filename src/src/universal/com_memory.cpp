#line 1 "\\projects\\cod2src\\src\\universal\\com_memory.cpp"
#include <windows.h>
#include <stddef.h>
#include "../../common/q_shared.h"
#include "assertive.h"
#include "dvar.h"
#include "com_memory.h"
int marker_com_memory;
#define HUNK_MAGIC				0x89537892
#define HUNK_FREE_MAGIC			0x89537893
#define HUNK_MAX_ALIGNEMT		4096
#define FILE_HASH_SIZE			1024

struct fileData_s
{
	void *data;
	fileData_s *next;
	unsigned char type;
	char name[1];
};

struct hunkUsed_t
{
	int permanent;
	int temp;
};

struct hunkHeader_t
{
	unsigned int magic;
	int size;
	const char *name;
	int dummy;
};

bool Sys_IsMainThread( void );
bool Sys_IsRenderThread( void );
long FS_HashFileName( const char *fname, int hashSize );
int FS_LoadStack( void );
void Com_Memset( void *dest, int val, int count );
int Sys_Milliseconds( void );
static fileData_s *com_hunkData = NULL;
static fileData_s *com_fileDataHashTable[FILE_HASH_SIZE];
const struct dvar_s *com_dedicated;
static int g_largeLocalPos;
static unsigned char *s_hunkData = NULL;
static unsigned char *s_origHunkData = NULL;
static int s_hunkTotal;
static hunkUsed_t hunk_low;
static hunkUsed_t hunk_high;

/*
=============
Z_FreeInternal
=============
*/
void Z_FreeInternal( void *ptr )
{
	free( ptr );
}

/*
=============
Z_VirtualFreeInternal
=============
*/
void Z_VirtualFreeInternal( void *ptr )
{
	VirtualFree( ptr, 0, MEM_RELEASE );
}

/*
=============
Z_VirtualDecommitInternal
=============
*/
void Z_VirtualDecommitInternal( void *ptr, int size )
{
	VirtualFree( ptr, size, MEM_DECOMMIT );
}

/*
=============
Z_MallocFailed
=============
*/
#line 220
static void Z_MallocFailed( int size )
{
	assertFail( va( "Z_Malloc: failed to allocate %d bytes", size ) );
	Com_Printf( "Z_Malloc: failed to allocate %d bytes\n", size );
	Com_Error( ERR_FATAL, "Z_Malloc: EXE_ERR_OUT_OF_MEMORY" );
}

/*
=============
Z_TryMallocGarbageInternal
=============
*/
static void *Z_TryMallocGarbageInternal( int size )
{
	return malloc( size );
}

/*
=============
Z_TryMallocInternal
=============
*/
void *Z_TryMallocInternal( int size )
{
	void *buf;

	buf = Z_TryMallocGarbageInternal( size );
	if ( buf )
		Com_Memset( buf, 0, size );
	return buf;
}

/*
=============
Z_MallocInternal
=============
*/
void *Z_MallocInternal( int size )
{
	void *buf;

	buf = Z_TryMallocInternal( size );
	if ( !buf )
		Z_MallocFailed( size );
	return buf;
}

/*
=============
Z_MallocGarbageInternal
=============
*/
void *Z_MallocGarbageInternal( int size )
{
	void *buf;

	buf = Z_TryMallocGarbageInternal( size );
	if ( !buf )
		Z_MallocFailed( size );
	return buf;
}

/*
=============
Z_TryVirtualAllocInternal
=============
*/
void *Z_TryVirtualAllocInternal( int size )
{
	return VirtualAlloc( NULL, size, MEM_COMMIT, PAGE_READWRITE );
}

/*
=============
Z_VirtualAllocInternal
=============
*/
#line 519
void *Z_VirtualAllocInternal( int size )
{
	void *buf;

	buf = Z_TryVirtualAllocInternal( size );
	if ( !buf )
	{
		assertFail( va( "Z_VirtualAlloc: failed to allocate %d bytes", size ) );
		Com_Printf( "Z_VirtualAlloc: failed to allocate %d bytes\n", size );
		Com_Error( ERR_FATAL, "Z_VirtualAlloc: EXE_ERR_OUT_OF_MEMORY" );
	}
	return buf;
}

/*
=============
Z_VirtualReserveInternal
=============
*/
void *Z_VirtualReserveInternal( int size )
{
	return VirtualAlloc( NULL, size, MEM_RESERVE, PAGE_READWRITE );
}

#line 547
/*
=============
Z_VirtualCommitInternal
=============
*/
void Z_VirtualCommitInternal( void *ptr, int size )
{
	if ( !VirtualAlloc( ptr, size, MEM_COMMIT, PAGE_READWRITE ) )
	{
		assertFail( va( "Z_VirtualCommit: failed to allocate %d bytes", size ) );
		Com_Printf( "Z_VirtualCommit: failed to allocate %d bytes\n", size );
		Com_Error( ERR_FATAL, "Z_VirtualCommit: EXE_ERR_OUT_OF_MEMORY" );
	}
}

/*
=============
CopyStringInternal
=============
*/
char *CopyStringInternal( const char *in )
{
	char *out;

	out = (char *)Z_MallocInternal( strlen( in ) + 1 );
	strcpy( out, in );
	return out;
}

/*
=============
ReplaceStringInternal
=============
*/
void ReplaceStringInternal( char **str, const char *in )
{
	unsigned int len;
	char *s;

	len = strlen( in );
	s = *str;
	if ( !s || strlen( s ) < len )
	{
		if ( s )
			Z_FreeInternal( s );
		s = (char *)Z_MallocInternal( len + 1 );
		*str = s;
	}
	strcpy( s, in );
}
#line 732
/* Dead-code reconstruction (not original source).
   Published page-touch routine, corroborated by original memory-access bounds
   and checksum output. Its inclusion here is inferred. */

void Com_TouchMemory( void ) {
	int start, end;
	int i, j;
	int sum;

	start = Sys_Milliseconds();

	sum = 0;

	j = hunk_low.permanent >> 2;
	for ( i = 0 ; i < j ; i += 64 ) {         // only need to touch each page
		sum += ( (int *)s_hunkData )[i];
	}

	i = ( s_hunkTotal - hunk_high.permanent ) >> 2;
	j = hunk_high.permanent >> 2;
	for (  ; i < j ; i += 64 ) {          // only need to touch each page
		sum += ( (int *)s_hunkData )[i];
	}

	end = Sys_Milliseconds();

	Com_Printf( "Com_TouchMemory: %i msec. Using sum: %d\n", end - start, sum );
}

/*
=============
Com_InitHunkMemory
=============
*/
#line 799
void Com_InitHunkMemory( void )
{
	assert( Sys_IsMainThread() );
	assert( !s_hunkData );

	if ( FS_LoadStack() )
		Com_Error( ERR_FATAL, "Hunk initialization failed. File system load stack not zero" );

	s_hunkTotal = Dvar_RegisterInt( "com_hunkMegs", 176, 128, 512, DVAR_ARCHIVE | DVAR_LATCH | DVAR_SYS_EXE )->current.integer << 20;
	s_hunkData = (unsigned char *)Z_TryVirtualAllocInternal( s_hunkTotal );
	if ( !s_hunkData )
		Com_Error( ERR_FATAL, va( "EXE_ERR_HUNK_ALLOC_FAILED%i", s_hunkTotal / ( 1024 * 1024 ) ) );
	memset( s_hunkData, 0xCE, s_hunkTotal );
	s_origHunkData = s_hunkData;

	Hunk_Clear();
}

/*
=============
Com_FreeHunkMemory
=============
*/
#line 877
void Com_FreeHunkMemory( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	assert( s_origHunkData );

	Z_VirtualFreeInternal( s_origHunkData );
	s_hunkData = NULL;
	s_origHunkData = NULL;
	s_hunkTotal = 0;
	memset( &hunk_low, 0, sizeof( hunk_low ) );
	memset( &hunk_high, 0, sizeof( hunk_high ) );
}

/*
=============
Hunk_FindDataForFileInternal
=============
*/
static void *Hunk_FindDataForFileInternal( int type, const char *name, int hash )
{
	fileData_s *searchFileData;

	for ( searchFileData = com_fileDataHashTable[hash]; searchFileData; searchFileData = searchFileData->next )
	{
		if ( searchFileData->type == type && !stricmp( searchFileData->name, name ) )
			return searchFileData->data;
	}
	return NULL;
}

/*
=============
Hunk_FindDataForFile
=============
*/
void *Hunk_FindDataForFile( int type, const char *name )
{
	int hash;

	hash = FS_HashFileName( name, FILE_HASH_SIZE );
	return Hunk_FindDataForFileInternal( type, name, hash );
}

/*
=============
Hunk_DataOnHunk
=============
*/
#line 939
int Hunk_DataOnHunk( void *data )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	if ( data < s_hunkData )
		return 0;
	return data < s_hunkData + s_hunkTotal;
}

#line 954
/*
=============
Hunk_SetDataForFile
=============
*/
const char *Hunk_SetDataForFile( int type, const char *name, void *data, void *( *alloc )( int size ) )
{
	fileData_s *fileData;
	int hash;

	assert( Sys_IsMainThread() );

	hash = FS_HashFileName( name, FILE_HASH_SIZE );
	assert( !Hunk_FindDataForFileInternal( type, name, hash ) );

#line 974
	fileData = (fileData_s *)alloc( strlen( name ) + offsetof( fileData_s, name ) + 1 );
	fileData->data = data;
	fileData->type = type;
	assert( type == fileData->type );
	strcpy( fileData->name, name );
	fileData->next = com_fileDataHashTable[hash];
	com_fileDataHashTable[hash] = fileData;
	return fileData->name;
}

#line 986
/*
=============
Hunk_AddData
=============
*/
void Hunk_AddData( int type, void *data, void *( *alloc )( int size ) )
{
	fileData_s *fileData;

	assert( Sys_IsMainThread() );

#line 1002
	fileData = (fileData_s *)alloc( offsetof( fileData_s, name ) );
	fileData->data = data;
	fileData->type = type;
	assert( type == fileData->type );
	fileData->next = com_hunkData;
	com_hunkData = fileData;
}

#line 1012
/*
=============
Hunk_OverrideDataForFile
=============
*/
void Hunk_OverrideDataForFile( int type, const char *name, void *data )
{
	int hash;
	fileData_s *searchFileData;

	assert( Sys_IsMainThread() );

#line 1028
	hash = FS_HashFileName( name, FILE_HASH_SIZE );
	for ( searchFileData = com_fileDataHashTable[hash]; searchFileData; searchFileData = searchFileData->next )
	{
		if ( searchFileData->type == type && !stricmp( searchFileData->name, name ) )
		{
			searchFileData->data = data;
			return;
		}
	}
	assertFail( "Hunk_OverrideDataForFile: could not find data" );
}

#line 1043
/*
=============
Hunk_ClearDataFor
=============
*/
static void Hunk_ClearDataFor( fileData_s **pFileData, unsigned char *low, unsigned char *high )
{
	fileData_s *fileData;

	assert( Sys_IsMainThread() );
	while ( *pFileData )
	{
		fileData = *pFileData;
		if ( (unsigned char *)fileData < low || (unsigned char *)fileData >= high )
			pFileData = &fileData->next;
		else
			*pFileData = fileData->next;
	}
}

/*
=============
Hunk_ClearData
=============
*/
#line 1097
void Hunk_ClearData( void )
{
	unsigned char *low;
	unsigned char *high;
	unsigned int hash;

	assert( Sys_IsMainThread() );
	low = s_hunkData + hunk_low.permanent;
	high = s_hunkData + s_hunkTotal - hunk_high.permanent;
	for ( hash = 0; hash < FILE_HASH_SIZE; hash++ )
		Hunk_ClearDataFor( &com_fileDataHashTable[hash], low, high );
	Hunk_ClearDataFor( &com_hunkData, low, high );
}

/*
=============
Hunk_EnumDataFor
=============
*/
static void Hunk_EnumDataFor( fileData_s *fileData, int type, void ( *func )( void *data, void *inData ), void *inData )
{
	for ( ; fileData; fileData = fileData->next )
	{
		if ( fileData->type == type )
		{
			switch ( fileData->type )
			{
			case 4:
				func( fileData->data, inData );
				break;
			}
		}
	}
}

/*
=============
Hunk_EnumData
=============
*/
void Hunk_EnumData( int type, void ( *func )( void *data, void *inData ), void *inData )
{
	unsigned int hash;

	switch ( type )
	{
	case 1:
		for ( hash = 0; hash < FILE_HASH_SIZE; hash++ )
			Hunk_EnumDataFor( com_fileDataHashTable[hash], 4, func, inData );
		break;
	}
}

/*
=============
Hunk_SetMark
=============
*/
#line 1209
int Hunk_SetMark( void )
{
	assert( Sys_IsMainThread() );
	Hunk_CheckTempMemoryHighClear();
	return hunk_high.permanent;
}

#line 1219
/*
=============
Hunk_ClearToMark
=============
*/
void Hunk_ClearToMark( int mark )
{
	assert( Sys_IsMainThread() );
	Hunk_CheckTempMemoryHighClear();
	hunk_high.temp = mark;
	hunk_high.permanent = mark;
	Hunk_ClearData();
}

#line 1239
/*
=============
Hunk_SetMarkLow
=============
*/
int Hunk_SetMarkLow( void )
{
	assert( Sys_IsMainThread() );
	Hunk_CheckTempMemoryClear();
	return hunk_low.permanent;
}

#line 1254
/*
=============
Hunk_ClearToMarkLow
=============
*/
void Hunk_ClearToMarkLow( int mark )
{
	assert( Sys_IsMainThread() );
	Hunk_CheckTempMemoryClear();
	hunk_low.temp = mark;
	hunk_low.permanent = mark;
	Hunk_ClearData();
}

#line 1275
/*
=============
Hunk_Clear
=============
*/
void Hunk_Clear( void )
{
	assert( Sys_IsMainThread() );
	hunk_low.permanent = 0;
	hunk_low.temp = 0;
	hunk_high.permanent = 0;
	hunk_high.temp = 0;
	Hunk_ClearData();
}

#line 1301
/*
=============
Hunk_Used
=============
*/
int Hunk_Used( void )
{
	assert( Sys_IsMainThread() || Sys_IsRenderThread() );
	return hunk_low.permanent + hunk_high.permanent;
}

/*
=============
Hunk_AllocInternal
=============
*/
#line 1331
void *Hunk_AllocInternal( int size )
{
	assert( Sys_IsMainThread() );
	return Hunk_AllocAlignInternal( size, 32 );
}

/*
=============
Hunk_AllocAlignInternal
=============
*/
#line 1362
void *Hunk_AllocAlignInternal( int size, int alignment )
{
	unsigned char *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

#line 1374
	assert( !(alignment & (alignment - 1)) );
	assert( alignment <= HUNK_MAX_ALIGNEMT );

#line 1392
	alignment--;

	Hunk_CheckTempMemoryHighClear();
	hunk_high.permanent = ( hunk_high.permanent + size + alignment ) & ~alignment;
	hunk_high.temp = hunk_high.permanent;
	buf = s_hunkData + s_hunkTotal - hunk_high.permanent;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocAlign failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	assert( !(((int)buf) & alignment) );
	memset( buf, 0, size );
	return buf;
}

#line 1416
/*
=============
Hunk_AllocateTempMemoryHighInternal
=============
*/
void *Hunk_AllocateTempMemoryHighInternal( int size )
{
	unsigned char *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

#line 1438
	hunk_high.temp = ( hunk_high.temp + size + 15 ) & ~15;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocateTempMemoryHigh: failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	buf = s_hunkData + s_hunkTotal - hunk_high.temp;
	assert( !(((int)buf) & 15) );
	return buf;
}

#line 1456
/*
=============
Hunk_ClearTempMemoryHigh
=============
*/
void Hunk_ClearTempMemoryHigh( void )
{
	assert( Sys_IsMainThread() );
	hunk_high.temp = hunk_high.permanent;
}

/*
=============
Hunk_AllocLowInternal
=============
*/
#line 1490
void *Hunk_AllocLowInternal( int size )
{
	assert( Sys_IsMainThread() );
	return Hunk_AllocLowAlignInternal( size, 32 );
}

/*
=============
Hunk_AllocLowAlignInternal
=============
*/
#line 1521
void *Hunk_AllocLowAlignInternal( int size, int alignment )
{
	unsigned char *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

#line 1533
	assert( !(alignment & (alignment - 1)) );
	assert( alignment <= HUNK_MAX_ALIGNEMT );

#line 1550
	alignment--;

	Hunk_CheckTempMemoryClear();
	hunk_low.permanent = ( hunk_low.permanent + alignment ) & ~alignment;
	buf = s_hunkData + hunk_low.permanent;
	hunk_low.permanent += size;
	hunk_low.temp = hunk_low.permanent;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocLowAlign failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	assert( !(((int)buf) & alignment) );
	memset( buf, 0, size );
	return buf;
}

#line 1571
/*
=============
Hunk_ConvertTempToPermLowInternal
=============
*/
void Hunk_ConvertTempToPermLowInternal( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	assert( hunk_low.temp >= hunk_low.permanent );
	hunk_low.permanent = hunk_low.temp;
}

#line 1597
/*
=============
Hunk_AllocateTempMemoryInternal
=============
*/
void *Hunk_AllocateTempMemoryInternal( int size )
{
	void *buf;
	hunkHeader_t *hdr;
	int prevTemp;

	assert( Sys_IsMainThread() );

#line 1622
	if ( !s_hunkData )
		return Z_MallocInternal( size );

	size += sizeof( hunkHeader_t );
	prevTemp = hunk_low.temp;
	hunk_low.temp = ( hunk_low.temp + 15 ) & ~15;
	buf = s_hunkData + hunk_low.temp;
	hunk_low.temp += size;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_AllocateTempMemory: failed on %i bytes (total %i MB, low %i MB, high %i MB), needs %i more hunk bytes", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ),
			hunk_low.temp + hunk_high.temp - s_hunkTotal );
	}

	hdr = (hunkHeader_t *)buf;
	buf = (void *)( hdr + 1 );
	assert( !(((int)buf) & 15) );
	hdr->magic = HUNK_MAGIC;
	hdr->size = hunk_low.temp - prevTemp;
	return buf;
}

#line 1657
/*
=============
Hunk_ReallocateTempMemoryInternal
=============
*/
void *Hunk_ReallocateTempMemoryInternal( int size )
{
	void *buf;

	assert( Sys_IsMainThread() );
	assert( s_hunkData );

	hunk_low.temp = ( hunk_low.permanent + 31 ) & ~31;
	buf = s_hunkData + hunk_low.temp;
	hunk_low.temp += size;
	if ( hunk_low.temp + hunk_high.temp > s_hunkTotal )
	{
		Com_Error( ERR_DROP, "Hunk_ReallocateTempMemory: failed on %i bytes (total %i MB, low %i MB, high %i MB)", size,
			s_hunkTotal / ( 1024 * 1024 ), hunk_low.temp / ( 1024 * 1024 ), hunk_high.temp / ( 1024 * 1024 ) );
	}
	return buf;
}

#line 1690
/*
=============
Hunk_FreeTempMemory
=============
*/
void Hunk_FreeTempMemory( void *buf )
{
	hunkHeader_t *hdr;

	assert( Sys_IsMainThread() );

#line 1707
	if ( !s_hunkData )
	{
		Z_FreeInternal( buf );
		return;
	}

	hdr = ( (hunkHeader_t *)buf ) - 1;
	if ( hdr->magic != HUNK_MAGIC )
		Com_Error( ERR_FATAL, "Hunk_FreeTempMemory: bad magic" );
	hdr->magic = HUNK_FREE_MAGIC;
	assert( hdr == (void *)( s_hunkData + ((hunk_low.temp - hdr->size + 15) & ~15) ) );
	hunk_low.temp -= hdr->size;
}

#line 1728
/*
=============
Hunk_ClearTempMemory
=============
*/
void Hunk_ClearTempMemory( void )
{
	assert( Sys_IsMainThread() );
	if ( s_hunkData )
		hunk_low.temp = hunk_low.permanent;
}

#line 1748
/*
=============
Hunk_CheckTempMemoryClear
=============
*/
void Hunk_CheckTempMemoryClear( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	assert( hunk_low.temp == hunk_low.permanent );
}


/*
=============
Hunk_CheckTempMemoryHighClear
=============
*/
void Hunk_CheckTempMemoryHighClear( void )
{
	assert( Sys_IsMainThread() );
	assert( s_hunkData );
	assert( hunk_high.temp == hunk_high.permanent );
}

#line 1776
/*
=============
Hunk_HideTempMemory
=============
*/
int Hunk_HideTempMemory( void )
{
	int permanent;

	assert( Sys_IsMainThread() );
	permanent = hunk_low.permanent;
	hunk_low.permanent = hunk_low.temp;
	return permanent;
}

#line 1794
/*
=============
Hunk_ShowTempMemory
=============
*/
void Hunk_ShowTempMemory( int permanent )
{
	assert( Sys_IsMainThread() );
	Hunk_CheckTempMemoryClear();
	hunk_low.permanent = permanent;
}

#line 1809
/*
=============
Hunk_HideTempMemoryHigh
=============
*/
int Hunk_HideTempMemoryHigh( void )
{
	int permanent;

	assert( Sys_IsMainThread() );
	permanent = hunk_high.permanent;
	hunk_high.permanent = hunk_high.temp;
	return permanent;
}

#line 1827
/*
=============
Hunk_ShowTempMemoryHigh
=============
*/
void Hunk_ShowTempMemoryHigh( int permanent )
{
	assert( Sys_IsMainThread() );
	Hunk_CheckTempMemoryHighClear();
	hunk_high.permanent = permanent;
}
/* Dead-code reconstruction (not original source).
   A sibling executable preserves these five debug-memory wrapper bodies.
   Original symbols corroborate their allocator interface; inclusion here is inferred. */
typedef unsigned int uint;
typedef int psize_int;
struct HunkUser
{
    HunkUser *current;
    HunkUser *next;
    int maxSize;
    int end;
    int pos;
    const char *name;
    bool fixed;
    bool tempMem;
    int type;
    unsigned char buf[1];
};


HunkUser *Hunk_UserCreate( int maxSize, const char *name, bool fixed, bool tempMem, int type );
void Hunk_UserDestroy( HunkUser *user );
void Hunk_UserReset( HunkUser *user );
void *Hunk_UserAlloc( HunkUser *user, int size, int alignment );
extern HunkUser *g_debugUser;

/*
=============
Hunk_InitDebugMemory
=============
*/
void Hunk_InitDebugMemory( void )
{
#line 2710 "\\projects\\cod2src\\src\\universal\\com_memory.cpp"
    assert( Sys_IsMainThread() );
    assert( !g_debugUser );
    g_debugUser = Hunk_UserCreate( 0x1000000, "Hunk_InitDebugMemory", false, false, 0 );
}

/*
=============
Hunk_ShutdownDebugMemory
=============
*/
void Hunk_ShutdownDebugMemory( void )
{
#line 2725
    assert( Sys_IsMainThread() );
    assert( g_debugUser );
    Hunk_UserDestroy( g_debugUser );
    g_debugUser = NULL;
}

/*
=============
Hunk_ResetDebugMem
=============
*/
void Hunk_ResetDebugMem( void )
{
#line 2741
    assert( Sys_IsMainThread() );
    assert( g_debugUser );
    Hunk_UserReset( g_debugUser );
}

/*
=============
Hunk_AllocDebugMem
=============
*/
void *Hunk_AllocDebugMem( int size, const char *name )
{
#line 2756
    assert( Sys_IsMainThread() );
    assert( g_debugUser );
    return Hunk_UserAlloc( g_debugUser, size, 4 );
}

/*
=============
Hunk_FreeDebugMem
=============
*/
void Hunk_FreeDebugMem( void *ptr )
{
#line 2771
    assert( Sys_IsMainThread() );
    assert( g_debugUser );
}

/*
=============
Hunk_UserCreate
=============
*/
HunkUser *Hunk_UserCreate( int maxSize, const char *name, bool fixed, bool tempMem, int type )
{
    HunkUser *user;
#line 2801 "\\projects\\cod2src\\src\\universal\\com_memory.cpp"
    assertWithInt( !(maxSize % (4*1024)), maxSize );
    user = (HunkUser *)Z_VirtualReserveInternal( maxSize );
    Z_VirtualCommitInternal( user, offsetof( HunkUser, buf ) );
    user->end = (psize_int)user + maxSize;
    user->pos = (psize_int)user->buf;
#line 2815
    assertWithInt( !(user->pos & 31), user->pos );
    user->maxSize = maxSize;
    user->current = user;
    user->fixed = fixed;
    user->name = name;
    user->tempMem = tempMem;
    user->type = type;
#line 2822
    assert( !user->next );
    return user;
}

/*
=============
Hunk_UserAlloc
=============
*/
void *Hunk_UserAlloc( HunkUser *user, int size, int alignment )
{
    HunkUser *current;
    HunkUser *newCurrent;
    int alignedPos;
    int oldPos;
    int newPos;
    int pos;
#line 2840
    assert( user );
    assertMsg( static_cast< uint >( size ) <= user->maxSize - offsetof( HunkUser, buf ), va( "size: %d, maxSize: %d", size, user->maxSize - offsetof( HunkUser, buf ) ) );
    assert( !(alignment & (alignment - 1)) );
    assert( alignment <= HUNK_MAX_ALIGNEMT );
    alignment--;
    current = user->current;
    for ( ; ; current = newCurrent )
    {
        oldPos = current->pos;
        alignedPos = ( oldPos + alignment ) & ~alignment;
        newPos = alignedPos + size;
        if ( newPos <= current->end )
            break;
        if ( user->fixed )
            Com_Error( ERR_FATAL, "Hunk_UserAlloc: out of memory" );
        newCurrent = Hunk_UserCreate( user->maxSize, user->name, false, user->tempMem, user->type );
        user->current = newCurrent;
        current->next = newCurrent;
    }
    current->pos = newPos;
    pos = ( oldPos + 4095 ) & ~4095;
    if ( pos != ( ( newPos + 4095 ) & ~4095 ) )
    {
#line 2871
        assert( current->pos - pos > 0 );
        Z_VirtualCommitInternal( (void *)pos, current->pos - pos );
    }
    return (void *)alignedPos;
}

/*
=============
Hunk_UserDestroy
=============
*/
void Hunk_UserDestroy( HunkUser *user )
{
    HunkUser *current;
    HunkUser *next;
    for ( current = user->next; current; current = next )
    {
        next = current->next;
        Z_VirtualFreeInternal( current );
    }
    Z_VirtualFreeInternal( user );
}

/*
=============
Hunk_UserReset
=============
*/
void Hunk_UserReset( HunkUser *user )
{
    int pos;
    if ( user->next )
    {
        Hunk_UserDestroy( user->next );
        user->current = user;
        user->next = NULL;
    }
    pos = ( (psize_int)user->buf + 4095 ) & ~4095;
    if ( pos != ( ( user->pos + 4095 ) & ~4095 ) )
    {
#line 2986
        assert( user->pos - pos > 0 );
        Z_VirtualDecommitInternal( (void *)pos, user->pos - pos );
    }
    user->pos = (psize_int)user->buf;
    memset( user->buf, 0, 4096 - offsetof( HunkUser, buf ) );
}
