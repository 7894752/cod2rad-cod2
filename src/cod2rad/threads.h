/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - worker threads.
===========================================================================
*/
#ifndef THREADS_H
#define THREADS_H

typedef void (*QuantumFunction)( int quantum, int thread );

void ForEachQuantum( int count, QuantumFunction function, int threadCount );
void AcquireThreadLock( unsigned int key );
void ReleaseThreadLock( unsigned int key );

#endif
