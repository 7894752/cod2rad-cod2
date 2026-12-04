#line 1 "\\projects\\cod2src\\src\\script\\scr_stringlist.cpp"
/*
===========================================================================
Call of Duty 2 (2005) - script string list (script/scr_stringlist), as linked into cod2rad (2006).
===========================================================================
*/
#include <ctype.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../universal/assertive.h"
int marker_scr_stringlist;
#include "scr_memorytree.h"
#define MT_SIZE				0x80000
#define HASH_TABLE_SIZE		0x4000

enum
{
	HASH_STAT_FREE = 0x0000,
	HASH_STAT_MOVABLE = 0x4000,
	HASH_STAT_HEAD = 0x8000,
	HASH_STAT_MASK = 0xC000,
};

enum
{
	HASH_NEXT_MASK = 0x3FFF,
};

enum
{
	SL_USER_GAME = 1,
	SL_USER_TEMP = 2,
	SL_USER_XZONE = 4,
};

class RefString
{
public:
	union
	{
		struct
		{
			unsigned int byteLen : 8;
			unsigned int user : 8;
			unsigned int refCount : 16;
		};
		int data;
	};
	char str[1];
};

typedef unsigned short HashIndex;

struct HashEntry
{
	HashIndex status_next;
	union
	{
		HashIndex prev;
		HashIndex str;
	} u;
};

struct __declspec(align(128)) scrStringGlob_t
{
	HashEntry hashTable[HASH_TABLE_SIZE];
	bool inited;
	HashEntry *nextFreeEntry;
};

extern "C" void Com_Error( int code, const char *fmt, ... );

scrStringGlob_t scrStringGlob;
void SL_RemoveRefToString( unsigned int stringValue );

#line 129
/*
=============
GetRefString
=============
*/
static RefString *GetRefString( unsigned int stringValue )
{
	assert( stringValue );
	assert( stringValue * MT_NODE_SIZE < MT_SIZE );
	return (RefString *)( scrMemTreePub.mt_buffer + MT_NODE_SIZE * stringValue );
}

/*
Dead-code reconstruction (not original source).

The original string-to-reference provider is named in the paired CoD2 Xbox
MAP as the static GetRefString(const char *) overload. Its complete body
checks the existing memory-tree range, then subtracts the measured four-byte
RefString header. The diagnostic and source line 145 are original Xbox
evidence; original PC debug-provider spelling is not recovered. The full
contract is retained here, without inferring source absence from discarded
tool literals.
*/
static RefString *GetRefString( const char *str )
{
#line 145
    assert( str >= scrMemTreePub.mt_buffer && str < scrMemTreePub.mt_buffer + MT_SIZE );
    return (RefString *)( str - offsetof(RefString, str) );
}

#line 141
/*
=============
SL_ConvertToString
=============
*/
const char *SL_ConvertToString( unsigned int stringValue )
{
	return stringValue ? GetRefString( stringValue )->str : NULL;
}

/*
=============
SL_DebugConvertToString
=============
*/
const char *SL_DebugConvertToString( unsigned int stringValue )
{
	RefString *refStr;
	const char *str;

	if ( !stringValue )
		return "<NULL>";
	refStr = GetRefString( stringValue );
	str = refStr->str;
	if ( !str[( refStr->byteLen - 1 ) & 0xFF] )
		return str;
	return "<BINARY>";
}

/*
=============
SL_GetRefStringLen
=============
*/
static int SL_GetRefStringLen( RefString *refString )
{
	int len;

	for ( len = ( refString->byteLen - 1 ) & 0xFF; refString->str[len]; len += 256 )
		;
	return len;
}


/*
Dead-code reconstruction (not original source).
This complete ordinary game string API population is named by the paired
CoD2 Xbox maps. The source contracts, local types, constant arguments and
array dimensions are corroborated by the complete CoD2 Mac native bodies
and unit 57 STABS. Paired Xbox SP diagnostics preserve stringValue (194),
sys == SCR_SYS_GAME (1061), user (1100), from/to (1142/1143), count (1230).
PC bodies omit console profiling/critical sections and the separate debug
reference registry, as the existing retained PC functions do. The APIs are
discarded by the cod2rad link; no new storage or linkage anchors are added.
*/
#line 190
int SL_GetStringLen( unsigned int stringValue )
{
#line 194
    assert( stringValue );
    return SL_GetRefStringLen( GetRefString( stringValue ) );
}

/*
Dead-code reconstruction (not original source).

These two original APIs convert an existing string/reference pointer to its
memory-tree node index. The complete Mac SL_ConvertFromString body establishes
the four-byte header and signed byte-difference/division before unsigned
return. The paired Xbox MAP names the static reference provider and public
C++ interface, and its caller diagnostic is exactly "str" at source line 208.
The exact helper-call spelling is reconstructed from those complete bodies.
No reference count, allocation, free, or debug registry is added.
*/
static unsigned int SL_ConvertFromRefString( RefString *refString )
{
    return ( (char *)refString - scrMemTreePub.mt_buffer ) / MT_NODE_SIZE;
}

/*
=============
SL_ConvertFromString
=============
*/
#line 206
unsigned int SL_ConvertFromString( const char *str )
{
    assert( str );

    return SL_ConvertFromRefString( GetRefString( str ) );
}

#line 184
/*
=============
GetHashCode
=============
*/
static unsigned int GetHashCode( const char *str, unsigned int len )
{
	unsigned int hash;
	const char *pos;
	unsigned int n;

	if ( len < 256 )
	{
		hash = 0;
		pos = str;
		for ( n = len; n; n-- )
			hash = 31 * hash + *pos++;
		return hash % ( HASH_TABLE_SIZE - 1 ) + 1;
	}
	hash = len >> 2;
	return hash % ( HASH_TABLE_SIZE - 1 ) + 1;
}

#line 248
/*
=============
SL_Clear
=============
*/
void SL_Clear( void )
{
	unsigned int hash;
	unsigned int prev;
	HashEntry *entry;

	MT_Init();
	scrStringGlob.hashTable[0].status_next = 0;
	prev = 0;
	for ( hash = 1; hash < HASH_TABLE_SIZE; hash++ )
	{
		assert( !(hash & HASH_STAT_MASK) );
		entry = &scrStringGlob.hashTable[hash];
		entry->status_next = 0;
		scrStringGlob.hashTable[prev].status_next |= hash;
		entry->u.prev = prev;
		prev = hash;
	}

	assert( !(scrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK) );
	scrStringGlob.hashTable[0].u.prev = prev;
	scrStringGlob.inited = true;
}

/*
=============
SL_Shutdown
=============
*/
#line 299
void SL_Shutdown( void )
{
    scrStringGlob.inited = false;
}

#line 308
/*
=============
SL_FindStringOfLen
=============
*/
unsigned int SL_FindStringOfLen( const char *str, unsigned int len )
{
	unsigned int hash;
	HashEntry *entry;
	RefString *refStr;
	unsigned int stringValue;
	unsigned int prev;
	unsigned int index;
	HashEntry *newEntry;
	unsigned int byteLen;

	assert( str );
	hash = GetHashCode( str, len );
	entry = &scrStringGlob.hashTable[hash];
	if ( (entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD )
	{
		byteLen = (unsigned char)len;
		refStr = GetRefString( entry->u.str );
		if ( refStr->byteLen == byteLen && !memcmp( refStr->str, str, len ) )
		{
#line 341
			assert( (entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );
			stringValue = entry->u.str;

			assert( refStr->str == SL_ConvertToString( stringValue ) );
			return stringValue;
		}
		prev = hash;
		index = entry->status_next & HASH_NEXT_MASK;
		for ( newEntry = &scrStringGlob.hashTable[index]; newEntry != entry; newEntry = &scrStringGlob.hashTable[index] )
		{
#line 358
			assert( (newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE );
			refStr = GetRefString( newEntry->u.str );
			if ( refStr->byteLen == byteLen && !memcmp( refStr->str, str, len ) )
			{
				scrStringGlob.hashTable[prev].status_next = (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK) | (newEntry->status_next & HASH_NEXT_MASK);
				newEntry->status_next = (newEntry->status_next & HASH_STAT_MASK) | (entry->status_next & HASH_NEXT_MASK);
				entry->status_next = (entry->status_next & HASH_STAT_MASK) | index;
				stringValue = newEntry->u.str;
				newEntry->u.str = entry->u.str;
				entry->u.str = stringValue;

#line 371
				assert( (newEntry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );
				assert( (entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );

				assert( refStr->str == SL_ConvertToString( stringValue ) );
				return stringValue;
			}
			prev = index;
			index = newEntry->status_next & HASH_NEXT_MASK;
		}
	}
	return 0;
}

/*
=============
SL_FindString
=============
*/
unsigned int SL_FindString( const char *str )
{
	return SL_FindStringOfLen( str, strlen( str ) + 1 );
}

/*
===========================================================================
Dead-code reconstruction (not original source).

Mechanism: SL_FindLowercaseString is discarded by /OPT:REF (nothing in cod2rad calls it), but its tolower() reference
makes scr_stringlist.obj the first object that references _tolower, so libcmt pulls tolower.obj between crt0dat.obj
and trnsctrl.obj exactly as in the original (libcmt members are laid out in first-reference order over the objects).
Evidence: the CoD2 Xbox 360 maps list SL_FindLowercaseString in scr_stringlist.obj right after SL_FindString; the
original's libcmt member order (tolower.obj before trnsctrl.obj). The body is the CoD1 one (CoD1 multiplayer
script/scr_stringlist.cpp); the CoD2 body is unknown. The project notes record the measurements.
===========================================================================
*/
/*
=============
SL_FindLowercaseString
=============
*/
unsigned int SL_FindLowercaseString( const char *str )
{
	char *lowercase;
	int len;
	int i;

	len = strlen( str ) + 1;
	lowercase = (char *)_alloca( len );

	for ( i = len - 1; i >= 0; i-- )
		lowercase[i] = tolower( str[i] );

	return SL_FindStringOfLen( lowercase, len );
}

/*
=============
SL_AddUserInternal
=============
*/
static void SL_AddUserInternal( RefString *refStr, unsigned int user )
{
	if ( !(refStr->user & user) )
	{
		refStr->user |= user;
		refStr->refCount++;
	}
}

extern "C" void SL_AddUser( unsigned int stringValue, unsigned int user )
{
    SL_AddUserInternal( GetRefString( stringValue ), user );
}

/*
Dead-code reconstruction (not original source).
Paired CoD2 SP Xbox SL_IsLowercaseString checks stringValue at source line
434, then compares each original byte with the char result of tolower.
This complete provider has no separate debug accounting or global state.
*/
#line 430
int SL_IsLowercaseString( unsigned int stringValue )
{
    const char *str;
#line 434
    assert( stringValue );
    str = SL_ConvertToString( stringValue );
    for ( ; *str; str++ )
    {
        if ( *str != (char)tolower(*str) )
            return 0;
    }
    return 1;
}

#line 487
/*
=============
SL_GetStringOfLen
=============
*/
unsigned int SL_GetStringOfLen( const char *str, unsigned int user, unsigned int len, int type )
{
	unsigned int hash;
	HashEntry *entry;
	RefString *refStr;
	unsigned int stringValue;
	unsigned int prev;
	unsigned int index;
	HashEntry *newEntry;
	unsigned int newIndex;
	unsigned int next;
	unsigned int newNext;
	unsigned int byteLen;

	assert( str );
	hash = GetHashCode( str, len );
	entry = &scrStringGlob.hashTable[hash];
	byteLen = (unsigned char)len;
	if ( (entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD )
	{
		refStr = GetRefString( entry->u.str );
		if ( refStr->byteLen == byteLen && !memcmp( refStr->str, str, len ) )
		{
			SL_AddUserInternal( refStr, user );

#line 525
			assert( (entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );
			stringValue = entry->u.str;

			assert( refStr->str == SL_ConvertToString( stringValue ) );
			return stringValue;
		}
		prev = hash;
		index = entry->status_next & HASH_NEXT_MASK;
		for ( newEntry = &scrStringGlob.hashTable[index]; newEntry != entry; newEntry = &scrStringGlob.hashTable[index] )
		{
#line 542
			assert( (newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE );
			refStr = GetRefString( newEntry->u.str );
			if ( refStr->byteLen == byteLen && !memcmp( refStr->str, str, len ) )
			{
				scrStringGlob.hashTable[prev].status_next = (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK) | (newEntry->status_next & HASH_NEXT_MASK);
				newEntry->status_next = (newEntry->status_next & HASH_STAT_MASK) | (entry->status_next & HASH_NEXT_MASK);
				entry->status_next = (entry->status_next & HASH_STAT_MASK) | index;
				stringValue = newEntry->u.str;
				newEntry->u.str = entry->u.str;
				entry->u.str = stringValue;
				SL_AddUserInternal( refStr, user );

#line 557
				assert( (newEntry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );
				assert( (entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );

				assert( refStr->str == SL_ConvertToString( stringValue ) );
				return stringValue;
			}
			prev = index;
			index = newEntry->status_next & HASH_NEXT_MASK;
		}
		newIndex = scrStringGlob.hashTable[0].status_next;
		if ( !newIndex )
			Com_Error( 1, "exceeded maximum number of script strings\n" );
		stringValue = MT_AllocIndex( len + offsetof(RefString, str), type );
		newEntry = &scrStringGlob.hashTable[newIndex];

#line 587
		assert( (newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE );
		next = newEntry->status_next & HASH_NEXT_MASK;
		scrStringGlob.hashTable[0].status_next = next;
		scrStringGlob.hashTable[next].u.prev = 0;
		newEntry->status_next = (entry->status_next & HASH_NEXT_MASK) | HASH_STAT_MOVABLE;
		entry->status_next = (entry->status_next & HASH_STAT_MASK) | (newIndex & HASH_NEXT_MASK);
		newEntry->u.str = entry->u.str;
	}
	else
	{
		if ( (entry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE )
		{
			stringValue = MT_AllocIndex( len + offsetof(RefString, str), type );
			prev = entry->u.prev;
			next = entry->status_next & HASH_NEXT_MASK;
			scrStringGlob.hashTable[prev].status_next = (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK) | next;
			scrStringGlob.hashTable[next].u.prev = prev;
		}
		else
		{
#line 613
			assert( (entry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE );
			next = entry->status_next & HASH_NEXT_MASK;
			for ( prev = next; (scrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK) != hash;
				  prev = scrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK )
				;

#line 620
			assert( prev );
			newIndex = scrStringGlob.hashTable[0].status_next;
			if ( !newIndex )
				Com_Error( 1, "exceeded maximum number of script strings\n" );
			stringValue = MT_AllocIndex( len + offsetof(RefString, str), type );
			newEntry = &scrStringGlob.hashTable[newIndex];

#line 635
			assert( (newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE );
			newNext = newEntry->status_next & HASH_NEXT_MASK;
			scrStringGlob.hashTable[0].status_next = newNext;
			scrStringGlob.hashTable[newNext].u.prev = 0;
			scrStringGlob.hashTable[prev].status_next = (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK) | newIndex;
			newEntry->status_next = next | HASH_STAT_MOVABLE;
			newEntry->u.str = entry->u.str;
		}

#line 647
		assert( !(hash & HASH_STAT_MASK) );
		entry->status_next = hash | HASH_STAT_HEAD;
	}

	assert( stringValue );
	entry->u.str = stringValue;
	refStr = GetRefString( stringValue );
	memcpy( refStr->str, str, len );
	refStr->user = user;

#line 658
	assert( refStr->user == user );
	refStr->refCount = 1;
	refStr->byteLen = byteLen;

#line 673
	assert( (entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );
	assert( refStr->str == SL_ConvertToString( stringValue ) );
	return stringValue;
}

/*
=============
SL_GetString_
=============
*/
unsigned int SL_GetString_( const char *str, unsigned int user, int type )
{
	return SL_GetStringOfLen( str, user, strlen( str ) + 1, type );
}

/*
=============
SL_GetString
=============
*/
#line 691
unsigned int SL_GetString( const char *str, unsigned int user )
{
    return SL_GetString_( str, user, 6 );
}

/*
=============
SL_GetLowercaseStringOfLen
=============
*/
static unsigned int SL_GetLowercaseStringOfLen( const char *str, unsigned int user, unsigned int len, int type )
{
    char newStr[8192];
    unsigned int i;
    if ( len > sizeof(newStr) )
    {
        Com_Error( 1, "max string length exceeded: \"%s\"", str );
        return 0;
    }
    for ( i = 0; i < len; i++ )
        newStr[i] = tolower( str[i] );
    return SL_GetStringOfLen( newStr, user, len, type );
}

/*
=============
SL_GetLowercaseString_
=============
*/
#line 719
unsigned int SL_GetLowercaseString_( const char *str, unsigned int user, int type )
{
    return SL_GetLowercaseStringOfLen( str, user, strlen(str) + 1, type );
}

/*
=============
SL_GetLowercaseString
=============
*/
unsigned int SL_GetLowercaseString( const char *str, unsigned int user )
{
    return SL_GetLowercaseString_( str, user, 6 );
}

#line 731
extern "C" unsigned int SL_ConvertToLowercase( unsigned int stringValue, unsigned int user, int type )
{
    char newStr[8192];
    unsigned int len;
    unsigned int i;
    const char *str;
    unsigned int newStringValue;
    len = SL_GetStringLen( stringValue ) + 1;
    if ( len > sizeof(newStr) )
        return stringValue;
    str = SL_ConvertToString( stringValue );
    for ( i = 0; i < len; i++ )
        newStr[i] = tolower( str[i] );
    newStringValue = SL_GetStringOfLen( newStr, user, len, type );
    SL_RemoveRefToString( stringValue );
    return newStringValue;
}

/*
===========================================================================
Dead-code reconstruction (not original source).

The original PC helper transfers an existing reference to a user. If that user
already owns the string, the helper consumes the reference; otherwise it adds
the user without changing the reference count. CoD2 Mac native code establishes
both operations and the C interface. The paired Xbox build supplies the
reference-count diagnostic at source line 769. Its separate script-debug
accounting and console synchronization are absent from the PC implementation.

Tool membership is inferred: the tool retains this diagnostic before the
strings first used by SL_FreeString. The helper itself is not retained there.
===========================================================================
*/
#line 759
extern "C" void SL_TransferRefToUser( unsigned int stringValue, unsigned int user )
{
    RefString *refStr;

    refStr = GetRefString( stringValue );
    if ( refStr->user & user )
    {
#line 769
        assertWithString( refStr->refCount > 1, SL_DebugConvertToString( stringValue ) );
        refStr->refCount--;
    }
    else
    {
        refStr->user |= user;
    }
}

/*
=============
SL_AddRefToString
=============
*/
#line 810
void SL_AddRefToString( unsigned int stringValue )
{
    RefString *refStr;
    refStr = GetRefString( stringValue );
    refStr->refCount++;
}

#line 856
/*
=============
SL_FreeString
=============
*/
static void SL_FreeString( unsigned int stringValue, RefString *refStr, unsigned int len )
{
	HashEntry *entry;
	HashEntry *newEntry;
	unsigned int index;
	unsigned int newIndex;
	unsigned int newNext;
	unsigned int prev;
	char *str;

	str = refStr->str;
	index = GetHashCode( str, len );
	entry = &scrStringGlob.hashTable[index];
#line 872
	assert( !refStr->refCount );

#line 875
	assertWithString( !refStr->user, SL_DebugConvertToString( stringValue ) );
#line 876
	MT_FreeIndex( stringValue, len + offsetof(RefString, str) );

#line 879
	assertWithInt( (entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD, entry->status_next );
	newIndex = entry->status_next & HASH_NEXT_MASK;
	newEntry = &scrStringGlob.hashTable[newIndex];
	if ( entry->u.str == stringValue )
	{
		if ( newEntry != entry )
		{
			entry->status_next = (newEntry->status_next & HASH_NEXT_MASK) | HASH_STAT_HEAD;
			entry->u.str = newEntry->u.str;
			scrStringGlob.nextFreeEntry = entry;
		}
		else
		{
			newEntry = entry;
			newIndex = index;
		}
	}
	else
	{
		prev = index;
		for ( ;; )
		{

			assert( newEntry != entry );
			assert( (newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE );
			if ( newEntry->u.str == stringValue )
				break;
			prev = newIndex;
			newIndex = newEntry->status_next & HASH_NEXT_MASK;
			newEntry = &scrStringGlob.hashTable[newIndex];
		}
		scrStringGlob.hashTable[prev].status_next = (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK) | (newEntry->status_next & HASH_NEXT_MASK);
	}

#line 917
	assert( (newEntry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE );
	newNext = scrStringGlob.hashTable[0].status_next;

	assert( (newNext & HASH_STAT_MASK) == HASH_STAT_FREE );
	newEntry->status_next = newNext;
	newEntry->u.prev = 0;
	scrStringGlob.hashTable[newNext].u.prev = newIndex;
	scrStringGlob.hashTable[0].status_next = newIndex;
}

/*
=============
SL_RemoveAllRefToString
=============
*/
static void SL_RemoveAllRefToString( unsigned int stringValue )
{
    RefString *refStr;
    refStr = GetRefString( stringValue );
    if ( refStr->user & SL_USER_XZONE )
    {
        refStr->refCount = 1;
        refStr->user = SL_USER_XZONE;
    }
    else
    {
        refStr->refCount = 0;
        refStr->user = 0;
        SL_FreeString( stringValue, refStr, SL_GetRefStringLen(refStr) + 1 );
    }
}

/*
=============
SL_RemoveRefToStringOfLen
=============
*/
void SL_RemoveRefToStringOfLen( unsigned int stringValue, unsigned int len )
{
	RefString *refStr;

	refStr = GetRefString( stringValue );
	if ( !--refStr->refCount )
		SL_FreeString( stringValue, refStr, len );
}

/*
===========================================================================
Dead-code reconstruction (not original source).

Mechanism: SL_GetStringForFloat and SL_GetStringForInt are discarded by /OPT:REF (cod2rad never converts numbers to
script strings), but their format strings make scr_stringlist.obj the first contributor of the "%g" and "%i" string
COMDATs, which the original keeps right before SL_Restart's strings (0x444394 / 0x444398; their only surviving user is
Dvar_ValueToString in dvar.obj).
Evidence: those two string positions; the CoD2 Xbox maps list SL_GetStringForFloat, SL_GetStringForInt,
SL_GetStringForVector in scr_stringlist.obj before SL_TransferSystem / SL_Restart. The float/int reconstruction
initially followed the reconstructed CoD1 bodies; it is not original source text. The complete vector formatter
below now uses "(%g, %g, %g)". Its exact tool source, membership and placement remain inferred.
The project notes record the measurements.
===========================================================================
*/

/*
=============
SL_GetStringForFloat
=============
*/
enum { SL_FORMAT_BUFFER_CAPACITY = 128 };

unsigned int SL_GetStringForFloat( float f )
{
	char tempString[SL_FORMAT_BUFFER_CAPACITY];

	sprintf( tempString, "%g", f );
	return SL_GetString_( tempString, 0, 14 );
}

/*
=============
SL_GetStringForInt
=============
*/
unsigned int SL_GetStringForInt( int i )
{
	char tempString[SL_FORMAT_BUFFER_CAPACITY];

	sprintf( tempString, "%i", i );
	return SL_GetString_( tempString, 0, 14 );
}

/*
=============
Scr_SetString
=============
*/
#line 1040
void Scr_SetString( unsigned short *to, unsigned int from )
{
    if ( from )
        SL_AddRefToString( from );
    if ( *to )
        SL_RemoveRefToString( *to );
    *to = from;
}

enum { SCR_SYS_GAME = 1 };

/*
=============
Scr_AllocString
=============
*/
#line 1059
unsigned int Scr_AllocString( const char *str, int sys )
{
#line 1061
    assert( sys == SCR_SYS_GAME );
    return SL_GetString( str, SL_USER_GAME );
}

/*
=============
Scr_SetStringFromCharString
=============
*/
void Scr_SetStringFromCharString( unsigned short *to, const char *from )
{
    if ( *to )
        SL_RemoveRefToString( *to );
    *to = SL_GetString( from, 0 );
}

/*
=============
SL_GetStringForVector
=============
*/
#line 1085
unsigned int SL_GetStringForVector( const float *v )
{
    char tempString[SL_FORMAT_BUFFER_CAPACITY];
    sprintf( tempString, "(%g, %g, %g)", v[0], v[1], v[2] );
    return SL_GetString_( tempString, 0, 14 );
}


/*
Dead-code reconstruction (not original source).
The paired CoD2 SP Xbox map and complete bodies identify this ownership
family. Source diagnostics are from that build: user at 1100 and from/to
at 1142/1143. Mac SL_ShutdownSystem establishes the PC hash walk without
console critical sections or the separate script-debug reference registry.
All of these game interfaces are dead in cod2rad.
*/
#line 1094
void SL_ShutdownSystem( unsigned int user )
{
    unsigned int hash;
    HashEntry *entry;
    RefString *refStr;
#line 1100
    assert( user );
    for ( hash = 1; hash < HASH_TABLE_SIZE; hash++ )
    {
        do
        {
            entry = &scrStringGlob.hashTable[hash];
            if ( !(entry->status_next & HASH_STAT_MASK) )
                break;
            refStr = GetRefString( entry->u.str );
            if ( !(refStr->user & user) )
                break;
            refStr->user &= ~user;
            scrStringGlob.nextFreeEntry = NULL;
            SL_RemoveRefToString( entry->u.str );
        } while ( scrStringGlob.nextFreeEntry );
    }
}

/*
=============
Scr_ShutdownGameStrings
=============
*/
#line 1130
void Scr_ShutdownGameStrings( void )
{
    SL_ShutdownSystem( SL_USER_GAME );
}

/*
=============
SL_TransferSystem
=============
*/
#line 1136
void SL_TransferSystem( unsigned int from, unsigned int to )
{
    unsigned int hash;
    HashEntry *entry;
    RefString *refStr;
#line 1142
    assert( from );
    assert( to );
    for ( hash = 1; hash < HASH_TABLE_SIZE; hash++ )
    {
        entry = &scrStringGlob.hashTable[hash];
        if ( entry->status_next & HASH_STAT_MASK )
        {
            refStr = GetRefString( entry->u.str );
            if ( refStr->user & from )
                refStr->user = (refStr->user & ~from) | to;
        }
    }
}

#line 1165
/*
=============
SL_Restart
=============
*/
void SL_Restart( void )
{
	unsigned int hash;
	HashEntry *entry;
	unsigned int stringValue;
	RefString *refStr;
	unsigned char *allocBits;

	for ( hash = 1; hash < HASH_TABLE_SIZE; hash++ )
	{
		for ( entry = &scrStringGlob.hashTable[hash]; entry->status_next & HASH_STAT_MASK; entry = &scrStringGlob.hashTable[hash] )
		{
			scrStringGlob.nextFreeEntry = NULL;
			stringValue = entry->u.str;
			refStr = GetRefString( stringValue );
			if ( refStr->user & SL_USER_XZONE )
			{
				refStr->refCount = 1;
				refStr->user = SL_USER_XZONE;
			}
			else
			{
				refStr->refCount = 0;
				refStr->user = 0;
				SL_FreeString( stringValue, refStr, SL_GetRefStringLen( refStr ) + 1 );
			}
			if ( !scrStringGlob.nextFreeEntry )
				break;
		}
	}
	allocBits = MT_InitForceAlloc();
	assert( allocBits );
	for ( hash = 1; hash < HASH_TABLE_SIZE; hash++ )
	{
		entry = &scrStringGlob.hashTable[hash];
		if ( (entry->status_next & HASH_STAT_MASK) && (GetRefString( entry->u.str )->user & SL_USER_XZONE) )
			MT_ForceAllocIndex( allocBits, entry->u.str, strlen( SL_ConvertToString( entry->u.str ) ) + 1 + offsetof(RefString, str) );
	}
	MT_FinishForceAlloc( allocBits );
}

/*
=============
SL_Init
=============
*/
void SL_Init( void )
{
	if ( scrStringGlob.inited )
		SL_Restart();
	else
		SL_Clear();
}

/*
=============
SL_RemoveRefToString
=============
*/
void SL_RemoveRefToString( unsigned int stringValue )
{
	SL_RemoveRefToStringOfLen( stringValue, SL_GetRefStringLen( GetRefString( stringValue ) ) + 1 );
}


/*
Dead-code reconstruction (not original source).
The paired CoD2 SP Xbox map and complete bodies preserve the canonical
filename family, including count at source line 1230. Original CoD2 Mac
unit 57 records the unsigned c local, the 1024-byte buffer and this error
format. Nothing in cod2rad calls this family.
*/
#line 1226
static void CreateCanonicalFilename( char *newFilename, const char *filename, int count )
{
    unsigned int c;
#line 1230
    assert( count );
    do
    {
        do
        {
            c = *filename++;
        } while ( c == '\\' || c == '/' );
        while ( c >= ' ' )
        {
            *newFilename++ = tolower( c );
            if ( !--count )
                Com_Error( 1, "\x15" "Filename '%s' exceeds maximum length of %d", filename, count );
            if ( c == '/' )
                break;
            c = *filename++;
            if ( c == '\\' )
                c = '/';
        }
    } while ( c );
    *newFilename = '\0';
}

/*
=============
Scr_CreateCanonicalFilename
=============
*/
#line 1267
unsigned int Scr_CreateCanonicalFilename( const char *filename )
{
    char newFilename[1024];
    CreateCanonicalFilename( newFilename, filename, sizeof(newFilename) );
    return SL_GetString_( newFilename, 0, 7 );
}
