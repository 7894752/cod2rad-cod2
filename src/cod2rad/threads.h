/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - worker threads.
===========================================================================
*/
#ifndef THREADS_H
#define THREADS_H

#define MAX_QUANTUM_THREADS	2

typedef void (*QuantumFunction)( int quantum, int thread );

void ForEachQuantum( int count, QuantumFunction function, int threadCount );
void AcquireThreadLock( const void *key );
void ReleaseThreadLock( const void *key );

#endif
