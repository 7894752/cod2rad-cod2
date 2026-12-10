/*
===========================================================================
cod2rad (Call of Duty 2 tools, 2006) - command line parsing.
===========================================================================
*/
#include "cmdline.h"
#include "threads.h"
#include "../src/universal/assertive.h"
#include "../common/targetplatform.h"
#include "../common/cmdlib.h"

options_t options;

extern "C" void SetFileExtensionRoot( const char *root );
extern "C" const char *GetBspExtension( void );
extern "C" void FS_InitToolFilesystem( const char *basepath, const char *game, const char *basegame );

/*
=============
SetDefaultOptions
=============
*/
static void SetDefaultOptions( void )
{
	SYSTEM_INFO info;
	int count;

	GetSystemInfo( &info );
	count = info.dwNumberOfProcessors;
	if ( count < 1 )
		count = 1;
	else if ( count > MAX_QUANTUM_THREADS )
		count = MAX_QUANTUM_THREADS;

	options.threads = count;
	options.modelShadows = true;
	options.saveRelight = true;
	options.relight = true;
	options.noRadiosity = false;
	options.unused1 = false;
	options.superSample = 2;
	options.jitter = 0.75f;
	options.traces = 32;
	options.doubleTraces = 64;
	options.groundTraces = 16;
	options.groundTraceRadius = 24;
	options.gridTraces = 32;
	options.gridTraceRadius = 24;
	options.sunDirection[0] = 0.441835f;
	options.sunDirection[1] = 0.568070f;
	options.sunDirection[2] = 0.694313f;
	options.sunColor[0] = 0.7f;
	options.sunColor[1] = 0.7f;
	options.sunColor[2] = 0.7f;
	options.skyColor[0] = 0.3f;
	options.skyColor[1] = 0.3f;
	options.skyColor[2] = 0.3f;
	options.bounceFractionSet = false;
	options.bounceFraction = 0.6f;
	options.gamma = 2.2f;
	options.contrastGain = 0.3f;
	options.verbose = false;
	options.quiet = false;
	options.warningLevel = 4;
	strcpy( options.baseGame, "main" );
}

#line 89
/*
=============
PCL_Integer
=============
*/
static int PCL_Integer( int argc, char **const argv, int *destination, int min, int max )
{
	int value;

	assert( argc >= 1 );
	assert( min < max );
	if ( argc < 2 )
		ErrorMsg( "%s: missing argument\n", argv[0] );
	value = atoi( argv[1] );
	*destination = value;
	if ( value < min )
	{
		WarningMsg( 1, "%s: clamping to %i\n", argv[0], min );
		*destination = min;
	}
	else if ( value > max )
	{
		WarningMsg( 1, "%s: clamping to %i\n", argv[0], max );
		*destination = max;
	}
	return 2;
}

#line 113
/*
=============
PCL_Float
=============
*/
static int PCL_Float( int argc, char **const argv, float *destination, float min, float max )
{
	float value;

	assert( argc >= 1 );
	assert( min < max );
	if ( argc < 2 )
		ErrorMsg( "%s: missing argument\n", argv[0] );
	value = (float)atof( argv[1] );
	*destination = value;
	if ( value < min )
	{
		WarningMsg( 1, "%s: clamping to %g\n", argv[0], min );
		*destination = min;
	}
	else if ( value > max )
	{
		WarningMsg( 1, "%s: clamping to %g\n", argv[0], max );
		*destination = max;
	}
	return 2;
}

/*
=============
PCL_Verbose
=============
*/
static int PCL_Verbose( int argc, char **const argv )
{
	options.verbose = true;
	return 1;
}

/*
=============
PCL_Quiet
=============
*/
static int PCL_Quiet( int argc, char **const argv )
{
	options.quiet = true;
	return 1;
}

/*
=============
PCL_Warn
=============
*/
static int PCL_Warn( int argc, char **const argv )
{
	return PCL_Integer( argc, argv, &options.warningLevel, 0, 4 );
}

#line 217
/*
=============
PCL_TargetPlatform
=============
*/
static int PCL_TargetPlatform( int argc, char **const argv )
{
	SetTargetPlatform( argv[1] );
	assert( targetPlatform );
	return 2;
}

/*
=============
PCL_Fast
=============
*/
static int PCL_Fast( int argc, char **const argv )
{
	options.modelShadows = false;
	options.superSample = 1;
	options.traces = 16;
	options.doubleTraces = 32;
	return 1;
}

/*
=============
PCL_Extra
=============
*/
static int PCL_Extra( int argc, char **const argv )
{
	options.modelShadows = true;
	options.superSample = 3;
	options.traces = 64;
	options.doubleTraces = 128;
	return 1;
}

/*
=============
PCL_ModelShadow
=============
*/
static int PCL_ModelShadow( int argc, char **const argv )
{
	options.modelShadows = true;
	return 1;
}

/*
=============
PCL_NoModelShadow
=============
*/
static int PCL_NoModelShadow( int argc, char **const argv )
{
	options.modelShadows = false;
	return 1;
}

/*
=============
PCL_RadiosityTraces
=============
*/
static int PCL_RadiosityTraces( int argc, char **const argv )
{
	int consumed;

	consumed = PCL_Integer( argc, argv, &options.traces, 8, 2048 );
	options.doubleTraces = 2 * options.traces;
	return consumed;
}

/*
=============
PCL_RadiosityJitter
=============
*/
static int PCL_RadiosityJitter( int argc, char **const argv )
{
	return PCL_Float( argc, argv, &options.jitter, 0.0f, 1.0f );
}

/*
=============
PCL_SuperSample
=============
*/
static int PCL_SuperSample( int argc, char **const argv )
{
	return PCL_Integer( argc, argv, &options.superSample, 1, 8 );
}

/*
=============
PCL_BounceFraction
=============
*/
static int PCL_BounceFraction( int argc, char **const argv )
{
	options.bounceFractionSet = true;
	return PCL_Float( argc, argv, &options.bounceFraction, 0.0f, 0.9f );
}

/*
=============
PCL_Gamma
=============
*/
static int PCL_Gamma( int argc, char **const argv )
{
	return PCL_Float( argc, argv, &options.gamma, 0.25f, 4.0f );
}

/*
=============
PCL_ContrastGain
=============
*/
static int PCL_ContrastGain( int argc, char **const argv )
{
	options.contrastGainSet = true;
	return PCL_Float( argc, argv, &options.contrastGain, 0.0f, 1.0f );
}

/*
=============
PCL_Threads
=============
*/
static int PCL_Threads( int argc, char **const argv )
{
	return PCL_Integer( argc, argv, &options.threads, 1, MAX_QUANTUM_THREADS );
}

/*
=============
DumpBoolOption
=============
*/
static void DumpBoolOption( const char *name, bool value )
{
	PrintMsg( "%-30s %s\n", name, value ? "enabled" : "disabled" );
}

/*
=============
DumpIntOption
=============
*/
static void DumpIntOption( const char *name, int value )
{
	PrintMsg( "%-30s %i\n", name, value );
}

/*
=============
DumpFloatOption
=============
*/
static void DumpFloatOption( const char *name, float value )
{
	PrintMsg( "%-30s %g\n", name, value );
}

/*
=============
PCL_DumpOptions
=============
*/
static int PCL_DumpOptions( int argc, char **const argv )
{
	DumpIntOption( "number of threads:", options.threads );
	DumpFloatOption( "bounce fraction:", options.bounceFraction );
	DumpFloatOption( "contrast gain:", options.contrastGain );
	DumpFloatOption( "gamma:", options.gamma );
	DumpIntOption( "traces:", options.traces );
	DumpFloatOption( "jitter:", options.jitter );
	DumpBoolOption( "model shadows:", options.modelShadows );
	DumpBoolOption( "verbose messages:", options.verbose );
	return 1;
}

static const CmdlineOption cmdlineOptions[] =
{
	{ "-Verbose", "Turns on verbose prints", PCL_Verbose },
	{ "-Quiet", "Turns off progress counters (can be used with -Verbose)", PCL_Quiet },
	{ "-Warn", "Sets the warning level", PCL_Warn },
	{ "-Platform", "Target platform (pc, etc)", PCL_TargetPlatform },
	{ "-Fast", "Use fast presets for several options", PCL_Fast },
	{ "-Extra", "Use high-quality presets for several options", PCL_Extra },
	{ "-ModelShadow", "Allows model surfaces to cast shadows", PCL_ModelShadow },
	{ "-NoModelShadow", "Prevents model surfaces from casting shadows", PCL_NoModelShadow },
	{ "-Traces", "Number of traces to do from each sample point", PCL_RadiosityTraces },
	{ "-Jitter", "Breaks up aliasing from trace pattern (0 none, 1 max)", PCL_RadiosityJitter },
	{ "-SuperSample", "Turns each sample into NxN samples instead", PCL_SuperSample },
	{ "-BounceFraction", "Higher values are more washed out, lower values darker", PCL_BounceFraction },
	{ "-Gamma", "Gamma value assumed to be implicitly stored in textures", PCL_Gamma },
	{ "-ContrastGain", "Increase lighting contrast (0 no change, 1 max)", PCL_ContrastGain },
	{ "-Threads", "Allows using more or fewer threads than processors", PCL_Threads },
	{ "-DumpOptions", "Displays current settings of most parameters", PCL_DumpOptions },
};

/*
=============
PCL_Usage
=============
*/
void PCL_Usage( void )
{
	unsigned int i;

	PrintMsg( "USAGE: cod2rad [args] mapname, where args is 0 or more of the following.\n" );
	PrintMsg( "Options ignore capitalization; it is only present in the list for clarity.\n" );
	for ( i = 0; i < sizeof( cmdlineOptions ) / sizeof( cmdlineOptions[0] ); i++ )
		PrintMsg( "%-20s %s\n", cmdlineOptions[i].option, cmdlineOptions[i].description );
}

/*
=============
DispatchCommands_Internal
=============
*/
static bool DispatchCommands_Internal( int argc, char **const argvStart, int minArgs )
{
	char **argv;
	unsigned int i;
	int count;

	argv = argvStart;
	while ( argc > minArgs )
	{
		for ( i = 0; i < sizeof( cmdlineOptions ) / sizeof( cmdlineOptions[0] ); i++ )
		{
			if ( !stricmp( argv[0], cmdlineOptions[i].option ) )
			{
				count = cmdlineOptions[i].handler( argc, argv );
				if ( count <= 0 )
				{
					PCL_Usage();
					return false;
				}
				argc -= count;
				argv += count;
				break;
			}
		}
		if ( i == sizeof( cmdlineOptions ) / sizeof( cmdlineOptions[0] ) )
		{
			PCL_Usage();
			PrintMsg( "\n" );
			ErrorMsg( "Unknown argument '%s'\n", argv[0] );
		}
	}
	if ( argc != minArgs )
	{
		PCL_Usage();
		return false;
	}
	return true;
}

#line 443
/*
=============
ParseCommandLine
=============
*/
bool ParseCommandLine( int argc, char **argv )
{
	char executableDir[1024];
	char *slash;
	char *dot;

	SetDefaultOptions();
	strcpy( executableDir, argv[0] );
	slash = __max( strrchr( executableDir, '/' ), strrchr( executableDir, '\\' ) );
	if ( slash )
		*slash = 0;
	assert( argc >= 1 );
	argc--;
	argv++;
	if ( !argc )
	{
		PCL_Usage();
		return false;
	}

#line 469
	SetFileExtensionRoot( "d3d" );

	strcpy( options.mapFilename, argv[argc - 1] );
	slash = __max( strrchr( options.mapFilename, '/' ), strrchr( options.mapFilename, '\\' ) );
	dot = strrchr( options.mapFilename, '.' );
	if ( dot && ( !slash || dot > slash ) )
	{
		*dot = 0;
	}
	strcat( options.mapFilename, GetBspExtension() );

	if ( !DispatchCommands_Internal( argc, argv, 1 ) )
	{
		return false;
	}

	if ( !CheckTargetPlatformSet() )
	{
		return false;
	}

	if ( options.mapFilename[0] == '-' || options.mapFilename[0] == '?' )
	{
		return false;
	}

	assert( targetPlatform );
	SetQdirFromPath( options.mapFilename );
	FS_InitToolFilesystem( qdir, "", "" );
	return true;
}
