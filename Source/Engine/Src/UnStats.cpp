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
	from reading the code around them, with the lines as macros. What each
	line computes and prints follows the stock code; the instructions are not
	compared one by one.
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

// Budgets (milliseconds of a frame) the quick statistics colour their lines by.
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

// The columns of the statistics that are drawn with the UI's renderer.
struct FStatColumns
{
	FDefaultUIRenderer&	Ren;
	UCanvas*			Canvas;
	INT					PosX, PosY;		// current text position.
	INT					RowHeight;		// current section (Y) start position.
	INT					NumLines;		// sectional line counter.
	INT					MaxLines;		// maximum number of lines in total section.

	FStatColumns( FDefaultUIRenderer& InRen, UCanvas* InCanvas, INT InPosX, INT InRowHeight, INT InMaxLines )
	:	Ren(InRen), Canvas(InCanvas), PosX(InPosX), PosY(InRowHeight), RowHeight(InRowHeight), NumLines(0), MaxLines(InMaxLines)
	{}

	// The next section: beside the last one, or under the row when the viewport has no room beside it.
	void Header( const TCHAR* Text )
	{
		PosX += SECTIONSPACE;
		if( PosX > Canvas->Viewport->SizeX )
		{
			RowHeight += MaxLines*LINEHEIGHT + ROWSPACE;
			MaxLines = 0;
			PosX = ROWSTART - SECTIONSPACE;
		}
		NumLines = 0;
		PosY = RowHeight;
		Line( Text, StatWhite, 0 );
	}
	void Line( const TCHAR* Text, FColor Color, UBOOL bNewLine=1 )
	{
		if( bNewLine )
			PosY += LINEHEIGHT;
		Ren.DrawString( Text, PosX, PosY, Canvas->DebugFont, 0, PF_AlphaTexture, Color );
		NumLines++;
		MaxLines = Max( NumLines, MaxLines );
	}
	// A count: the largest, the average and this frame's.
	void Count( const TCHAR* Label, FLOAT Val, FStatAccumulator& Acc )
	{
		DWORD Cur = (DWORD)Val;
		FLOAT Avg = Acc.AddStat( Cur );
		FLOAT Top = Acc.GetStatsMax();
		TCHAR Text[256];
		appSprintf( Text, TEXT("%4u %4u %4u %s"), (DWORD)Top, (DWORD)Avg, Cur, Label );
		Line( Text, StatGreen );
	}
	// A time in milliseconds: the largest, the average and this frame's. Red over 5 ms, yellow over 1.
	void Time( const TCHAR* Label, FLOAT Val, FStatAccumulator& Acc )
	{
		FLOAT Avg = Acc.AddStat( Val );
		FLOAT Top = Acc.GetStatsMax();
		TCHAR Text[256];
		appSprintf( Text, TEXT("%*.1f %*.1f %*.1f %s"), 4, Top, 4, Avg, 4, Val, Label );
		Line( Text, Val>5.0f ? StatRed : Val>1.0f ? StatYellow : StatGreen );
	}
	// A size in kilobytes.
	void KBytes( const TCHAR* Label, DWORD KB )
	{
		TCHAR Text[256];
		appSprintf( Text, TEXT("%14u %s KB"), KB, Label );
		Line( Text, StatGreen );
	}
};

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
		INT		FrameRate = (INT)( 1.0f / ((FLOAT)FrameCycles * GSecondsPerCycle) );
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
			Canvas->CurX = (Viewport->SizeX - Width - 16) / 2;
			Canvas->CurY = Height;
			Canvas->WrappedPrintf( Font, 0, *Line );
			Result += Line;

			Line = FString::Printf( TEXT("LastSec: %4.0f  Min: %4.0f  Max: %4.0f"), AverageFPS, MinLastSec, MaxLastSec );
			Canvas->WrappedStrLenf( Font, Width, Height, *Line );
			Canvas->CurX = (Viewport->SizeX - Width - 16) / 2;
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

	if( Engine->bShowQuickStats )
	{
		// Milliseconds per frame of a count of cycles over the frames counted.
		FLOAT	Mult			= PerFrame * (FLOAT)GSecondsPerCycle * 1000.0f;
		FLOAT	FrameAvg		= Frame_CyclesA.GetStatsAvg();		// (before this frame is added)
		FLOAT	InvFrameAvg		= 1.0f / FrameAvg;

		FDefaultUIRenderer Ren( Canvas->Viewport );

		// set raw stats
		FLOAT	Frame_FPS				= 1.0f / ((FLOAT)FrameCycles * (FLOAT)GSecondsPerCycle);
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

		FStatColumns Col( Ren, Canvas, ROWSTART - SECTIONSPACE, 104, 0 );
		UBOOL	bDraw	= !bStatQuiet;
		UBOOL	bAccum	= bStatQuiet || !Engine->bStatLock;	// accumulate stats unless locked
		TCHAR	Text[256];

		// A line of the quick statistics: the share of the frame, the smallest, largest and average since the
		// accumulators were cleared, and this frame's. Coloured by its budget, or without one by its share.
		#define QUICK_STAT( label, cycles, acc, budget )\
		{\
			FLOAT Val = (FLOAT)(cycles) * Mult;\
			FLOAT Avg = bAccum ? acc.AddStat( Val ) : acc.GetStatsAvg();\
			if( bDraw )\
			{\
				FLOAT Pct = InvFrameAvg * Avg * 100.0f;\
				appSprintf( Text, TEXT("%6.1f%% %6.1f %6.1f %6.1f %6.1f %s"), Pct, acc.GetStatsMin(), acc.GetStatsMax(), Avg, Val, label );\
				FColor Color;\
				if( (budget) > 0.0f )\
					Color = Val > (budget)*1.5f ? StatRed : Val < (budget) ? StatGreen : StatYellow;\
				else if( Pct < 20.0f )\
					Color = Pct < 25.0f ? StatGreen : StatYellow;\
				else\
					Color = StatRed;\
				Col.Line( Text, Color );\
			}\
		}

		if( bDraw )
			Col.Header( Engine->bStatLock && !bStatQuiet ? TEXT("(LOCKED!)  Min    Max    Avg    Cur") : TEXT("           Min    Max    Avg    Cur") );

		// The frame rate has its own line: no share.
		{
			FLOAT Avg = bAccum ? Frame_FPSA.AddStat( Frame_FPS ) : Frame_FPSA.GetStatsAvg();
			if( bDraw || bStatQuiet )
			{
				appSprintf( Text, TEXT("        %6.1f %6.1f %6.1f %6.1f %s"), Frame_FPSA.GetStatsMin(), Frame_FPSA.GetStatsMax(), Avg, Frame_FPS, TEXT("FPS") );
				Col.Line( Text, Frame_FPS < 20.0f ? StatRed : Frame_FPS < 25.0f ? StatYellow : StatGreen );
			}
		}

		QUICK_STAT( TEXT("frame"),				FrameCycles,					Frame_CyclesA,				FrameBudget );
		QUICK_STAT( TEXT("  unknown"),			Frame_UnknownCycles,			Frame_UnknownCyclesA,		UnknownBudget );
		QUICK_STAT( TEXT("  game"),				Game_Cycles,					Game_CyclesA,				GameBudget );
		QUICK_STAT( TEXT("    actortick"),		(DWORD)Level->ActorTickCycles,	Game_ActorTickCyclesA,		0 );
		QUICK_STAT( TEXT("      animation"),	(DWORD)Level->AnimTickCycles,	Game_AnimationCyclesA,		0 );
		QUICK_STAT( TEXT("      karma"),		Game_KarmaCycles,				Game_KarmaCyclesA,			0 );
		QUICK_STAT( TEXT("      scripttick"),	(DWORD)Level->ScriptTickCycles,	Game_ScriptTickCyclesA,		0 );
		QUICK_STAT( TEXT("        cscript"),	(DWORD)Level->PCNPCScriptCycles,Game_CScriptCyclesA,		0 );
		QUICK_STAT( TEXT("      script"),		(DWORD)GScriptCycles,			Game_ScriptCyclesA,			0 );
		QUICK_STAT( TEXT("    move"),			(DWORD)Level->MoveCycles,		Game_MoveCyclesA,			0 );
		QUICK_STAT( TEXT("    path"),			(DWORD)Level->FindPathCycles,	Game_PathCyclesA,			0 );
		QUICK_STAT( TEXT("    hear"),			(DWORD)Level->HearCycles,		Game_HearCyclesA,			0 );
		QUICK_STAT( TEXT("    see"),			(DWORD)Level->SeeCycles,		Game_SeeCyclesA,			0 );
		QUICK_STAT( TEXT("    physics"),		(DWORD)Level->PhysicsCycles,	Game_PhysicsCyclesA,		0 );
		QUICK_STAT( TEXT("    trace"),			(DWORD)Level->TraceCycles[0],	Game_TraceCyclesA,			0 );
		QUICK_STAT( TEXT("      terrain"),		(DWORD)Level->TraceCycles[1],	Game_TraceTerrainCyclesA,	0 );
		QUICK_STAT( TEXT("      level"),		(DWORD)Level->TraceCycles[2],	Game_TraceLevelCyclesA,		0 );
		QUICK_STAT( TEXT("      actor"),		(DWORD)Level->TraceCycles[3],	Game_TraceActorCyclesA,		0 );
		QUICK_STAT( TEXT("    timer"),			(DWORD)FTimerManager::FTimerCycles, Game_TimerCyclesA,		0 );
		if( bDraw )
		{
			appSprintf( Text, TEXT("%35u %s"), NumTimers, TEXT("    timers") );
			Col.Line( Text, StatGreen );
		}
		QUICK_STAT( TEXT("    particle tick"),	Particle_TotalCycles,			Particle_TotalCyclesA,		0 );
		QUICK_STAT( TEXT("  render"),			Render_Cycles,					Render_CyclesA,				RenderBudget );
		QUICK_STAT( TEXT("    golem"),			Mesh_RenderCycles,				Mesh_RenderCyclesA,			0 );
		QUICK_STAT( TEXT("    visibility"),		Render_VisibilityCycles,		Render_VisibilityCyclesA,	0 );
		QUICK_STAT( TEXT("    lighting"),		Visibility_LightingCycles,		Visibility_LightingCyclesA,	0 );
		QUICK_STAT( TEXT("    bsp"),			BSP_RenderCycles,				BSP_RenderCyclesA,			0 );
		QUICK_STAT( TEXT("    staticmesh"),		StaticMesh_RenderCycles,		StaticMesh_RenderCyclesA,	0 );
		QUICK_STAT( TEXT("    terrain"),		Terrain_RenderCycles,			Terrain_RenderCyclesA,		0 );
		QUICK_STAT( TEXT("    decolayer"),		DecoLayer_RenderCycles,			DecoLayer_RenderCyclesA,	0 );
		QUICK_STAT( TEXT("    particle"),		Particle_DrawCycles,			Particle_DrawCyclesA,		0 );
		QUICK_STAT( TEXT("    other"),			Render_OtherCycles,				Render_OtherCyclesA,		0 );
		QUICK_STAT( TEXT("    overlay"),		Render_OverlayCycles,			Render_OverlayCyclesA,		0 );
		QUICK_STAT( TEXT("    ui"),				UI_TotalCycles,					UI_TotalCyclesA,			UIBudget );
		// (More counted under render than render took: the display calls the difference free.)
		if( Render_UnknownCycles < 0 )
		{
			QUICK_STAT( TEXT("    free"),		(DWORD)(-Render_UnknownCycles),	Render_UnknownCyclesA,		0 );
		}
		else
		{
			QUICK_STAT( TEXT("    unknown"),	Render_UnknownCycles,			Render_UnknownCyclesA,		RenderUnknownBudget );
		}
		QUICK_STAT( TEXT("    present"),		Render_PresentCycles,			Render_PresentCyclesA,		PresentBudget );
		QUICK_STAT( TEXT("stats"),				Frame_StatsCycles,				Frame_StatsCyclesA,			0 );
		QUICK_STAT( TEXT("temp1"),				(DWORD)Level->Temp1Cycles,		Frame_Temp1CyclesA,			0 );
		QUICK_STAT( TEXT("temp2"),				(DWORD)Level->Temp2Cycles,		Frame_Temp2CyclesA,			0 );
		QUICK_STAT( TEXT("temp3"),				(DWORD)Level->Temp3Cycles,		Frame_Temp3CyclesA,			0 );
		#undef QUICK_STAT

		if( bDraw )
		{
			appSprintf( Text, TEXT("Hitches %4u Seconds %4u"), (DWORD)Frame_HitchesA.GetStatsMax(), (DWORD)Frame_SecondsA.GetStatsMax() );
			Col.Line( Text, StatGreen );
		}

		Canvas->CurY = Col.RowHeight;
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

		FLOAT	Mult = PerFrame * (FLOAT)GSecondsPerCycle * 1000.0f;
		#define COUNT( label, counter, acc )	Col.Count( TEXT(label), (FLOAT)(DWORD)(counter) * PerFrame, acc );
		#define TIME( label, counter, acc )		Col.Time( TEXT(label), (FLOAT)(DWORD)(counter) * Mult, acc );
		TCHAR	Text[256];
		INT		ColumnsX, ColumnsRow, ColumnsMax;
		{
			FDefaultUIRenderer Ren( Canvas->Viewport );
			FStatColumns Col( Ren, Canvas, ROWSTART - SECTIONSPACE, 104, 0 );

			Col.Header( TEXT("=Visibility======") );
			Col.KBytes( TEXT("scratch"), Visibility_ScratchBytes >> 10 );
			TIME ( "setup",				Visibility_SetupCycles,			Visibility_SetupCyclesA );
			appSprintf( Text, TEXT("%9u(%3u) %s"), (DWORD)((FLOAT)Visibility_MaskRejects * PerFrame), (DWORD)((FLOAT)Visibility_MaskTests * PerFrame), TEXT("mask rejects") );
			Col.Line( Text, StatGreen );
			appSprintf( Text, TEXT("%9u(%3u) %s"), (DWORD)((FLOAT)Visibility_BoxRejects * PerFrame), (DWORD)((FLOAT)Visibility_BoxTests * PerFrame), TEXT("box rejects") );
			Col.Line( Text, StatGreen );
			TIME ( "traverse",			Visibility_TraverseCycles,		Visibility_TraverseCyclesA );

			Col.Header( TEXT("=BSP=============") );
			COUNT( "surfaces",			BSP_Surfaces,					BSP_SurfacesA );
			COUNT( "nodes",				BSP_Nodes,						BSP_NodesA );
			COUNT( "sections",			BSP_Sections,					BSP_SectionsA );
			COUNT( "triangles",			BSP_Triangles,					BSP_TrianglesA );
			TIME ( "lighting",			BSP_LightingCycles,				BSP_LightingCyclesA );
			TIME ( "dynamic lighting",	BSP_DynamicLightingCycles,		BSP_DynamicLightingCyclesA );
			COUNT( "dynamic lights",	BSP_DynamicLights,				BSP_DynamicLightsA );
			TIME ( "render",			BSP_RenderCycles,				BSP_RenderCyclesA );

			Col.Header( TEXT("=LightMap========") );
			COUNT( "creations",			LightMap_Creations,				LightMap_CreationsA );
			COUNT( "updates",			LightMap_Updates,				LightMap_UpdatesA );
			Col.KBytes( TEXT("cache"),	LightMap_CacheBytes >> 10 );
			Col.KBytes( TEXT("vidmem"),	LightMap_VidMemBytes >> 10 );

			Col.Header( TEXT("=StaticMesh======") );
			COUNT( "sections",			StaticMesh_Sections,			StaticMesh_SectionsA );
			COUNT( "triangles",			StaticMesh_Triangles,			StaticMesh_TrianglesA );
			COUNT( "sorted sects",		StaticMesh_SortedSections,		StaticMesh_SortedSectionsA );
			COUNT( "sorted tris",		StaticMesh_SortedTriangles,		StaticMesh_SortedTrianglesA );
			TIME ( "sort",				StaticMesh_SortCycles,			StaticMesh_SortCyclesA );
			TIME ( "render",			StaticMesh_RenderCycles,		StaticMesh_RenderCyclesA );

			Col.Header( TEXT("=Terrain=========") );
			COUNT( "sectors",			Terrain_Sectors,				Terrain_SectorsA );
			COUNT( "triangles",			Terrain_Triangles,				Terrain_TrianglesA );
			TIME ( "render",			Terrain_RenderCycles,			Terrain_RenderCyclesA );

			Col.Header( TEXT("=Projectors======") );
			COUNT( "projectors",		Projector_Projectors,			Projector_ProjectorsA );
			COUNT( "triangles",			Projector_Triangles,			Projector_TrianglesA );
			TIME ( "render",			Projector_RenderCycles,			Projector_RenderCyclesA );

			Col.Header( TEXT("=Stencil=========") );
			COUNT( "surfaces",			Stencil_Surfaces,				Stencil_SurfacesA );
			COUNT( "nodes",				Stencil_Nodes,					Stencil_NodesA );
			TIME ( "sky",				Stencil_SkyCycles,				Stencil_SkyCyclesA );
			TIME ( "render",			Stencil_RenderCycles,			Stencil_RenderCyclesA );
			COUNT( "triangles",			Stencil_Triangles,				Stencil_TrianglesA );

			Col.Header( TEXT("=DecoLayer=======") );
			COUNT( "triangles",			DecoLayer_Triangles,			DecoLayer_TrianglesA );
			COUNT( "decorations",		DecoLayer_Decorations,			DecoLayer_DecorationsA );
			TIME ( "render",			DecoLayer_RenderCycles,			DecoLayer_RenderCyclesA );

			Col.Header( TEXT("=Mesh============") );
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

			Col.Header( TEXT("=UI==============") );
			COUNT( "triangles",			UI_Triangles,					UI_TrianglesA );
			COUNT( "flushes",			UI_NumFlushes,					UI_NumFlushesA );
			COUNT( "chunks",			UI_Chunks,						UI_ChunksA );
			TIME ( "quad",				UI_DrawQuadCycles,				UI_DrawQuadCyclesA );
			TIME ( "tile",				UI_DrawTileCycles,				UI_DrawTileCyclesA );
			TIME ( "string",			UI_DrawStringCycles,			UI_DrawStringCyclesA );
			TIME ( "render",			UI_RenderCycles,				UI_RenderCyclesA );
			TIME ( "total",				UI_TotalCycles,					UI_TotalCyclesA );

			Col.Header( TEXT("=Particle========") );
			COUNT( "particles",			Particle_NumParticles,			Particle_NumParticlesA );
			COUNT( "forces",			Particle_NumForces,				Particle_NumForcesA );
			COUNT( "flushes",			Particle_Flushes,				Particle_FlushesA );
			COUNT( "projectors",		Particle_Projectors,			Particle_ProjectorsA );
			TIME ( "draw",				Particle_DrawCycles,			Particle_DrawCyclesA );
			TIME ( "force",				Particle_ForceCycles,			Particle_ForceCyclesA );
			TIME ( "tick",				Particle_TickCycles,			Particle_TickCyclesA );
			TIME ( "total",				Particle_TotalCycles,			Particle_TotalCyclesA );

			Col.Header( TEXT("=Shadows=========") );
			COUNT( "static",			Shadow_Static,					Shadow_StaticA );
			COUNT( "dynamic",			Shadow_Dynamic,					Shadow_DynamicA );
			COUNT( "other",				Shadow_Projectors - Shadow_Dynamic - Shadow_Static, Shadow_OtherA );
			TIME ( "update",			Shadow_UpdateCycles,			Shadow_UpdateCyclesA );
			TIME ( "setlight",			Shadow_SetLightCycles,			Shadow_SetLightCyclesA );
			TIME ( "prerender",			Shadow_PrerenderCycles,			Shadow_PrerenderCyclesA );
			TIME ( "(render)",			Shadow_RenderCycles,			Shadow_RenderCyclesA );
			TIME ( "(attach)",			Shadow_AttachCycles,			Shadow_AttachCyclesA );
			TIME ( "(setup)",			Shadow_SetupCycles,				Shadow_SetupCyclesA );
			TIME ( "(filter)",			Shadow_FilterCycles,			Shadow_FilterCyclesA );
			TIME ( "(create)",			Shadow_CreateCycles,			Shadow_CreateCyclesA );
			TIME ( "total",				Shadow_TotalCycles,				Shadow_TotalCyclesA );

			ColumnsX = Col.PosX; ColumnsRow = Col.RowHeight; ColumnsMax = Col.MaxLines;
			Ren.Release();
		}

		// The frame as a whole, in the next column (with a renderer of its own in the stock code).
		{
			DWORD	StatsCycles		= Frame_StatsCycles;
			FDefaultUIRenderer Ren( Canvas->Viewport );
			FStatColumns Col( Ren, Canvas, ColumnsX, ColumnsRow, ColumnsMax );

			INT		Frame_FPS		= (INT)( 1.0 / ((FLOAT)FrameCycles * (FLOAT)GSecondsPerCycle) );
			DWORD	Render_Cycles	= Engine->ClientCycles;
			DWORD	Game_Cycles		= Engine->GameCycles;
			INT		NumTimers		= FTimerManager::NumTimers();
			INT		UnknownCycles	= FrameCycles - Render_Cycles - Game_Cycles;

			Col.Header( TEXT("=MAIN===========") );
			TIME ( "STATS",				StatsCycles,					Main_StatsCyclesA );
			TIME ( "frame",				FrameCycles,					Frame_CyclesA );
			TIME ( "render",			Render_Cycles,					Render_CyclesA );
			TIME ( "game",				Game_Cycles,					Game_CyclesA );
			TIME ( "trace",				Level->TraceCycles[0],			Game_TraceCyclesA );
			TIME ( " terrain",			Level->TraceCycles[1],			Game_TraceTerrainCyclesA );
			TIME ( " level",			Level->TraceCycles[2],			Game_TraceLevelCyclesA );
			TIME ( " actor",			Level->TraceCycles[3],			Game_TraceActorCyclesA );
			TIME ( "timer",				FTimerManager::FTimerCycles,	Game_TimerCyclesA );
			appSprintf( Text, TEXT("%4u %s"), NumTimers, TEXT("timers") );
			Col.Line( Text, StatGreen );
			Col.Time( TEXT("unknown"), (FLOAT)UnknownCycles * Mult, Main_UnknownCyclesA );
			Col.Count( TEXT("FPS"), Frame_FPS, Frame_FPSA );

			Canvas->CurY = Col.RowHeight + ROWSPACE + Col.MaxLines*LINEHEIGHT;
			Ren.Release();
		}
		#undef COUNT
		#undef TIME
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
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("  % 4i Ping"),					(INT)(1000.0*Conn->BestLag) );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("  % 4i Channels"),				ChCount );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("  % 4i    % 4i Unordered/Sec"),	(INT)Conn->InOrder, (INT)Conn->OutOrder );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT(" % 4i%%   % 4i%% Packet Loss"),	(INT)Conn->InLoss, (INT)Conn->OutLoss );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i  % 6i Packets/Sec"),		(INT)Conn->InPackets, (INT)Conn->OutPackets );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i  % 6i Bunches/Sec"),		(INT)Conn->InBunches, (INT)Conn->OutBunches );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i%s % 6i%s Bytes/Sec"),
				(INT)Conn->InRate,  Conn->InRate *0.95f>Conn->CurrentNetSpeed ? TEXT("*") : TEXT(" "),
				(INT)Conn->OutRate, Conn->OutRate*0.95f>Conn->CurrentNetSpeed ? TEXT("*") : TEXT(" ") );
			Result += DrawStat( Canvas, StatGreen, 16, TEXT("% 6i  % 6i %sSpeed"),
				(INT)Conn->CurrentNetSpeed, (INT)Conn->CurrentNetSpeed,
				(Level->NetDriver && Level->NetDriver->ServerConnection->URL.HasOption(TEXT("LAN"))) ? TEXT("LAN") : TEXT("Net") );
		}
	}

	Canvas->CurY += 8.0f;
	if( Engine->bShowHardwareStats )
	{
		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Hardware:") );

		// The render device's lines, indented.
		Canvas->OrgX = 32.0f;
		Canvas->ClipX = Viewport->SizeX - 32;
		FString DeviceStats = Viewport->RenDev->GetStats( Mode, PerFrame );
		Result += DeviceStats;
		while( DeviceStats.InStr(TEXT("\n")) != -1 )
		{
			FString Left = DeviceStats.Left( DeviceStats.InStr(TEXT("\n")) );
			DrawStat( Canvas, StatGreen, 16, *Left );
			DeviceStats = DeviceStats.Mid( Left.Len()+1 );
		}
		Canvas->OrgX = 0.0f;
		Canvas->ClipX = Viewport->SizeX;

		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Loki memory:") );
		FString LokiStats = Loki::SmallObject::GetStats();
		Canvas->OrgX = 32.0f;
		Canvas->ClipX = Viewport->SizeX - 32;
		DrawStat( Canvas, StatGreen, 16, *LokiStats );
		Canvas->OrgX = 0.0f;
		Canvas->ClipX = Viewport->SizeX;
	}

	Canvas->CurY += 8.0f;
	if( Engine->bShowMatineeStats )
	{
		Result += DrawStat( Canvas, StatWhite, 16, TEXT("Matinee:") );
		Canvas->OrgX = 32.0f;
		Canvas->ClipX = Viewport->SizeX - 32;

		Result += DrawStat( Canvas, StatGreen, 16, TEXT("Scenes: %d\n"), RETAIL_MATINEE_RUNNING_SCENES );

		INT SceneCount = 0;
		for( INT i=0; i<Level->Actors.Num(); i++ )
		{
			ASceneManager* SM = Cast<ASceneManager>( Level->Actors(i) );
			if( SM && SM->bIsRunning )
			{
				Result += DrawStat( Canvas, StatGreen, 0, TEXT(" \n") );
				SceneCount++;
				Result += DrawStat( Canvas, StatWhite, 24, TEXT("SCENE #%d  NAME: %s\n"), SceneCount, *SM->Tag );
				Result += DrawStat( Canvas, StatGreen, 24, TEXT("Complete : %2.1f%%%%, %2.1f tick\n"),
					(DOUBLE)(SM->PctSceneComplete * 100.0f),
					(DOUBLE)Matinee_TickCycles * (DOUBLE)PerFrame * GSecondsPerCycle * 1000.0 );
				Result += DrawStat( Canvas, StatGreen, 0, TEXT(" \n") );
				Result += DrawStat( Canvas, StatGreen, 24, TEXT("SUBACTIONS\n") );
				for( INT s=0; s<SM->SubActions.Num(); s++ )
				{
					UMatSubAction* SubAction = SM->SubActions(s);
					FColor Color = SubAction->Status==SASTATUS_Running ? StatWhite : SubAction->Status==SASTATUS_Expired ? StatYellow : StatGreen;
					Result += DrawStat( Canvas, Color, 32, *SubAction->GetStatString() );
				}
			}
		}

		Canvas->OrgX = 0.0f;
		Canvas->ClipX = Viewport->SizeX;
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
