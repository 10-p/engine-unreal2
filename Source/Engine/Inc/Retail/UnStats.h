/*=============================================================================
	Retail/UnStats.h: the statistics of the retail Unreal II engine (U2_RETAIL).

	The retail engine is older than the statistics of UnStats.h (GStats and
	GEngineStats, tables of counters registered by name): it has one FStats
	object, made by the engine at start-up and reached through UEngine::Stats,
	with one member per counter and, after the counters, Legend's accumulators
	(the minimum, maximum and average of a counter over the frames).

	The object is 0xd9c bytes (the size UGameEngine::Init allocates):

	0x000	100 counters of the frame, which FStats::Reset clears
	0x190	what the object keeps between frames (frame count, the window of
			frame times for the frame rate display)
	0x3b0	127 accumulators of 20 bytes

	The names are read out of the stock FStats::Render: each counter is named
	after the section and the label it is displayed under ("=BSP=" "nodes",
	"quick" statistics "    path", ...), each accumulator after the counter or
	the sum it accumulates. A member no display code reads keeps the name
	RetailUnknown<offset>. tools: analysis/engine-work/stats-names.txt lists
	offset and name of every counter.
=============================================================================*/

#include "FStatAccumulator.h"

class ENGINE_API FStats
{
public:
	// Counters of the frame.
	DWORD	RetailUnknown000;					// 0x00
	DWORD	Frame_StatsCycles;					// 0x04
	DWORD	Render_PresentCycles;				// 0x08
	DWORD	Render_OverlayCycles;				// 0x0c
	DWORD	Visibility_UpdateCycles;				// 0x10
	DWORD	RetailUnknown014;					// 0x14
	DWORD	RetailUnknown018;					// 0x18
	DWORD	RetailUnknown01c;					// 0x1c
	DWORD	RetailUnknown020;					// 0x20
	DWORD	RetailUnknown024;					// 0x24
	DWORD	Particle_DrawCycles;					// 0x28
	DWORD	Particle_TickCycles;					// 0x2c
	DWORD	Particle_ForceCycles;				// 0x30
	DWORD	Particle_NumForces;					// 0x34
	DWORD	Particle_NumParticles;				// 0x38
	DWORD	Particle_Flushes;					// 0x3c
	DWORD	Particle_Projectors;					// 0x40
	DWORD	Shadow_UpdateCycles;					// 0x44
	DWORD	Shadow_PrerenderCycles;				// 0x48
	DWORD	Shadow_RenderCycles;					// 0x4c
	DWORD	Shadow_SetLightCycles;				// 0x50
	DWORD	Shadow_AttachCycles;					// 0x54
	DWORD	Shadow_SetupCycles;					// 0x58
	DWORD	Shadow_FilterCycles;					// 0x5c
	DWORD	Shadow_CreateCycles;					// 0x60
	DWORD	Shadow_Static;						// 0x64
	DWORD	Shadow_Dynamic;						// 0x68
	DWORD	Shadow_Projectors;						// 0x6c
	DWORD	Visibility_SetupCycles;				// 0x70
	DWORD	Visibility_TraverseCycles;			// 0x74
	DWORD	Visibility_ScratchBytes;				// 0x78
	DWORD	Visibility_MaskTests;				// 0x7c
	DWORD	Visibility_MaskRejects;				// 0x80
	DWORD	Visibility_LightingCycles;			// 0x84
	DWORD	Visibility_BoxTests;					// 0x88
	DWORD	Visibility_BoxRejects;				// 0x8c
	DWORD	Stencil_Surfaces;					// 0x90
	DWORD	Stencil_Nodes;						// 0x94
	DWORD	Stencil_SkyCycles;					// 0x98
	DWORD	Stencil_RenderCycles;				// 0x9c
	DWORD	Stencil_Triangles;					// 0xa0
	DWORD	Terrain_Sectors;						// 0xa4
	DWORD	Terrain_Triangles;					// 0xa8
	DWORD	Terrain_RenderCycles;				// 0xac
	DWORD	BSP_Surfaces;						// 0xb0
	DWORD	BSP_Nodes;							// 0xb4
	DWORD	BSP_LightingCycles;					// 0xb8
	DWORD	BSP_RenderCycles;					// 0xbc
	DWORD	BSP_Sections;						// 0xc0
	DWORD	BSP_Triangles;						// 0xc4
	DWORD	BSP_DynamicLightingCycles;			// 0xc8
	DWORD	BSP_DynamicLights;					// 0xcc
	DWORD	LightMap_Creations;					// 0xd0
	DWORD	LightMap_Updates;					// 0xd4
	DWORD	LightMap_CacheBytes;					// 0xd8
	DWORD	LightMap_VidMemBytes;				// 0xdc
	DWORD	StaticMesh_Sections;					// 0xe0
	DWORD	StaticMesh_Triangles;				// 0xe4
	DWORD	StaticMesh_SortedSections;			// 0xe8
	DWORD	StaticMesh_SortedTriangles;			// 0xec
	DWORD	StaticMesh_SortCycles;				// 0xf0
	DWORD	StaticMesh_RenderCycles;				// 0xf4
	DWORD	RetailUnknown0f8;					// 0xf8
	DWORD	RetailUnknown0fc;					// 0xfc
	DWORD	RetailUnknown100;					// 0x100
	DWORD	RetailUnknown104;					// 0x104
	DWORD	RetailUnknown108;					// 0x108
	DWORD	RetailUnknown10c;					// 0x10c
	DWORD	RetailUnknown110;					// 0x110
	DWORD	StaticMesh_CollisionCycles;			// 0x114
	DWORD	Mesh_SkinCycles;						// 0x118
	DWORD	Mesh_ResultCycles;					// 0x11c
	DWORD	Mesh_LODCycles;						// 0x120
	DWORD	Mesh_MountingCycles;					// 0x124
	DWORD	Mesh_IbCycles;						// 0x128
	DWORD	RetailUnknown12c;					// 0x12c
	DWORD	Mesh_Wedges;							// 0x130
	DWORD	Mesh_Sections;						// 0x134
	DWORD	Mesh_Triangles;						// 0x138
	DWORD	Mesh_RenderCycles;					// 0x13c
	DWORD	Mesh_FrCycles;						// 0x140
	DWORD	RetailUnknown144;					// 0x144
	DWORD	Projector_Triangles;					// 0x148
	DWORD	Projector_Projectors;				// 0x14c
	DWORD	Projector_RenderCycles;				// 0x150
	DWORD	DecoLayer_Triangles;					// 0x154
	DWORD	DecoLayer_Decorations;				// 0x158
	DWORD	DecoLayer_RenderCycles;				// 0x15c
	DWORD	UI_Triangles;						// 0x160
	DWORD	UI_DrawQuadCycles;					// 0x164
	DWORD	UI_DrawTileCycles;					// 0x168
	DWORD	UI_DrawStringCycles;					// 0x16c
	DWORD	UI_NumFlushes;						// 0x170
	DWORD	UI_RenderCycles;						// 0x174
	DWORD	UI_Chunks;							// 0x178
	DWORD	UI_TotalCycles;						// 0x17c
	DWORD	Matinee_TickCycles;					// 0x180
	DWORD	Karma_CollisionFarCycles;			// 0x184
	DWORD	Karma_CollisionNearCycles;			// 0x188
	DWORD	Karma_DynamicsCycles;				// 0x18c

	// 0x190: kept between frames.
	DWORD	RetailUnknown190;
	INT		Mode;						// 0x194: the value given to Update; another value resets the counters
	DWORD	LastFrameCycles;			// 0x198: the cycle counter when the last frame was displayed
	INT		Frames;						// 0x19c: frames counted into the counters since Reset (the display divides by it)
	DWORD	LastHitchCycles;			// 0x1a0: the cycle counter at the last hitch counted
	DWORD	LastSecondCycles;			// 0x1a4: the cycle counter at the last second counted (ClearStats: now)
	FLOAT	FPSDeviation;				// 0x1a8: read by LogHitchStats as sqrt(FPSDeviation/FPSDeviationCount)
	INT		FPSDeviationCount;			// 0x1ac

	// 0x1b0: the frame rate display.
	INT		NumFrameSamples;
	FLOAT	TotalFrameRate;
	FLOAT	FrameTimeSamples[ 120 ];	// 0x1b8: circular list of the frame times of the last second
	INT		ListStart;					// 0x398
	INT		ListEnd;
	INT		ListCount;
	FLOAT	TotalFrameTime;
	FLOAT	MinLastSec;					// 0x3a8
	FLOAT	MaxLastSec;

	// 0x3b0: stats which are accumulated (show min, max, avg since last cleared).
	FStatAccumulator	BSP_DynamicLightingCyclesA;			// 0x3b0
	FStatAccumulator	BSP_DynamicLightsA;					// 0x3c4
	FStatAccumulator	BSP_LightingCyclesA;					// 0x3d8
	FStatAccumulator	BSP_NodesA;							// 0x3ec
	FStatAccumulator	BSP_RenderCyclesA;					// 0x400
	FStatAccumulator	BSP_SectionsA;						// 0x414
	FStatAccumulator	BSP_SurfacesA;						// 0x428
	FStatAccumulator	BSP_TrianglesA;						// 0x43c
	FStatAccumulator	DecoLayer_DecorationsA;				// 0x450
	FStatAccumulator	DecoLayer_RenderCyclesA;				// 0x464
	FStatAccumulator	DecoLayer_TrianglesA;				// 0x478
	FStatAccumulator	RetailUnknown48cA;					// 0x48c
	FStatAccumulator	RetailUnknown4a0A;					// 0x4a0
	FStatAccumulator	LightMap_CreationsA;					// 0x4b4
	FStatAccumulator	LightMap_UpdatesA;					// 0x4c8
	FStatAccumulator	RetailUnknown4dcA;					// 0x4dc
	FStatAccumulator	Mesh_RenderCyclesA;					// 0x4f0
	FStatAccumulator	RetailUnknown504A;					// 0x504
	FStatAccumulator	Mesh_TrianglesA;						// 0x518
	FStatAccumulator	Mesh_IbCyclesA;						// 0x52c
	FStatAccumulator	Mesh_LODCyclesA;						// 0x540
	FStatAccumulator	Mesh_ResultCyclesA;					// 0x554
	FStatAccumulator	Mesh_MountingCyclesA;				// 0x568
	FStatAccumulator	Mesh_SectionsA;						// 0x57c
	FStatAccumulator	Mesh_FrCyclesA;						// 0x590
	FStatAccumulator	Mesh_SkinCyclesA;					// 0x5a4
	FStatAccumulator	Mesh_WedgesA;						// 0x5b8
	FStatAccumulator	Render_OtherCyclesA;					// 0x5cc
	FStatAccumulator	RetailUnknown5e0A;					// 0x5e0
	FStatAccumulator	Particle_DrawCyclesA;				// 0x5f4
	FStatAccumulator	Particle_FlushesA;					// 0x608
	FStatAccumulator	Particle_ForceCyclesA;				// 0x61c
	FStatAccumulator	Particle_NumForcesA;					// 0x630
	FStatAccumulator	Particle_NumParticlesA;				// 0x644
	FStatAccumulator	RetailUnknown658A;					// 0x658
	FStatAccumulator	Particle_ProjectorsA;				// 0x66c
	FStatAccumulator	RetailUnknown680A;					// 0x680
	FStatAccumulator	Particle_TickCyclesA;				// 0x694
	FStatAccumulator	Particle_TotalCyclesA;				// 0x6a8
	FStatAccumulator	Render_PresentCyclesA;				// 0x6bc
	FStatAccumulator	RetailUnknown6d0A;					// 0x6d0
	FStatAccumulator	Projector_ProjectorsA;				// 0x6e4
	FStatAccumulator	Projector_RenderCyclesA;				// 0x6f8
	FStatAccumulator	Projector_TrianglesA;				// 0x70c
	FStatAccumulator	Shadow_AttachCyclesA;				// 0x720
	FStatAccumulator	Shadow_CreateCyclesA;				// 0x734
	FStatAccumulator	Shadow_FilterCyclesA;				// 0x748
	FStatAccumulator	Shadow_OtherA;						// 0x75c
	FStatAccumulator	Shadow_DynamicA;						// 0x770
	FStatAccumulator	Shadow_StaticA;						// 0x784
	FStatAccumulator	RetailUnknown798A;					// 0x798
	FStatAccumulator	Shadow_PrerenderCyclesA;				// 0x7ac
	FStatAccumulator	Shadow_RenderCyclesA;				// 0x7c0
	FStatAccumulator	Shadow_SetLightCyclesA;				// 0x7d4
	FStatAccumulator	Shadow_SetupCyclesA;					// 0x7e8
	FStatAccumulator	Shadow_TotalCyclesA;					// 0x7fc
	FStatAccumulator	Shadow_UpdateCyclesA;				// 0x810
	FStatAccumulator	RetailUnknown824A;					// 0x824
	FStatAccumulator	RetailUnknown838A;					// 0x838
	FStatAccumulator	RetailUnknown84cA;					// 0x84c
	FStatAccumulator	RetailUnknown860A;					// 0x860
	FStatAccumulator	RetailUnknown874A;					// 0x874
	FStatAccumulator	RetailUnknown888A;					// 0x888
	FStatAccumulator	RetailUnknown89cA;					// 0x89c
	FStatAccumulator	RetailUnknown8b0A;					// 0x8b0
	FStatAccumulator	StaticMesh_RenderCyclesA;			// 0x8c4
	FStatAccumulator	StaticMesh_SectionsA;				// 0x8d8
	FStatAccumulator	StaticMesh_SortCyclesA;				// 0x8ec
	FStatAccumulator	StaticMesh_SortedSectionsA;			// 0x900
	FStatAccumulator	StaticMesh_SortedTrianglesA;			// 0x914
	FStatAccumulator	StaticMesh_TrianglesA;				// 0x928
	FStatAccumulator	Frame_StatsCyclesA;					// 0x93c
	FStatAccumulator	Stencil_NodesA;						// 0x950
	FStatAccumulator	Stencil_RenderCyclesA;				// 0x964
	FStatAccumulator	Stencil_SkyCyclesA;					// 0x978
	FStatAccumulator	Stencil_SurfacesA;					// 0x98c
	FStatAccumulator	Stencil_TrianglesA;					// 0x9a0
	FStatAccumulator	Terrain_RenderCyclesA;				// 0x9b4
	FStatAccumulator	Terrain_SectorsA;					// 0x9c8
	FStatAccumulator	Terrain_TrianglesA;					// 0x9dc
	FStatAccumulator	Main_StatsCyclesA;					// 0x9f0
	FStatAccumulator	UI_DrawQuadCyclesA;					// 0xa04
	FStatAccumulator	UI_DrawStringCyclesA;				// 0xa18
	FStatAccumulator	UI_DrawTileCyclesA;					// 0xa2c
	FStatAccumulator	UI_ChunksA;							// 0xa40
	FStatAccumulator	UI_NumFlushesA;						// 0xa54
	FStatAccumulator	UI_RenderCyclesA;					// 0xa68
	FStatAccumulator	UI_TotalCyclesA;						// 0xa7c
	FStatAccumulator	UI_TrianglesA;						// 0xa90
	FStatAccumulator	Frame_UnknownCyclesA;				// 0xaa4
	FStatAccumulator	Render_UnknownCyclesA;				// 0xab8
	FStatAccumulator	RetailUnknownaccA;					// 0xacc
	FStatAccumulator	RetailUnknownae0A;					// 0xae0
	FStatAccumulator	RetailUnknownaf4A;					// 0xaf4
	FStatAccumulator	RetailUnknownb08A;					// 0xb08
	FStatAccumulator	Visibility_LightingCyclesA;			// 0xb1c
	FStatAccumulator	RetailUnknownb30A;					// 0xb30
	FStatAccumulator	Visibility_SetupCyclesA;				// 0xb44
	FStatAccumulator	Render_VisibilityCyclesA;			// 0xb58
	FStatAccumulator	Visibility_TraverseCyclesA;			// 0xb6c
	FStatAccumulator	Game_ActorTickCyclesA;				// 0xb80
	FStatAccumulator	Game_AnimationCyclesA;				// 0xb94
	FStatAccumulator	Render_CyclesA;						// 0xba8
	FStatAccumulator	Frame_FPSA;							// 0xbbc
	FStatAccumulator	Frame_CyclesA;						// 0xbd0
	FStatAccumulator	Game_CyclesA;						// 0xbe4
	FStatAccumulator	Game_HearCyclesA;					// 0xbf8
	FStatAccumulator	Frame_HitchesA;						// 0xc0c
	FStatAccumulator	Frame_SecondsA;						// 0xc20
	FStatAccumulator	Game_KarmaCyclesA;					// 0xc34
	FStatAccumulator	Game_MoveCyclesA;					// 0xc48
	FStatAccumulator	Game_PathCyclesA;					// 0xc5c
	FStatAccumulator	Game_CScriptCyclesA;					// 0xc70
	FStatAccumulator	Render_OverlayCyclesA;				// 0xc84
	FStatAccumulator	Game_ScriptCyclesA;					// 0xc98
	FStatAccumulator	Game_ScriptTickCyclesA;				// 0xcac
	FStatAccumulator	Game_SeeCyclesA;						// 0xcc0
	FStatAccumulator	Game_PhysicsCyclesA;					// 0xcd4
	FStatAccumulator	Frame_Temp1CyclesA;					// 0xce8
	FStatAccumulator	Frame_Temp2CyclesA;					// 0xcfc
	FStatAccumulator	Frame_Temp3CyclesA;					// 0xd10
	FStatAccumulator	Main_UnknownCyclesA;					// 0xd24
	FStatAccumulator	Game_TimerCyclesA;					// 0xd38
	FStatAccumulator	Game_TraceCyclesA;					// 0xd4c
	FStatAccumulator	Game_TraceActorCyclesA;				// 0xd60
	FStatAccumulator	Game_TraceLevelCyclesA;				// 0xd74
	FStatAccumulator	Game_TraceTerrainCyclesA;			// 0xd88

	FStats();
	~FStats();
	void Update( INT InMode );
	FString Render( class UViewport* Viewport, class UEngine* Engine );
	void Reset();
	void ResetFrameTimeWindow();
	void ClearStats();
	void LogHitchStats();
};

#if U2_STOCK_ABI
#define RETAIL_STATS_AT(member,offset) static_assert( __builtin_offsetof(FStats,member)==offset, "the retail layout: FStats::" #member )
RETAIL_STATS_AT( Particle_DrawCycles, 0x28 );
RETAIL_STATS_AT( Visibility_SetupCycles, 0x70 );
RETAIL_STATS_AT( StaticMesh_CollisionCycles, 0x114 );
RETAIL_STATS_AT( UI_Triangles, 0x160 );
RETAIL_STATS_AT( UI_RenderCycles, 0x174 );
RETAIL_STATS_AT( UI_TotalCycles, 0x17c );
RETAIL_STATS_AT( Karma_DynamicsCycles, 0x18c );
RETAIL_STATS_AT( Mode, 0x194 );
RETAIL_STATS_AT( Frames, 0x19c );
RETAIL_STATS_AT( LastSecondCycles, 0x1a4 );
RETAIL_STATS_AT( FrameTimeSamples, 0x1b8 );
RETAIL_STATS_AT( MaxLastSec, 0x3ac );
RETAIL_STATS_AT( BSP_DynamicLightingCyclesA, 0x3b0 );
RETAIL_STATS_AT( Frame_FPSA, 0xbbc );
RETAIL_STATS_AT( Game_TraceTerrainCyclesA, 0xd88 );
static_assert( sizeof(FStats)==0xd9c, "the retail layout: FStats" );
#undef RETAIL_STATS_AT
#endif

// The engine's statistics object as the stock module reaches it: through a pointer of its own (stock 0x1063cce8,
// not exported), which UEngine::Init sets together with UEngine::Stats. Engine code counts through it, never
// through a level's or client's Engine (a level being loaded has none yet: ULevel::PostLoad crashed on it).
extern FStats* GRetailStats;

/*-----------------------------------------------------------------------------
	Counters that have no name yet.

	Where the stock code counts into a member of FStats or of ULevel that is
	not declared by name yet, the ported code names it by its stock offset:

		clock( RETAIL_STAT(GRetailStats,0x28) );
		clock( RETAIL_LEVEL_STAT(GetLevel(),0x118c) );

	so the place is exact and the names can be put in later in one pass
	(tools: grep for RETAIL_STAT). A counter that has a name is used by name.
-----------------------------------------------------------------------------*/

#define RETAIL_STAT(Stats,Offset)		(*(DWORD*)((BYTE*)(Stats)+(Offset)))
#define RETAIL_LEVEL_STAT(Level,Offset)	(*(INT*)((BYTE*)(Level)+(Offset)))

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
