/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - worker threads.
===========================================================================
*/
#include "cmdline.h"
#include "threads.h"

#define THREAD_LOCK_COUNT	211
#define MAX_QUANTUM_THREADS			2

struct QuantumThreadGlobals
{
	int threadCount;
	CRITICAL_SECTION quantumLock;
	CRITICAL_SECTION locks[THREAD_LOCK_COUNT];
	QuantumFunction function;
	int nextQuantum;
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
static bool GetNextQuantum( QuantumFunction *function, int *quantum )
{
	EnterCriticalSection( &threadGlob.quantumLock );
	if ( threadGlob.nextQuantum == threadGlob.quantumCount )
	{
		LeaveCriticalSection( &threadGlob.quantumLock );
		return false;
	}
	*function = threadGlob.function;
	*quantum = threadGlob.nextQuantum++;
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
	QuantumFunction function;
	int quantum;

	while ( GetNextQuantum( &function, &quantum ) )
		function( quantum, (int)parameter );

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
	threadGlob.nextQuantum = 0;
	threadGlob.function = function;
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
void AcquireThreadLock( unsigned int key )
{
	if ( threadGlob.threadCount != 1 )
		EnterCriticalSection( &threadGlob.locks[key % THREAD_LOCK_COUNT] );
}

/*
=============
ReleaseThreadLock
=============
*/
void ReleaseThreadLock( unsigned int key )
{
	if ( threadGlob.threadCount != 1 )
		LeaveCriticalSection( &threadGlob.locks[key % THREAD_LOCK_COUNT] );
}
