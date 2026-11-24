/*=============================================================================
	Retail/UnStats.h: the statistics of the retail Unreal II engine (U2_RETAIL).

	The retail engine is older than the statistics of UnStats.h (GStats and
	GEngineStats, tables of counters registered by name): it has one FStats
	object, made by the engine at start-up and reached through UEngine::Stats,
	with one member per counter and, after the counters, Legend's accumulators
	(the minimum, maximum and average of a counter over the frames).

	The object is 0xd9c bytes (the size UGameEngine::Init allocates): counters
	up to 0x3b0, then 127 accumulators of 20 bytes. Only the members that code
	outside FStats itself uses are named so far, each at the offset the stock
	DLLs use; the others get their names when FStats::Render is ported with
	Engine.dll.
=============================================================================*/

#include "FStatAccumulator.h"

class ENGINE_API FStats
{
public:
	DWORD	Unknown000[10];

	// 0x28: ParticleSystems (AParticleGenerator::ManualTick and Render, FSpriteRenderer::Flush).
	DWORD	Particle_DrawCycles;
	DWORD	Particle_TickCycles;
	DWORD	Particle_ForceCycles;
	DWORD	Particle_NumForces;
	DWORD	Particle_NumParticles;
	DWORD	Particle_Flushes;

	DWORD	Unknown040[72];

	// 0x160: UI. The first six are FDefaultUIRenderer's (UI's UnUIRender.h, where XMP's source still names
	// them in comments); the last is the whole of UUIConsole::PostRender (its name is a guess, after XMP's
	// UI_TotalCyclesA).
	DWORD	UI_Triangles;
	DWORD	UI_DrawQuadCycles;
	DWORD	UI_DrawTileCycles;
	DWORD	UI_DrawStringCycles;
	DWORD	UI_NumFlushes;
	DWORD	UI_RenderCycles;
	DWORD	Unknown178;
	DWORD	UI_TotalCycles;

	DWORD	Unknown180[5];

	// 0x194: what FStats::Update keeps.
	INT		Mode;				// the value given to Update; another value resets the statistics
	DWORD	Unknown198;
	INT		Frames;				// frames counted while Mode is not 0
	DWORD	Unknown1a0;
	DWORD	ClearCycles;		// the cycle counter when ClearStats ran
	DWORD	Unknown1a8[130];

	// 0x3b0
	FStatAccumulator Accumulators[127];

	FStats();
	~FStats();
	void Update( INT InMode );
	void Render( class UViewport* Viewport, class UEngine* Engine );
	void Reset();
	void ResetFrameTimeWindow();
	void ClearStats();
	void LogHitchStats();
};

#define RETAIL_STATS_AT(member,offset) static_assert( __builtin_offsetof(FStats,member)==offset, "the retail layout: FStats::" #member )
RETAIL_STATS_AT( Particle_DrawCycles, 0x28 );
RETAIL_STATS_AT( UI_Triangles, 0x160 );
RETAIL_STATS_AT( UI_RenderCycles, 0x174 );
RETAIL_STATS_AT( UI_TotalCycles, 0x17c );
RETAIL_STATS_AT( Mode, 0x194 );
RETAIL_STATS_AT( Frames, 0x19c );
RETAIL_STATS_AT( ClearCycles, 0x1a4 );
RETAIL_STATS_AT( Accumulators, 0x3b0 );
static_assert( sizeof(FStats)==0xd9c, "the retail layout: FStats" );
#undef RETAIL_STATS_AT

/*-----------------------------------------------------------------------------
	Counters that have no name yet.

	Where the stock code counts into a member of FStats or of ULevel that is
	not declared by name yet, the ported code names it by its stock offset:

		clock( RETAIL_STAT(GetLevel()->Engine->Stats,0x28) );
		clock( RETAIL_LEVEL_STAT(GetLevel(),0x118c) );

	so the place is exact and the names can be put in later in one pass
	(tools: grep for RETAIL_STAT). A counter that has a name is used by name.
-----------------------------------------------------------------------------*/

#define RETAIL_STAT(Stats,Offset)		(*(DWORD*)((BYTE*)(Stats)+(Offset)))
#define RETAIL_LEVEL_STAT(Level,Offset)	(*(INT*)((BYTE*)(Level)+(Offset)))

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
