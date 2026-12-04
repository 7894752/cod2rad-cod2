/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - entry point.
===========================================================================
*/
#include "cmdline.h"
#include "../common/q_shared.h"

void SL_Init( void );
bool Map_Read( const char *filename );
void Map_Write( const char *filename );
void Compile( int threads );

/*
=============
Com_Error
=============
*/
void Com_Error( int code, const char *fmt, ... )
{
	enum { COM_ERROR_MESSAGE_CAPACITY = 65536 };
	char buffer[COM_ERROR_MESSAGE_CAPACITY];
	va_list argptr;

	va_start( argptr, fmt );
	_vsnprintf( buffer, sizeof( buffer ), fmt, argptr );
	ErrorMsg( "%s", buffer );
}

/*
=============
Sys_IsMainThread
=============
*/
bool Sys_IsMainThread( void )
{
	return true;
}

/*
=============
main
=============
*/
int main( int argc, char **argv )
{
	unsigned long started;
	int elapsed;
	int hours;
	int minutes;
	int seconds;

	started = timeGetTime();
	SetErrorHandler( ErrorMsgV );
	if ( ParseCommandLine( argc, argv ) )
	{
		SL_Init();
		if ( Map_Read( options.mapFilename ) )
		{
			Compile( options.threads );
			Map_Write( options.mapFilename );
			elapsed = ( timeGetTime() - started + 500 ) / 1000;
			hours = elapsed / 3600;
			minutes = elapsed % 3600 / 60;
			seconds = elapsed % 60;
			printf( "\nEntire light compile finished in " );
			if ( hours )
				printf( "%i hours ", hours );
			if ( minutes )
				printf( "%i minutes ", minutes );
			printf( "%i seconds\n", seconds );
		}
	}
	return 0;
}
