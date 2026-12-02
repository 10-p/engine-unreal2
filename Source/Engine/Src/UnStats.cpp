/*=============================================================================
	UnStats.cpp: In game performance statistics of the retail Unreal II.

	The retail engine keeps its statistics in one FStats object (UEngine::Stats;
	Retail/UnStats.h): a member per counter, cleared every time the display has
	shown them, and an accumulator per displayed value (Legend's: the minimum,
	maximum and average since STAT CLEAR). XMP's later FStats (GStats, counters
	registered by name) is not in this file any more.

	Written from the stock Engine.dll (FStats::FStats 0x10445870, Reset
	0x10444f90, ResetFrameTimeWindow 0x10444f30, ClearStats 0x10444fd0,
	LogHitchStats 0x10445700, Update 0x10446110, Render 0x10447e70). Render is
	56 KB of code in the stock DLL, nearly all of it one line of display after
	another: it is written here from the tables read out of it (which counter,
	which accumulator, which label, in which order: analysis/engine-work/a) and
	from reading the code around them, with the lines as macros. Compared
	since with the stock disassembly line by line (rev2: the three copies of
	the quick statistics, the column layout, the conversions, the colours).
=============================================================================*/

#include "EnginePrivate.h"
#include "UnNet.h"
#include "../../UI/Inc/UnUIRender.h"
#include "FTimerManager.h"

// The frame rate under which the statistics lock themselves and the game pauses (never, as shipped).
EXECVAR( FLOAT, MinFPS, -1.0f );

// When set, the quick statistics are counted and not drawn (an exec variable: 0x10765758 in the stock DLL).
EXECVAR( INT, bStatQuiet, 0 );

// The count of Matinee scenes that are running: 0x4c of GMatineeTools in the stock DLL (ASceneManager::SceneStarted
// counts it up, SceneEnded down). It is FMatineeTools::ScenesExecuting; our FMatineeTools (XMP's, with the
// preview actor list the retail one has not) keeps it at 0x64.
#define RETAIL_MATINEE_RUNNING_SCENES (GMatineeTools.ScenesExecuting)

// The cycles FStats::Render itself takes, taken out of the frame it measures (0x107657ac).
static DWORD GStatsCycles = 0;

/*-----------------------------------------------------------------------------
	FStats.
-----------------------------------------------------------------------------*/

FStats::FStats()
{
	Mode				= 0;
	LastFrameCycles		= 0;
	LastHitchCycles		= 0;
	FPSDeviation		= 0;
	FPSDeviationCount	= 0;
	Reset();
	ResetFrameTimeWindow();
}

FStats::~FStats()
{
}

//
// Clears the counters of the frame.
//
void FStats::Reset()
{
	appMemzero( this, 0x190 );
	Frames = 1;
}

void FStats::ResetFrameTimeWindow()
{
	TotalFrameRate = 0.f;
	ListStart = 0;
	ListEnd = 0;
	ListCount = 0;
	for( INT i=0; i<ARRAY_COUNT(FrameTimeSamples); i++ )
		FrameTimeSamples[i] = -1.0f;
	TotalFrameTime = 0.f;
	NumFrameSamples = 0;
	MinLastSec =  9999.0f;
	MaxLastSec = -9999.0f;
}

//
// Clears the accumulators (STAT CLEAR).
//
void FStats::ClearStats()
{
	guard(FStats::ClearStats);

	// (The stock function leaves six accumulators as they are: these.)
	FStatAccumulator* First = &BSP_DynamicLightingCyclesA;
	for( INT i=0; i<127; i++ )
	{
		FStatAccumulator* A = First + i;
		if( A==&BSP_DynamicLightingCyclesA || A==&BSP_DynamicLightsA || A==&BSP_SectionsA || A==&BSP_TrianglesA
		||	A==&RetailUnknown48cA || A==&Stencil_TrianglesA )
			continue;
		A->ClearStats();
	}
	LastHitchCycles = 0;
	LastSecondCycles = appCycles();
	FPSDeviation = 0;
	FPSDeviationCount = 0;

	unguard;
}

void FStats::LogHitchStats()
{
	guard(FStats::LogHitchStats);

	debugf( TEXT("Hitch Stats: %d hitches over %d seconds"), (INT)Frame_HitchesA.GetStatsMax(), (INT)Frame_SecondsA.GetStatsMax() );

	FLOAT Deviation = appSqrt( FPSDeviation / (FLOAT)(DWORD)FPSDeviationCount );
	debugf( TEXT("Stats: %4.1f Min FPS %4.1f Max FPS %4.1f Avg FPS"),
		Frame_FPSA.GetStatsAvg() - (Deviation + Deviation),
		Frame_FPSA.GetStatsMax(),
		Frame_FPSA.GetStatsAvg() );

	unguard;
}

//
// Called once a frame with what is displayed (0: nothing): the counters start again when that changes, and while
// something is displayed the frames are counted, for the display to show values per frame.
//
void FStats::Update( INT InMode )
{
	guard(FStats::Update);
	if( Mode != InMode )
	{
		Reset();
		Mode = InMode;
	}
	if( Mode )
		Frames++;
	unguard;
}

/*-----------------------------------------------------------------------------
	The display.
-----------------------------------------------------------------------------*/

// Budgets (milliseconds of a frame) the quick statistics colour their lines by (stock: locals of Render).
static const FLOAT FrameBudget			= 33.3f;
static const FLOAT GameBudget			= 12.0f;
static const FLOAT UnknownBudget		=  0.2f;
static const FLOAT UIBudget				=  0.5f;
static const FLOAT PresentBudget		=  0.1f;
static const FLOAT RenderUnknownBudget	=  0.5f;
static const FLOAT RenderBudget			= 20.0f;

enum { LINEHEIGHT=8 };		// vertical space between lines.
enum { SECTIONSPACE=170 };	// horizontal space between sections.
enum { ROWSPACE=8 };		// vertical space between rows.
enum { ROWSTART=16 };		// starting sectional X position.

static const FColor StatWhite ( 255, 255, 255, 255 );
static const FColor StatGreen (   0, 255,   0, 255 );
static const FColor StatYellow( 255, 255,   0, 255 );
static const FColor StatRed   ( 255,   0,   0, 255 );
static const FColor StatGrey  ( 128, 128, 128, 255 );

//
// A line of text through the canvas, at X and the canvas' current line. Returns the text. (Stock 0x10444eb0.)
//
static FString VARARGS DrawStat( UCanvas* Canvas, FColor Color, INT X, const TCHAR* Fmt, ... )
{
	TCHAR Text[4096];
	GET_VARARGS( Text, ARRAY_COUNT(Text), Fmt, Fmt );
	Canvas->CurX = X;
	Canvas->Color = Color;
	Canvas->WrappedPrintf( Canvas->DebugFont, 0, Text );
	return FString(Text);
}

//
// The columns of lines drawn with the UI's renderer (the quick and the render statistics; stock: locals of Render).
// A section's header goes beside the last section, or under the row when the viewport has no room, and is then drawn
// at ROWSTART-SECTIONSPACE; a section's count of lines starts at one (zero after such a wrap) before the header is
// counted; a row ends ROWSPACE under its longest section. (All as the stock code does.)
//
#define STAT_COUNTED	{ NumLines++; MaxLines = Max( NumLines, MaxLines ); }
#define STAT_LINE( Ren, Color )	Ren.DrawString( Text, PosX, PosY, Canvas->DebugFont, 0, PF_AlphaTexture, Color )
#define STAT_HEADER( Ren, Header )\
{\
	PosX += SECTIONSPACE;\
	NumLines = 1;\
	if( PosX > Canvas->SizeX )\
	{\
		RowHeight += ROWSPACE + MaxLines*LINEHEIGHT;\
		NumLines = 0;\
		MaxLines = 0;\
		PosX = ROWSTART - SECTIONSPACE;\
	}\
	appSprintf( Text, TEXT("%s"), Header );\
	Ren.DrawString( Text, PosX, RowHeight, Canvas->DebugFont, 0, PF_AlphaTexture, StatWhite );\
	STAT_COUNTED;\
	PosY = RowHeight;\
}

//
// Draws the statistics the engine's flags ask for onto the viewport's canvas, and clears the counters when nothing
// counts frames (FStats::Update). Returns the lines that went through the canvas, for the log.
//
FString FStats::Render( UViewport* Viewport, UEngine* Engine )
{
	guard(FStats::Render);

	if( Engine->Audio && Engine->bShowAudioStats )
		Engine->Audio->PrintStats();

	// (0x64 of the engine is the net statistics' flag in the stock code; the retail Engine.uc calls it bShowAnimStats.)
	UBOOL bShowNet = Engine->bShowAnimStats;

	if( !Engine->bShowFrameRate && !Engine->bShowGameStats && !Engine->bShowHardwareStats && !Engine->bShowMatineeStats
	&&	!bShowNet && !Engine->bShowQuickStats && !Engine->bShowRenderStats && !Engine->bShowXboxMemStats )
		return TEXT("");

	// The display is not part of the frame it shows.
	unclock(Engine->ClientCycles);
	Frame_StatsCycles = GStatsCycles;
	GStatsCycles = 0;
	clock(GStatsCycles);

	// Laid out on the canvas, the viewport's size divided by the UI scale (UnUIScale.h).
	FString		Result, Line;
	UCanvas*	Canvas	= Viewport->Canvas;
	ULevel*		Level	= Viewport->Actor->GetLevel();

	DWORD	Now			= appCycles();
	DWORD	FrameCycles	= Now - Frame_StatsCycles - LastFrameCycles;
	LastFrameCycles		= Now;
	FLOAT	PerFrame	= 1.0f / (FLOAT)(DWORD)Frames;

	/*-----------------------------------------------------------------------------
		Frame rate.
	-----------------------------------------------------------------------------*/

	if( Engine->bShowFrameRate || MinFPS > 0.0f )
	{
		INT		FrameRate = (INT)( 1.0 / ((DOUBLE)FrameCycles * GSecondsPerCycle) );	// (stock: in double precision)
		FLOAT	FrameTime = 1000.0f / (FLOAT)FrameRate;

		// maintain a "window" one second long containing all the frame times during that period
		const FLOAT MaxFrameTime = 1000.0f;

		// add new frame time to end of list
		if( ListEnd == ListStart && FrameTimeSamples[ ListStart ] >= 0.0f )
		{
			// about to spam start of list (list full)
			TotalFrameTime -= FrameTimeSamples[ ListStart ];
			ListCount--;
			ListStart++;
			if( (DWORD)ListStart >= ARRAY_COUNT(FrameTimeSamples) )
				ListStart = 0; // wrap
		}

		FrameTimeSamples[ ListEnd ] = FrameTime;
		TotalFrameTime += FrameTime;
		ListCount++;

		ListEnd++;
		if( (DWORD)ListEnd >= ARRAY_COUNT(FrameTimeSamples) )
			ListEnd = 0; // wrap

		// make sure total frame time is always <= 1 sec
		while( TotalFrameTime > MaxFrameTime && ListCount > 1 )
		{
			TotalFrameTime -= FrameTimeSamples[ ListStart ];
			ListCount--;
			ListStart++;
			if( (DWORD)ListStart >= ARRAY_COUNT(FrameTimeSamples) )
				ListStart = 0; // wrap
		}

		FLOAT ThisTotalFrameTime = Min( MaxFrameTime, TotalFrameTime );
		FLOAT AverageFPS = ((FLOAT)ListCount / ThisTotalFrameTime) * 1000.0f;

		if( AverageFPS < MinLastSec )
			MinLastSec = AverageFPS;
		if( AverageFPS > MaxLastSec )
			MaxLastSec = AverageFPS;

		TotalFrameRate += FrameRate;
		NumFrameSamples++;

		if( Engine->bShowFrameRate )
		{
			INT Width = 0, Height = 0;

			if( FrameRate <= 0 )
			{
				FrameRate = 999;
				Canvas->Color = StatGreen;
			}
			else if( FrameRate < 30 )
				Canvas->Color = StatRed;
			else if( FrameRate < 60 )
				Canvas->Color = StatYellow;
			else
				Canvas->Color = StatGreen;

			Canvas->CurX = 0;
			Canvas->CurY = 0;
			UFont* Font = Canvas->DebugFont;

			Line = FString::Printf( TEXT("%4u FPS  %4.0f AVG"), FrameRate, TotalFrameRate / (FLOAT)NumFrameSamples );
			Canvas->WrappedStrLenf( Font, Width, Height, *Line );
			Canvas->CurX = (Canvas->SizeX - Width - 16) / 2;
			Canvas->CurY = Height;
			Canvas->WrappedPrintf( Font, 0, *Line );
			Result += Line;

			Line = FString::Printf( TEXT("LastSec: %4.0f  Min: %4.0f  Max: %4.0f"), AverageFPS, MinLastSec, MaxLastSec );
			Canvas->WrappedStrLenf( Font, Width, Height, *Line );
			Canvas->CurX = (Canvas->SizeX - Width - 16) / 2;
			Canvas->CurY = Height * 2;
			Canvas->WrappedPrintf( Font, 0, *Line );
			Result += Line;
		}

		if( MinFPS > 0.0f && (FLOAT)NumFrameSamples >= 0.5*MinFPS && MinLastSec < MinFPS )
		{
			Engine->bStatLock = 1;
			Level->GetLevelInfo()->bPlayersOnly = 1;
		}
	}

	Canvas->CurY = 96.0f;

	/*-----------------------------------------------------------------------------
		Quick statistics: where the frame's time went, with the accumulators.
	-----------------------------------------------------------------------------*/

	// (Stock 0x10447e70, compared line by line with its code; see the comments below for what is the stock's own.)
	INT		PosX, PosY = 0, RowHeight, NumLines = 0, MaxLines;
	TCHAR	Text[256];

	if( Engine->bShowQuickStats )
	{
		// Milliseconds per frame of a count of cycles over the frames counted (a double product, as the stock's).
		FLOAT	Mult			= PerFrame * GSecondsPerCycle * 1000.0;
		FLOAT	FrameAvg		= Frame_CyclesA.GetStatsAvg();		// (before this frame is added)
		FLOAT	InvFrameAvg		= 1.0f / FrameAvg;					// (the stock computes it at the frame line)
		FLOAT	Pct				= 0.0f;	// the last line's share of the frame: the FPS line is coloured by it (0: green)

		FDefaultUIRenderer Ren( Canvas->Viewport );

		// set raw stats
		FLOAT	Frame_FPS				= 1.0f / ((DOUBLE)FrameCycles * GSecondsPerCycle);
		DWORD	Game_KarmaCycles		= Karma_DynamicsCycles + Karma_CollisionNearCycles + Karma_CollisionFarCycles;
		DWORD	Render_Cycles			= Engine->ClientCycles;
		DWORD	Game_Cycles				= Engine->GameCycles;
		DWORD	Particle_TotalCycles	= Particle_ForceCycles + Particle_TickCycles;
		DWORD	Render_VisibilityCycles	= Visibility_TraverseCycles + Visibility_SetupCycles + Visibility_UpdateCycles;
		DWORD	Render_OtherCycles		= Projector_RenderCycles + Stencil_RenderCycles + Stencil_SkyCycles
										+ Shadow_SetLightCycles + Shadow_PrerenderCycles + Shadow_UpdateCycles;
		INT		Render_UnknownCycles	= Render_Cycles
										- UI_TotalCycles
										- DecoLayer_RenderCycles
										- Mesh_RenderCycles
										- StaticMesh_RenderCycles
										- BSP_RenderCycles
										- Terrain_RenderCycles
										- Visibility_LightingCycles
										- Particle_DrawCycles
										- Render_OverlayCycles
										- Render_PresentCycles
										- Render_OtherCycles
										- Render_VisibilityCycles;
		INT		Frame_UnknownCycles		= FrameCycles - Render_Cycles - Game_Cycles;
		INT		NumTimers				= FTimerManager::NumTimers();

		// Seconds the statistics have run, and seconds in which a frame took over a tenth of one (hitches).
		while( (DOUBLE)(DWORD)(appCycles() - LastSecondCycles) * GSecondsPerCycle >= 1.0 )
		{
			Frame_SecondsA.AddStat( Frame_SecondsA.GetStatsMax() + 1.0f );
			LastSecondCycles = (DWORD)( (DOUBLE)LastSecondCycles + 1.0 / GSecondsPerCycle );
		}
		if( Frame_FPS < 10.0f && (DOUBLE)(DWORD)(Now - LastHitchCycles) * GSecondsPerCycle > 1.0 )
		{
			Frame_HitchesA.AddStat( Frame_HitchesA.GetStatsMax() + 1.0f );
			LastHitchCycles = Now;
		}

		PosX		= ROWSTART - SECTIONSPACE;
		RowHeight	= 104;
		MaxLines	= 0;

		// The colour of a line: by its share of the frame, or by its budget.
		#define QUICK_SHARE			(!(Pct < 20.0f) ? StatRed : Pct < 25.0f ? StatGreen : StatYellow)
		#define QUICK_BUDGET( b )	(!(Val < (DOUBLE)(b) * 1.5) ? StatRed : Val < (b) ? StatGreen : StatYellow)

		// The lines in the stock order (the timers line and the render's unknown or free time come between the lists):
		// label, milliseconds of the frame, accumulator, colour.
		#define QUICK_LINES_GAME( L )\
			L( "frame",				(FLOAT)FrameCycles * Mult,							Frame_CyclesA,				QUICK_BUDGET(FrameBudget) )\
			L( "  unknown",			(FLOAT)Frame_UnknownCycles * Mult,					Frame_UnknownCyclesA,		QUICK_BUDGET(UnknownBudget) )\
			L( "  game",			(FLOAT)Game_Cycles * Mult,							Game_CyclesA,				QUICK_BUDGET(GameBudget) )\
			L( "    actortick",		(FLOAT)(DWORD)Level->ActorTickCycles * Mult,		Game_ActorTickCyclesA,		QUICK_SHARE )\
			L( "      animation",	(FLOAT)(DWORD)Level->AnimTickCycles * Mult,			Game_AnimationCyclesA,		QUICK_SHARE )\
			L( "      karma",		(FLOAT)Game_KarmaCycles * Mult,						Game_KarmaCyclesA,			QUICK_SHARE )\
			L( "      scripttick",	(FLOAT)(DWORD)Level->ScriptTickCycles * Mult,		Game_ScriptTickCyclesA,		QUICK_SHARE )\
			L( "        cscript",	(FLOAT)(DWORD)Level->PCNPCScriptCycles * Mult,		Game_CScriptCyclesA,		QUICK_SHARE )\
			L( "      script",		(FLOAT)(DWORD)GScriptCycles * Mult,					Game_ScriptCyclesA,			QUICK_SHARE )\
			L( "    move",			(FLOAT)(DWORD)Level->MoveCycles * Mult,				Game_MoveCyclesA,			QUICK_SHARE )\
			L( "    path",			(FLOAT)(DWORD)Level->FindPathCycles * Mult,			Game_PathCyclesA,			QUICK_SHARE )\
			L( "    hear",			(FLOAT)(DWORD)Level->HearCycles * Mult,				Game_HearCyclesA,			QUICK_SHARE )\
			L( "    see",			(FLOAT)(DWORD)Level->SeeCycles * Mult,				Game_SeeCyclesA,			QUICK_SHARE )\
			L( "    physics",		(FLOAT)(DWORD)Level->PhysicsCycles * Mult,			Game_PhysicsCyclesA,		QUICK_SHARE )\
			L( "    trace",			(FLOAT)(DWORD)Level->TraceCycles[0] * Mult,			Game_TraceCyclesA,			QUICK_SHARE )\
			L( "      terrain",		(FLOAT)(DWORD)Level->TraceCycles[1] * Mult,			Game_TraceTerrainCyclesA,	QUICK_SHARE )\
			L( "      level",		(FLOAT)(DWORD)Level->TraceCycles[2] * Mult,			Game_TraceLevelCyclesA,		QUICK_SHARE )\
			L( "      actor",		(FLOAT)(DWORD)Level->TraceCycles[3] * Mult,			Game_TraceActorCyclesA,		QUICK_SHARE )\
			L( "    timer",			(FLOAT)(DWORD)FTimerManager::FTimerCycles * Mult,	Game_TimerCyclesA,			QUICK_SHARE )
		#define QUICK_LINES_RENDER( L )\
			L( "    particle tick",	(FLOAT)Particle_TotalCycles * Mult,					Particle_TotalCyclesA,		QUICK_SHARE )\
			L( "  render",			(FLOAT)Render_Cycles * Mult,						Render_CyclesA,				QUICK_BUDGET(RenderBudget) )\
			L( "    golem",			(FLOAT)Mesh_RenderCycles * Mult,					Mesh_RenderCyclesA,			QUICK_SHARE )\
			L( "    visibility",	(FLOAT)Render_VisibilityCycles * Mult,				Render_VisibilityCyclesA,	QUICK_SHARE )\
			L( "    lighting",		(FLOAT)Visibility_LightingCycles * Mult,			Visibility_LightingCyclesA,	QUICK_SHARE )\
			L( "    bsp",			(FLOAT)BSP_RenderCycles * Mult,						BSP_RenderCyclesA,			QUICK_SHARE )\
			L( "    staticmesh",	(FLOAT)StaticMesh_RenderCycles * Mult,				StaticMesh_RenderCyclesA,	QUICK_SHARE )\
			L( "    terrain",		(FLOAT)Terrain_RenderCycles * Mult,					Terrain_RenderCyclesA,		QUICK_SHARE )\
			L( "    decolayer",		(FLOAT)DecoLayer_RenderCycles * Mult,				DecoLayer_RenderCyclesA,	QUICK_SHARE )\
			L( "    particle",		(FLOAT)Particle_DrawCycles * Mult,					Particle_DrawCyclesA,		QUICK_SHARE )\
			L( "    other",			(FLOAT)Render_OtherCycles * Mult,					Render_OtherCyclesA,		QUICK_SHARE )\
			L( "    overlay",		(FLOAT)Render_OverlayCycles * Mult,					Render_OverlayCyclesA,		QUICK_SHARE )\
			L( "    ui",			(FLOAT)UI_TotalCycles * Mult,						UI_TotalCyclesA,			QUICK_BUDGET(UIBudget) )
		#define QUICK_LINES_REST( L )\
			L( "    present",		(FLOAT)Render_PresentCycles * Mult,					Render_PresentCyclesA,		QUICK_BUDGET(PresentBudget) )\
			L( "stats",				(FLOAT)Frame_StatsCycles * Mult,					Frame_StatsCyclesA,			QUICK_SHARE )\
			L( "temp1",				(FLOAT)(DWORD)Level->Temp1Cycles * Mult,			Frame_Temp1CyclesA,			QUICK_SHARE )\
			L( "temp2",				(FLOAT)(DWORD)Level->Temp2Cycles * Mult,			Frame_Temp2CyclesA,			QUICK_SHARE )\
			L( "temp3",				(FLOAT)(DWORD)Level->Temp3Cycles * Mult,			Frame_Temp3CyclesA,			QUICK_SHARE )

		// The stock code has three copies of the lines: STAT QUIET (bStatQuiet) adds to the accumulators and draws
		// only the header and the FPS line (that one not counted); a locked display (bStatLock) draws what the
		// accumulators hold; else they are added to and drawn. A drawn line: the share of the frame of its average,
		// the smallest, largest and average since the accumulators were cleared, and this frame's.
		if( bStatQuiet )
		{
			STAT_HEADER( Ren, TEXT("           Min    Max    Avg    Cur") );
			PosY += LINEHEIGHT;
			FLOAT Avg		= Frame_FPSA.AddStat( Frame_FPS );
			FLOAT Top		= Frame_FPSA.GetStatsMax();
			FLOAT Bottom	= Frame_FPSA.GetStatsMin();
			appSprintf( Text, TEXT("        %6.1f %6.1f %6.1f %6.1f %s"), Bottom, Top, Avg, Frame_FPS, TEXT("FPS") );
			STAT_LINE( Ren, QUICK_SHARE );

			#define QUICK_ADD( label, val, acc, color )		acc.AddStat( val );
			QUICK_LINES_GAME( QUICK_ADD )
			QUICK_LINES_RENDER( QUICK_ADD )
			if( Render_UnknownCycles > 0 )
				Render_UnknownCyclesA.AddStat( (FLOAT)Render_UnknownCycles * Mult );
			QUICK_LINES_REST( QUICK_ADD )
			#undef QUICK_ADD
		}
		else
		{
			UBOOL Locked = Engine->bStatLock;
			STAT_HEADER( Ren, Locked ? TEXT("(LOCKED!)  Min    Max    Avg    Cur") : TEXT("           Min    Max    Avg    Cur") );
			{
				PosY += LINEHEIGHT;
				FLOAT Avg		= Locked ? Frame_FPSA.GetStatsAvgSafe() : Frame_FPSA.AddStat( Frame_FPS );
				FLOAT Top		= Frame_FPSA.GetStatsMax();
				FLOAT Bottom	= Frame_FPSA.GetStatsMin();
				appSprintf( Text, TEXT("        %6.1f %6.1f %6.1f %6.1f %s"), Bottom, Top, Avg, Frame_FPS, TEXT("FPS") );
				STAT_LINE( Ren, QUICK_SHARE );
				STAT_COUNTED;
			}

			#define QUICK_DRAW( label, val, acc, color )\
			{\
				PosY += LINEHEIGHT;\
				FLOAT Val		= (val);\
				FLOAT Avg		= Locked ? acc.GetStatsAvgSafe() : acc.AddStat( Val );\
				Pct				= InvFrameAvg * Avg * 100.0f;\
				FLOAT Top		= Locked ? acc.GetStatsMaxSafe() : acc.GetStatsMax();\
				FLOAT Bottom	= Locked ? acc.GetStatsMinSafe() : acc.GetStatsMin();\
				appSprintf( Text, TEXT("%6.1f%% %6.1f %6.1f %6.1f %6.1f %s"), Pct, Bottom, Top, Avg, Val, TEXT(label) );\
				STAT_LINE( Ren, color );\
				STAT_COUNTED;\
			}
			QUICK_LINES_GAME( QUICK_DRAW )
			PosY += LINEHEIGHT;
			appSprintf( Text, TEXT("%35u %s"), (DWORD)((FLOAT)NumTimers * PerFrame), TEXT("    timers") );
			STAT_LINE( Ren, StatGreen );
			STAT_COUNTED;
			QUICK_LINES_RENDER( QUICK_DRAW )
			// (More counted under render than render took: the display calls the difference free, against a budget of 0.)
			if( Render_UnknownCycles < 0 )
				QUICK_DRAW( "    free",		(FLOAT)(-Render_UnknownCycles) * Mult,		Render_UnknownCyclesA,		QUICK_BUDGET(0.0f) )
			else
				QUICK_DRAW( "    unknown",	(FLOAT)Render_UnknownCycles * Mult,			Render_UnknownCyclesA,		QUICK_BUDGET(RenderUnknownBudget) )
			QUICK_LINES_REST( QUICK_DRAW )
			#undef QUICK_DRAW

			// (Not counted in the lines.)
			PosY += LINEHEIGHT;
			appSprintf( Text, TEXT("Hitches %4u Seconds %4u"), (DWORD)Frame_HitchesA.GetStatsMax(), (DWORD)Frame_SecondsA.GetStatsMax() );
			STAT_LINE( Ren, StatGreen );
		}
		#undef QUICK_LINES_GAME
		#undef QUICK_LINES_RENDER
		#undef QUICK_LINES_REST
		#undef QUICK_SHARE
		#undef QUICK_BUDGET

		RowHeight += ROWSPACE + MaxLines*LINEHEIGHT;
		Canvas->CurY = RowHeight;
		Ren.Release();
	}

	/*-----------------------------------------------------------------------------
		Render statistics: the counters of the renderers, in columns.
	-----------------------------------------------------------------------------*/

	if( Engine->bShowRenderStats )
	{
		DWORD	Particle_TotalCycles	= Particle_TickCycles + Particle_DrawCycles;
		DWORD	Shadow_TotalCycles		= Shadow_SetLightCycles + Shadow_PrerenderCycles + Shadow_UpdateCycles;

		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Render:") );

		FLOAT	Mult = PerFrame * GSecondsPerCycle * 1000.0;	// (a double product, as the stock's)
		PosX		= ROWSTART - SECTIONSPACE;
		RowHeight	= 104;
		MaxLines	= 0;

		// A count per frame counted: the largest, the average and this frame's (green). A time in milliseconds: the
		// largest, the average and this frame's (red over 5 ms, yellow over 1; the stock code computes the time
		// again for the text and the colour). A size in kilobytes per frame counted (green).
		#define COUNT( label, counter, acc )\
		{\
			PosY += LINEHEIGHT;\
			DWORD Cur = (DWORD)((FLOAT)(counter) * PerFrame);\
			FLOAT Avg = acc.AddStat( (FLOAT)(INT)Cur );\
			FLOAT Top = acc.GetStatsMax();\
			appSprintf( Text, TEXT("%4u %4u %4u %s"), (DWORD)Top, (DWORD)Avg, (DWORD)((FLOAT)(counter) * PerFrame), TEXT(label) );\
			STAT_LINE( Ren, StatGreen );\
			STAT_COUNTED;\
		}
		#define TIME( label, counter, acc )\
		{\
			PosY += LINEHEIGHT;\
			FLOAT Avg = acc.AddStat( (FLOAT)(counter) * Mult );\
			FLOAT Top = acc.GetStatsMax();\
			appSprintf( Text, TEXT("%*.1f %*.1f %*.1f %s"), 4, Top, 4, Avg, 4, (FLOAT)(counter) * Mult, TEXT(label) );\
			STAT_LINE( Ren, (FLOAT)(counter) * Mult > 5.0f ? StatRed : (FLOAT)(counter) * Mult > 1.0f ? StatYellow : StatGreen );\
			STAT_COUNTED;\
		}
		#define KBYTES( label, bytes )\
		{\
			PosY += LINEHEIGHT;\
			appSprintf( Text, TEXT("%14u %s KB"), (DWORD)((FLOAT)((bytes) >> 10) * PerFrame), TEXT(label) );\
			STAT_LINE( Ren, StatGreen );\
			STAT_COUNTED;\
		}
		{
			FDefaultUIRenderer Ren( Canvas->Viewport );

			STAT_HEADER( Ren, TEXT("=Visibility======") );
			KBYTES( "scratch",			Visibility_ScratchBytes );
			TIME ( "setup",				Visibility_SetupCycles,			Visibility_SetupCyclesA );
			PosY += LINEHEIGHT;
			appSprintf( Text, TEXT("%9u(%3u) %s"), (DWORD)((FLOAT)Visibility_MaskRejects * PerFrame), (DWORD)((FLOAT)Visibility_MaskTests * PerFrame), TEXT("mask rejects") );
			STAT_LINE( Ren, StatGreen );
			STAT_COUNTED;
			PosY += LINEHEIGHT;
			appSprintf( Text, TEXT("%9u(%3u) %s"), (DWORD)((FLOAT)Visibility_BoxRejects * PerFrame), (DWORD)((FLOAT)Visibility_BoxTests * PerFrame), TEXT("box rejects") );
			STAT_LINE( Ren, StatGreen );
			STAT_COUNTED;
			TIME ( "traverse",			Visibility_TraverseCycles,		Visibility_TraverseCyclesA );

			STAT_HEADER( Ren, TEXT("=BSP=============") );
			COUNT( "surfaces",			BSP_Surfaces,					BSP_SurfacesA );
			COUNT( "nodes",				BSP_Nodes,						BSP_NodesA );
			COUNT( "sections",			BSP_Sections,					BSP_SectionsA );
			COUNT( "triangles",			BSP_Triangles,					BSP_TrianglesA );
			TIME ( "lighting",			BSP_LightingCycles,				BSP_LightingCyclesA );
			TIME ( "dynamic lighting",	BSP_DynamicLightingCycles,		BSP_DynamicLightingCyclesA );
			COUNT( "dynamic lights",	BSP_DynamicLights,				BSP_DynamicLightsA );
			TIME ( "render",			BSP_RenderCycles,				BSP_RenderCyclesA );

			STAT_HEADER( Ren, TEXT("=LightMap========") );
			COUNT( "creations",			LightMap_Creations,				LightMap_CreationsA );
			COUNT( "updates",			LightMap_Updates,				LightMap_UpdatesA );
			KBYTES( "cache",			LightMap_CacheBytes );
			KBYTES( "vidmem",			LightMap_VidMemBytes );

			STAT_HEADER( Ren, TEXT("=StaticMesh======") );
			COUNT( "sections",			StaticMesh_Sections,			StaticMesh_SectionsA );
			COUNT( "triangles",			StaticMesh_Triangles,			StaticMesh_TrianglesA );
			COUNT( "sorted sects",		StaticMesh_SortedSections,		StaticMesh_SortedSectionsA );
			COUNT( "sorted tris",		StaticMesh_SortedTriangles,		StaticMesh_SortedTrianglesA );
			TIME ( "sort",				StaticMesh_SortCycles,			StaticMesh_SortCyclesA );
			TIME ( "render",			StaticMesh_RenderCycles,		StaticMesh_RenderCyclesA );

			STAT_HEADER( Ren, TEXT("=Terrain=========") );
			COUNT( "sectors",			Terrain_Sectors,				Terrain_SectorsA );
			COUNT( "triangles",			Terrain_Triangles,				Terrain_TrianglesA );
			TIME ( "render",			Terrain_RenderCycles,			Terrain_RenderCyclesA );

			STAT_HEADER( Ren, TEXT("=Projectors======") );
			COUNT( "projectors",		Projector_Projectors,			Projector_ProjectorsA );
			COUNT( "triangles",			Projector_Triangles,			Projector_TrianglesA );
			TIME ( "render",			Projector_RenderCycles,			Projector_RenderCyclesA );

			STAT_HEADER( Ren, TEXT("=Stencil=========") );
			COUNT( "surfaces",			Stencil_Surfaces,				Stencil_SurfacesA );
			COUNT( "nodes",				Stencil_Nodes,					Stencil_NodesA );
			TIME ( "sky",				Stencil_SkyCycles,				Stencil_SkyCyclesA );
			TIME ( "render",			Stencil_RenderCycles,			Stencil_RenderCyclesA );
			COUNT( "triangles",			Stencil_Triangles,				Stencil_TrianglesA );

			STAT_HEADER( Ren, TEXT("=DecoLayer=======") );
			COUNT( "triangles",			DecoLayer_Triangles,			DecoLayer_TrianglesA );
			COUNT( "decorations",		DecoLayer_Decorations,			DecoLayer_DecorationsA );
			TIME ( "render",			DecoLayer_RenderCycles,			DecoLayer_RenderCyclesA );

			STAT_HEADER( Ren, TEXT("=Mesh============") );
			COUNT( "triangles",			Mesh_Triangles,					Mesh_TrianglesA );
			COUNT( "wedges",			Mesh_Wedges,					Mesh_WedgesA );
			COUNT( "sections",			Mesh_Sections,					Mesh_SectionsA );
			TIME ( "Skn",				Mesh_SkinCycles,				Mesh_SkinCyclesA );
			TIME ( "Res",				Mesh_ResultCycles,				Mesh_ResultCyclesA );
			TIME ( "LOD",				Mesh_LODCycles,					Mesh_LODCyclesA );
			TIME ( "mounting",			Mesh_MountingCycles,			Mesh_MountingCyclesA );
			TIME ( "Ib",				Mesh_IbCycles,					Mesh_IbCyclesA );
			TIME ( "Fr",				Mesh_FrCycles,					Mesh_FrCyclesA );
			TIME ( "render",			Mesh_RenderCycles,				Mesh_RenderCyclesA );

			STAT_HEADER( Ren, TEXT("=UI==============") );
			COUNT( "triangles",			UI_Triangles,					UI_TrianglesA );
			COUNT( "flushes",			UI_NumFlushes,					UI_NumFlushesA );
			COUNT( "chunks",			UI_Chunks,						UI_ChunksA );
			TIME ( "quad",				UI_DrawQuadCycles,				UI_DrawQuadCyclesA );
			TIME ( "tile",				UI_DrawTileCycles,				UI_DrawTileCyclesA );
			TIME ( "string",			UI_DrawStringCycles,			UI_DrawStringCyclesA );
			TIME ( "render",			UI_RenderCycles,				UI_RenderCyclesA );
			TIME ( "total",				UI_TotalCycles,					UI_TotalCyclesA );

			STAT_HEADER( Ren, TEXT("=Particle========") );
			COUNT( "particles",			Particle_NumParticles,			Particle_NumParticlesA );
			COUNT( "forces",			Particle_NumForces,				Particle_NumForcesA );
			COUNT( "flushes",			Particle_Flushes,				Particle_FlushesA );
			COUNT( "projectors",		Particle_Projectors,			Particle_ProjectorsA );
			TIME ( "draw",				Particle_DrawCycles,			Particle_DrawCyclesA );
			TIME ( "force",				Particle_ForceCycles,			Particle_ForceCyclesA );
			TIME ( "tick",				Particle_TickCycles,			Particle_TickCyclesA );
			TIME ( "total",				Particle_TotalCycles,			Particle_TotalCyclesA );

			STAT_HEADER( Ren, TEXT("=Shadows=========") );
			COUNT( "static",			Shadow_Static,					Shadow_StaticA );
			COUNT( "dynamic",			Shadow_Dynamic,					Shadow_DynamicA );
			COUNT( "other",				(INT)(Shadow_Projectors - Shadow_Dynamic - Shadow_Static), Shadow_OtherA );	// (signed in the stock)
			TIME ( "update",			Shadow_UpdateCycles,			Shadow_UpdateCyclesA );
			TIME ( "setlight",			Shadow_SetLightCycles,			Shadow_SetLightCyclesA );
			TIME ( "prerender",			Shadow_PrerenderCycles,			Shadow_PrerenderCyclesA );
			TIME ( "(render)",			Shadow_RenderCycles,			Shadow_RenderCyclesA );
			TIME ( "(attach)",			Shadow_AttachCycles,			Shadow_AttachCyclesA );
			TIME ( "(setup)",			Shadow_SetupCycles,				Shadow_SetupCyclesA );
			TIME ( "(filter)",			Shadow_FilterCycles,			Shadow_FilterCyclesA );
			TIME ( "(create)",			Shadow_CreateCycles,			Shadow_CreateCyclesA );
			TIME ( "total",				Shadow_TotalCycles,				Shadow_TotalCyclesA );

			Ren.Release();
		}

		// The frame as a whole, in the next column (with a renderer of its own in the stock code). A time of this
		// column is computed once (the stock keeps it for the colour); the engine's and the level's counters are
		// signed here, the stock's own counters not.
		{
			DWORD	StatsCycles		= Frame_StatsCycles;
			FDefaultUIRenderer Ren( Canvas->Viewport );

			FLOAT	Frame_FPS		= 1.0 / ((DOUBLE)FrameCycles * GSecondsPerCycle);
			INT		Render_Cycles	= Engine->ClientCycles;
			INT		Game_Cycles		= Engine->GameCycles;
			INT		NumTimers		= FTimerManager::NumTimers();
			INT		UnknownCycles	= FrameCycles - Game_Cycles - Render_Cycles;

			#define MAIN_TIME( label, val, acc )\
			{\
				PosY += LINEHEIGHT;\
				FLOAT Val = (val);\
				FLOAT Avg = acc.AddStat( Val );\
				FLOAT Top = acc.GetStatsMax();\
				appSprintf( Text, TEXT("%*.1f %*.1f %*.1f %s"), 4, Top, 4, Avg, 4, Val, TEXT(label) );\
				STAT_LINE( Ren, Val > 5.0f ? StatRed : Val > 1.0f ? StatYellow : StatGreen );\
				STAT_COUNTED;\
			}
			STAT_HEADER( Ren, TEXT("=MAIN===========") );
			MAIN_TIME( "STATS",			(FLOAT)StatsCycles * Mult,					Main_StatsCyclesA );
			MAIN_TIME( "frame",			(FLOAT)FrameCycles * Mult,					Frame_CyclesA );
			MAIN_TIME( "render",		(FLOAT)Render_Cycles * Mult,				Render_CyclesA );
			MAIN_TIME( "game",			(FLOAT)Game_Cycles * Mult,					Game_CyclesA );
			MAIN_TIME( "trace",			(FLOAT)Level->TraceCycles[0] * Mult,		Game_TraceCyclesA );
			MAIN_TIME( " terrain",		(FLOAT)Level->TraceCycles[1] * Mult,		Game_TraceTerrainCyclesA );
			MAIN_TIME( " level",		(FLOAT)Level->TraceCycles[2] * Mult,		Game_TraceLevelCyclesA );
			MAIN_TIME( " actor",		(FLOAT)Level->TraceCycles[3] * Mult,		Game_TraceActorCyclesA );
			MAIN_TIME( "timer",			(FLOAT)FTimerManager::FTimerCycles * Mult,	Game_TimerCyclesA );
			PosY += LINEHEIGHT;
			appSprintf( Text, TEXT("%4u %s"), NumTimers, TEXT("timers") );
			STAT_LINE( Ren, StatGreen );
			STAT_COUNTED;
			MAIN_TIME( "unknown",		(FLOAT)UnknownCycles * Mult,				Main_UnknownCyclesA );
			#undef MAIN_TIME

			// The frame rate, per frame counted (the last line: not counted).
			PosY += LINEHEIGHT;
			DWORD Cur = (DWORD)(Frame_FPS * PerFrame);
			FLOAT Avg = Frame_FPSA.AddStat( (FLOAT)(INT)Cur );
			FLOAT Top = Frame_FPSA.GetStatsMax();
			appSprintf( Text, TEXT("%4u %4u %4u %s"), (DWORD)Top, (DWORD)Avg, Cur, TEXT("FPS") );
			STAT_LINE( Ren, StatGreen );

			RowHeight += ROWSPACE + MaxLines*LINEHEIGHT;
			Canvas->CurY = RowHeight;
			Ren.Release();
		}
		#undef COUNT
		#undef TIME
		#undef KBYTES
	}

	/*-----------------------------------------------------------------------------
		Game, net, hardware and Matinee statistics: lines through the canvas.
	-----------------------------------------------------------------------------*/

	Canvas->CurY += 8.0f;
	if( Engine->bShowGameStats )
	{
		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Game:") );

		// (Yellow when collision with static meshes takes a quarter of the frame.)
		Result += DrawStat( Canvas, (FLOAT)StaticMesh_CollisionCycles / (FLOAT)FrameCycles < 0.25f ? StatGreen : StatYellow, 16,
			TEXT("Collision: %2.1f staticmesh"),
			(DOUBLE)StaticMesh_CollisionCycles * (DOUBLE)PerFrame * GSecondsPerCycle * 1000.0 );

		// The level's own counters, a line each.
		FString LevelStats = Level->GetStats( Mode, PerFrame );
		Result += LevelStats;
		while( LevelStats.InStr(TEXT("\n")) != -1 )
		{
			FString Left = LevelStats.Left( LevelStats.InStr(TEXT("\n")) );
			DrawStat( Canvas, StatGreen, 16, *Left );
			LevelStats = LevelStats.Mid( Left.Len()+1 );
		}

		Result += DrawStat( Canvas, StatGreen, 16, TEXT("Karma Collision: (Far) %2.1f (Near) %2.1f, Karma Dynamics %2.1f"),
			(DOUBLE)Karma_CollisionFarCycles  * (DOUBLE)PerFrame * GSecondsPerCycle * 1000.0,
			(DOUBLE)Karma_CollisionNearCycles * (DOUBLE)PerFrame * GSecondsPerCycle * 1000.0,
			(DOUBLE)Karma_DynamicsCycles      * (DOUBLE)PerFrame * GSecondsPerCycle * 1000.0 );
	}

	Canvas->CurY += 8.0f;
	if( bShowNet )
	{
		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Net:") );
		UNetConnection* Conn;
		if( Level->NetDriver && (Conn=Level->NetDriver->ServerConnection)!=NULL )
		{
			INT ChCount=0;
			for( INT i=0; i<UNetConnection::MAX_CHANNELS; i++ )
				ChCount += (Conn->Channels[i]!=NULL);
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("  % 4i Ping"),					(INT)(Conn->BestLag*1000.0f) );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("  % 4i Channels"),				ChCount );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("  % 4i    % 4i Unordered/Sec"),	(INT)Conn->InOrder, (INT)Conn->OutOrder );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT(" % 4i%%   % 4i%% Packet Loss"),	(INT)Conn->InLoss, (INT)Conn->OutLoss );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i  % 6i Packets/Sec"),		(INT)Conn->InPackets, (INT)Conn->OutPackets );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i  % 6i Bunches/Sec"),		(INT)Conn->InBunches, (INT)Conn->OutBunches );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i%s % 6i%s Bytes/Sec"),
				(INT)Conn->InRate,  !(Conn->InRate *0.95<=Conn->CurrentNetSpeed) ? TEXT("*") : TEXT(" "),	// (0.95: a double in the stock)
				(INT)Conn->OutRate, !(Conn->OutRate*0.95<=Conn->CurrentNetSpeed) ? TEXT("*") : TEXT(" ") );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i  % 6i %sSpeed"),
				(INT)Conn->CurrentNetSpeed, (INT)Conn->CurrentNetSpeed,
				(Level->NetDriver && Level->NetDriver->ServerConnection->URL.HasOption(TEXT("LAN"))) ? TEXT("Lan") : TEXT("Net") );	// (stock: "Lan")
		}
	}

	Canvas->CurY += 8.0f;
	if( Engine->bShowHardwareStats )
	{
		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Hardware:") );

		// The render device's lines, indented.
		Canvas->OrgX = 32.0f;
		Canvas->ClipX = Canvas->SizeX - 32;
		FString DeviceStats = Viewport->RenDev->GetStats( Mode, PerFrame );
		Result += DeviceStats;
		while( DeviceStats.InStr(TEXT("\n")) != -1 )
		{
			FString Left = DeviceStats.Left( DeviceStats.InStr(TEXT("\n")) );
			DrawStat( Canvas, StatGreen, 16, *Left );
			DeviceStats = DeviceStats.Mid( Left.Len()+1 );
		}
		Canvas->OrgX = 0.0f;
		Canvas->ClipX = Canvas->SizeX;

		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Loki memory:") );
		FString LokiStats = Loki::SmallObject::GetStats();
		Canvas->OrgX = 32.0f;
		Canvas->ClipX = Canvas->SizeX - 32;
		DrawStat( Canvas, StatGreen, 16, *LokiStats );
		Canvas->OrgX = 0.0f;
		Canvas->ClipX = Canvas->SizeX;
	}

	Canvas->CurY += 8.0f;
	if( Engine->bShowMatineeStats )
	{
		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Matinee:") );
		Canvas->OrgX = 32.0f;
		Canvas->ClipX = Canvas->SizeX - 32;

		Result += DrawStat( Canvas, StatGreen, 16, TEXT("Scenes: %d\n"), RETAIL_MATINEE_RUNNING_SCENES );

		INT SceneCount = 0;
		for( INT i=0; i<Level->Actors.Num(); i++ )
		{
			ASceneManager* SM = Cast<ASceneManager>( Level->Actors(i) );
			if( SM && SM->bIsRunning )
			{
				Result += DrawStat( Canvas, StatGreen, 0, TEXT(" \n") );
				SceneCount++;
				Result += DrawStat( Canvas, StatRed, 24, TEXT("SCENE #%d  NAME: %s\n"), SceneCount, *SM->Tag );	// (red in the stock)
				Result += DrawStat( Canvas, StatGreen, 24, TEXT("Complete : %2.1f%%%%, %2.1f tick\n"),
					(DOUBLE)(SM->PctSceneComplete * 100.0f),
					(DOUBLE)Matinee_TickCycles * (DOUBLE)PerFrame * GSecondsPerCycle * 1000.0 );
				Result += DrawStat( Canvas, StatGreen, 0, TEXT(" \n") );
				Result += DrawStat( Canvas, StatGreen, 24, TEXT("SUBACTIONS\n") );
				for( INT s=0; s<SM->SubActions.Num(); s++ )
				{
					UMatSubAction* SubAction = SM->SubActions(s);
					// (Stock: running yellow, expired grey, else green.)
					FColor Color = SubAction->Status==SASTATUS_Running ? StatYellow : SubAction->Status==SASTATUS_Expired ? StatGrey : StatGreen;
					Result += DrawStat( Canvas, Color, 32, *SubAction->GetStatString() );
				}
			}
		}

		Canvas->OrgX = 0.0f;
		Canvas->ClipX = Canvas->SizeX;
	}

	// Nobody counts frames: the counters are this frame's alone and start again.
	if( Mode == 0 )
		Reset();

	Level->TraceCycles[0] = 0;
	Level->TraceCycles[1] = 0;
	Level->TraceCycles[2] = 0;
	Level->TraceCycles[3] = 0;
	FTimerManager::FTimerCycles = 0;
	Level->ClearStats();

	unclock(GStatsCycles);
	clock(Engine->ClientCycles);

	return Result;
	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
