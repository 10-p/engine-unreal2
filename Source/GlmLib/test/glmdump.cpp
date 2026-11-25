/*=============================================================================
	glmdump: Golem alone, as a check of a build of it (S2 of the native work,
	<work folder>/analysis/native-work/STUDY.md). Golem imports nothing from
	the engine, so this program is all it needs:

	- the workspace the game loads (System/U2.gws: every .gem under Meshes),
	  started as the engine starts it (ULegendMesh::StaticInit);
	- one entity per blueprint, made as the engine makes it (the blueprint's
	  factory, no parameters);
	- the entity's points (and normals) worked out at rest, then for a few of
	  its scripts at fixed fractions of their length, as the engine brings a
	  channel up to date (frame, blend 1, ProcessUpdate) and draws
	  (EntityVertexEval of level 0);
	- per evaluation a digest of the values (mean and deviation per axis,
	  rounded, so that x87 against SSE, or another compiler's rounding, does
	  not show; PrintVectors), and every line the library logs.

	Two builds of it print the same text when the two Golems agree (compare.py
	allows one unit of the last place in a digest's numbers): natively
	(g++/clang, CMakeLists.txt beside this file) and for Windows with the
	build.py toolchain against the standalone GlmLibSA.dll (build-wine.py),
	run under wine. Not part of the game.

	glmdump [System folder] [-q points grid] [-n normals grid] [-v] [-b text] [-x87 64]
		System folder: where U2.gws is (default: the current folder)
		-q 10: the points' digests in tenths of a unit; -n 100: the normals' in hundredths
		-v: every point of every evaluation (to find where two builds part)
		-b text: only the blueprints whose name has this text
		-r: a draw of the library's random generator after each blueprint
		-vb text: -v for the blueprints whose name has this text (all are evaluated)
		-x87 64: natively on x87, Linux's 64-bit precision (default: Windows' 53)
=============================================================================*/

#include "GlmLib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

using namespace GLM;

/*-----------------------------------------------------------------------------
	The application and the log, as the engine gives them.
-----------------------------------------------------------------------------*/

class FDumpApp : public ILibApp
{
public:
	char* AppGetName( bool Long )			{ return (char*)"glmdump"; }
	float AppGetVersion()					{ return 1.f; }
	void AppQuit()							{ exit( 0 ); }
	void AppError( char* Text )				{ printf( "ERROR %s\n", Text ? Text : "" ); fflush( stdout ); exit( 1 ); }
	GlmUnsignedLong AppArgc()					{ return 0; }
	char* AppArgv( GlmUnsignedLong Index )	{ return 0; }
};

// Every line the library logs, with the workspace's root folder (a full path, which differs between machines and
// between Windows and here) written as <root>, and the line end taken away.
class FDumpLog : public ILogTarget
{
public:
	char	mRoot[1024];
	int		mLines;
	FDumpLog() : mLines( 0 ) { mRoot[0] = 0; }
	void LogOpen() {}
	void LogClose() {}
	void LogWrite( const char* Line )
	{
		char Text[8192];
		Text[0] = 0;
		size_t RootLength = strlen( mRoot );
		for( const char* At = Line ? Line : ""; *At; )
		{
			size_t Length = strlen( Text );
			if( Length >= sizeof(Text)-16 )
				break;
			if( RootLength && strncmp( At, mRoot, RootLength )==0 )
			{
				strcat( Text, "<root>" );
				At += RootLength;
			}
			else if( *At!='\n' && *At!='\r' )
			{
				Text[Length] = *At++;
				Text[Length+1] = 0;
			}
			else
				At++;
		}
		printf( "LOG %s\n", Text );
		mLines++;
	}
};

static FDumpApp GApp;
static FDumpLog GLog;

/*-----------------------------------------------------------------------------
	Digests.
-----------------------------------------------------------------------------*/

static int Round( double Value, double Grid )
{
	return (int)floor( Value * Grid + 0.5 );
}

static double GPointGrid = 10.0, GNormalGrid = 100.0;
static bool GVerbose = false;
static const char* GOnly = 0;
static bool GRandomTrace = false;
static const char* GVerboseOnly = 0;

// A draw of the library's generator (msvcrt's rand in the Windows build, LIB_Random natively), to see where two
// builds' sequences part (-r: one after each blueprint; it changes what follows, the same way in both builds).
static int LibraryRandom()
{
#if defined(_WIN32)
	return rand();
#else
	return LIB_Random();
#endif
}

//
// The digest of an evaluation's buffer of Count vectors: the count, the mean and the standard deviation of each
// axis, rounded to 1/Grid (points: tenths of a unit; normals: hundredths), and how many values are not finite.
// Sums over every point, so that the rounding of single values does not show (one value off by a last place moves
// a sum by that much divided by the count), while a point that moves does. compare.py takes one unit of the last
// place either way as equal: a sum close to a rounding boundary may still fall either side of it.
//
static void PrintVectors( const char* What, const VVec3* Data, GlmUnsignedLong Count, double Grid )
{
	double Sum[3] = { 0, 0, 0 }, Squares[3] = { 0, 0, 0 };
	GlmUnsignedLong Good = 0, Bad = 0;
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		const float* V = &Data[i].x;
		if( GVerbose )
			printf( "  %s %lu %.9g %.9g %.9g\n", What, (unsigned long)i, V[0], V[1], V[2] );
		if( !(V[0]==V[0]) || !(V[1]==V[1]) || !(V[2]==V[2]) || V[0]-V[0]!=0.f || V[1]-V[1]!=0.f || V[2]-V[2]!=0.f )
		{
			Bad++;
			continue;
		}
		Good++;
		for( int c=0; c<3; c++ )
		{
			Sum[c] += V[c];
			Squares[c] += (double)V[c] * V[c];
		}
	}
	int Mean[3] = { 0, 0, 0 }, Deviation[3] = { 0, 0, 0 };
	for( int c=0; c<3 && Good; c++ )
	{
		double M = Sum[c] / Good;
		double Variance = Squares[c] / Good - M * M;
		Mean[c] = Round( M, Grid );
		Deviation[c] = Round( Variance > 0.0 ? sqrt( Variance ) : 0.0, Grid );
	}
	printf( " %s %lu m=(%d,%d,%d) s=(%d,%d,%d)", What, (unsigned long)Count, Mean[0], Mean[1], Mean[2], Deviation[0], Deviation[1], Deviation[2] );
	if( Bad )
		printf( " not-finite %lu", (unsigned long)Bad );
}

/*-----------------------------------------------------------------------------
	Entities.
-----------------------------------------------------------------------------*/

struct FBlueprint
{
	char				mName[512];
	RGemBlueprintBase*	mBlueprint;
};
static FBlueprint* GBlueprints = 0;
static int GBlueprintCount = 0, GBlueprintAlloc = 0;

// Every blueprint below Item: its name with the folders and file above it.
static void FindBlueprints( RGemTreeItem* Item, const char* Path )
{
	char Name[512];
	snprintf( Name, sizeof(Name), "%s%s%s", Path, Path[0] ? "/" : "", Item->GemItemGetName() ? Item->GemItemGetName() : "" );
	if( RGemBlueprintBase* Blueprint = GlmCast<RGemBlueprintBase>( Item ) )
	{
		if( GBlueprintCount==GBlueprintAlloc )
		{
			GBlueprintAlloc = GBlueprintAlloc*2 + 64;
			GBlueprints = (FBlueprint*)realloc( GBlueprints, GBlueprintAlloc*sizeof(FBlueprint) );
		}
		strcpy( GBlueprints[GBlueprintCount].mName, Name );
		GBlueprints[GBlueprintCount].mBlueprint = Blueprint;
		GBlueprintCount++;
	}
	for( GlmUnsignedLong i=0; i<Item->TreeGetChildCount(); i++ )
		if( RGemTreeItem* Child = Item->TreeGetChild( i ) )
			FindBlueprints( Child, Path[0] || Item->mParent ? Name : "" );
}

static int CompareBlueprints( const void* A, const void* B )
{
	return strcmp( ((const FBlueprint*)A)->mName, ((const FBlueprint*)B)->mName );
}

// The points and normals of level 0 of the entity's model, as the engine evaluates them for drawing.
static void Evaluate( REntEntity* Entity, const char* What )
{
	IEntModel* Model = Entity->EntityGetModel();
	IEntModelLevel* Level = Model ? Model->ModelGetLevel( 0 ) : 0;
	if( !Level )
	{
		printf( "  %s: no model level\n", What );
		return;
	}
	GlmUnsignedLong PointCount = Level->LevelGetPointCount(), NormalCount = Level->LevelGetNormalCount();
	VVec3* Points = (VVec3*)calloc( PointCount+65536, sizeof(VVec3) );
	VVec3* Normals = (VVec3*)calloc( NormalCount+65536, sizeof(VVec3) );
	CEntVertexEval Eval;
	memset( &Eval, 0, sizeof(Eval) );
	Eval.mRetailUnknown120[0] |= 1;
	Eval.mPoints.mFlags = ENTVEBF_Evaluate;
	Eval.mPoints.mData = Points;
	Eval.mPoints.mCount = PointCount;
	Eval.mPoints.mEvalStyle = Level->LevelGetPointEvalStyle();
	Eval.mNormals.mFlags = ENTVEBF_Evaluate;
	Eval.mNormals.mData = Normals;
	Eval.mNormals.mCount = NormalCount;
	Eval.mNormals.mEvalStyle = Level->LevelGetNormalEvalStyle();
	bool Done = Entity->EntityVertexEval( Eval );
	printf( "  %s:%s", What, Done ? "" : " (not evaluated)" );
	PrintVectors( "points", Points, PointCount, GPointGrid );
	PrintVectors( "normals", Normals, NormalCount, GNormalGrid );
	printf( "\n" );
	free( Points );
	free( Normals );
}

static void SetNodeBlends( REntEntity* Entity )
{
	for( GlmUnsignedLong n=0; n<Entity->EntityGetNodeCount(); n++ )
		if( REntNode* Node = Entity->EntityGetNode( n, false ) )
			Node->NodeSetBlend( 1.f );
}

static void DumpBlueprint( FBlueprint& Item )
{
	printf( "BLUEPRINT %s\n", Item.mName );
	IEntEntityFactory* Factory = Item.mBlueprint;
	REntEntity* Entity = Factory->EntityFactoryNew( 0 );
	if( !Entity )
	{
		printf( "  no entity\n" );
		return;
	}
	IEntModel* Model = Entity->EntityGetModel();
	GlmUnsignedLong Anims = Entity->EntityGetAnimCount();
	printf( "  model %s nodes %lu materials %lu attachments %lu scripts %lu channels %lu\n", Model ? "yes" : "no",
		(unsigned long)Entity->EntityGetNodeCount(), (unsigned long)Entity->EntityGetMaterialCount(),
		(unsigned long)Entity->EntityGetAttachmentCount(), (unsigned long)Anims, (unsigned long)Entity->EntityGetChannelCount() );
	if( !Model )
		return;
	SetNodeBlends( Entity );
	Evaluate( Entity, "rest" );

	// The first, middle and last scripts, at fixed fractions of their length, on channel 0.
	GlmUnsignedLong Picks[3] = { 0, Anims/2, Anims ? Anims-1 : 0 };
	static const float Fractions[3] = { 0.f, 0.37f, 0.81f };
	for( int p=0; p<3 && Anims; p++ )
	{
		if( (p==1 && Picks[1]==Picks[0]) || (p==2 && (Picks[2]==Picks[1] || Picks[2]==Picks[0])) )
			continue;
		IEntScript* Script = Entity->EntityGetAnimIndexed( Picks[p] );
		if( !Script )
			continue;
		IEntScriptProcess* Process = Script->EntScriptSpawnProcess( Entity );
		if( !Process )
		{
			printf( "  script %lu %s: no process\n", (unsigned long)Picks[p], Script->EntScriptGetName() );
			continue;
		}
		Entity->EntitySetChannelProcess( 0, Process, false );
		float Frames = Script->EntScriptGetFrameCount();
		for( int f=0; f<3; f++ )
		{
			char What[256];
			snprintf( What, sizeof(What), "script %lu %s frame %d/100 of %d", (unsigned long)Picks[p], Script->EntScriptGetName(),
				(int)(Fractions[f]*100.f+0.5f), Round( Frames, 1.0 ) );
			SetNodeBlends( Entity );
			Process->ProcessSetFrame( Frames * Fractions[f] );
			Process->ProcessSetBlend( 1.f );
			Process->ProcessUpdate();
			if( GVerbose )
				for( GlmUnsignedLong t=0; t<Process->ProcessGetThreadCount(); t++ )
					if( IEntScriptThread* Thread = Process->ProcessGetThread( t ) )
						printf( "  thread %lu %s time %.9g\n", (unsigned long)t, Thread->ThreadGetAbilityName(), Thread->ThreadGetTime() );
			Evaluate( Entity, What );
		}
		Entity->EntitySetChannelProcess( 0, 0, false );
		Process->ProcessDestroy();
	}
}

/*-----------------------------------------------------------------------------
	Main.
-----------------------------------------------------------------------------*/

//
// The x87 unit's precision as a Windows program has it: 53 bits (control word 0x27f; Windows and wine start every
// thread so, Linux at 64 bits). Values a compiler keeps in x87 registers are then rounded as in the stock game, and
// as in the wine build of this program. Only for an x87 build (32-bit x86 without SSE math): SSE has no such mode.
// -x87 64 leaves Linux's own.
//
static void SetX87Precision53()
{
#if defined(__i386__) && !defined(_WIN32) && !defined(__SSE2_MATH__)
	unsigned short Control = 0x27f;
	__asm__ volatile( "fldcw %0" : : "m" (Control) );
#endif
}

int main( int argc, char** argv )
{
	const char* Folder = 0;
	bool X87Native = false;
	for( int i=1; i<argc; i++ )
	{
		if( strcmp( argv[i], "-q" )==0 && i+1<argc )
			GPointGrid = atof( argv[++i] );
		else if( strcmp( argv[i], "-n" )==0 && i+1<argc )
			GNormalGrid = atof( argv[++i] );
		else if( strcmp( argv[i], "-v" )==0 )
			GVerbose = true;
		else if( strcmp( argv[i], "-r" )==0 )
			GRandomTrace = true;
		else if( strcmp( argv[i], "-vb" )==0 && i+1<argc )
			GVerboseOnly = argv[++i];
		else if( strcmp( argv[i], "-b" )==0 && i+1<argc )
			GOnly = argv[++i];
		else if( strcmp( argv[i], "-x87" )==0 && i+1<argc )
			X87Native = strcmp( argv[++i], "64" )==0;
		else
			Folder = argv[i];
	}
	if( !X87Native )
		SetX87Precision53();
	setvbuf( stdout, 0, _IOFBF, 1 << 16 );
	printf( "GLMDUMP points 1/%g normals 1/%g\n", GPointGrid, GNormalGrid );
	if( Folder && !DISK_SetCurrentFolder( Folder ) )
	{
		printf( "ERROR no folder %s\n", Folder );
		return 1;
	}

	// As ULegendMesh::StaticInit starts the library.
	LIB_SetApp( &GApp );
	LOG_Init( LOGLEVEL_Log, 0 );
	LOG_AddTarget( &GLog );
	TIME_Init();
	GEM_Init();		// (PLG_Init( "plugins" ) left out: the only plug-in is the editor's, a Windows DLL)
	ENT_Init();
	strcpy( GLog.mRoot, DISK_GetFullPath( "..\\Meshes" ) );
	RGemWorkspaceFolder* Workspace = RGemWorkspaceFolder::StaticNew();
	if( !Workspace || !Workspace->GemWorkspaceLoad( "U2.gws" ) )
	{
		printf( "ERROR U2.gws did not load\n" );
		return 1;
	}
	printf( "WORKSPACE %s\n", Workspace->GemItemGetName() );

	FindBlueprints( Workspace, "" );
	qsort( GBlueprints, GBlueprintCount, sizeof(FBlueprint), CompareBlueprints );
	printf( "BLUEPRINTS %d\n", GBlueprintCount );
	for( int i=0; i<GBlueprintCount; i++ )
	{
		if( GOnly && !strstr( GBlueprints[i].mName, GOnly ) )
			continue;
		if( GVerboseOnly )
			GVerbose = strstr( GBlueprints[i].mName, GVerboseOnly )!=0;
		DumpBlueprint( GBlueprints[i] );
		if( GRandomTrace )
			printf( "  random %d\n", LibraryRandom() );
		fflush( stdout );
	}
	printf( "END log lines %d\n", GLog.mLines );
	return 0;
}
