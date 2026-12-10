/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - worker threads.
===========================================================================
*/
#include "cmdline.h"
#include "threads.h"

#define THREAD_LOCK_COUNT	211

// The dispatch record's name is reconstructed from its function/index role.
struct Quantum
{
	QuantumFunction function;
	int index;
};

struct QuantumThreadGlobals
{
	int threadCount;
	CRITICAL_SECTION quantumLock;
	CRITICAL_SECTION locks[THREAD_LOCK_COUNT];
	Quantum nextQuantum;
	int quantumCount;
};

QuantumThreadGlobals threadGlob;
/* Unreferenced storage retained beside the thread state. */
char threadData[1712]; /* Name is a recorded guess. */

/*
=============
GetNextQuantum
=============
*/
static bool GetNextQuantum( Quantum *quantum )
{
	EnterCriticalSection( &threadGlob.quantumLock );
	if ( threadGlob.nextQuantum.index == threadGlob.quantumCount )
	{
		LeaveCriticalSection( &threadGlob.quantumLock );
		return false;
	}
	*quantum = threadGlob.nextQuantum;
	threadGlob.nextQuantum.index++;
	UpdateProgress( 1 );
	LeaveCriticalSection( &threadGlob.quantumLock );
	return true;
}

/*
=============
ForEachQuantumWorkerThread
=============
*/
static DWORD WINAPI ForEachQuantumWorkerThread( void *parameter )
{
	Quantum quantum;

	while ( GetNextQuantum( &quantum ) )
		quantum.function( quantum.index, (int)parameter );

	return 0;
}

/*
=============
ForEachQuantumMultiThreaded
=============
*/
void ForEachQuantumMultiThreaded( QuantumFunction function, int threadCount )
{
	DWORD threadIds[MAX_QUANTUM_THREADS];
	HANDLE handles[MAX_QUANTUM_THREADS];
	int index;

	InitializeCriticalSection( &threadGlob.quantumLock );
	for ( index = 0; index < sizeof( threadGlob.locks ) / sizeof( threadGlob.locks[0] ); index++ )
		InitializeCriticalSection( &threadGlob.locks[index] );
	threadGlob.nextQuantum.index = 0;
	threadGlob.nextQuantum.function = function;
	for ( index = 0; index < threadCount; index++ )
		handles[index] = CreateThread( 0, 0, ForEachQuantumWorkerThread, (void *)index, 0, &threadIds[index] );
	WaitForMultipleObjects( threadCount, handles, TRUE, INFINITE );
	for ( index = THREAD_LOCK_COUNT - 1; index >= 0; index-- )
		DeleteCriticalSection( &threadGlob.locks[index] );
	DeleteCriticalSection( &threadGlob.quantumLock );
}

/*
=============
ForEachQuantum
=============
*/
void ForEachQuantum( int count, QuantumFunction function, int threadCount )
{
	int quantum;

	threadGlob.quantumCount = count;
	SetProgress( 0, count );
	threadGlob.threadCount = threadCount;
	if ( threadCount == 1 )
	{
		for ( quantum = 0; quantum < threadGlob.quantumCount; quantum++ )
		{
			function( quantum, 0 );
			UpdateProgress( 1 );
		}
	}
	else
	{
		ForEachQuantumMultiThreaded( function, threadCount );
	}
}

/*
=============
AcquireThreadLock
=============
*/
void AcquireThreadLock( const void *key )
{
	int index;

	if ( threadGlob.threadCount != 1 )
	{
		index = (unsigned int)key % THREAD_LOCK_COUNT;
		EnterCriticalSection( &threadGlob.locks[index] );
	}
}

/*
=============
ReleaseThreadLock
=============
*/
void ReleaseThreadLock( const void *key )
{
	int index;

	if ( threadGlob.threadCount != 1 )
	{
		index = (unsigned int)key % THREAD_LOCK_COUNT;
		LeaveCriticalSection( &threadGlob.locks[index] );
	}
}
