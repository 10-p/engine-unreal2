/*=============================================================================
	KarmaReplay.cpp: karma-replay, the calls of a Karma trace made again on
	this build's Karma, with the trace's own data (tools/test/karma-trace).

		karma-replay [--force] <trace in> <trace out>

	A trace taken in the game (KarmaTrace.cpp) holds every call the engine
	and Golem made into Karma with its arguments, and what the engine did
	inside Karma's callbacks. karma-replay makes the same calls in the same
	order with the same values (handles through a map from the trace's ids
	to this run's objects), answers Karma's callbacks with the trace's calls
	and results (the contact callbacks' calls, the level's triangles), and is
	itself traced: compare.py <trace in> <trace out> then compares Karma's
	answers to identical input, call by call. The engine's two inline writes
	into Karma (the default request's contactMaxCount and faceNormalsFirst
	after McdFrameworkGetDefaultRequestPtr, KInitLevelKarma) are made too, and
	Karma's pools are on the heap as the engine has them.

	--force: after each step, every body is set to the state the trace has
	for it after that step (position, quaternion, velocities, enabled), so
	each step starts from the trace's state and compare.py measures each
	step's own difference (Karma's hidden state, such as its contacts'
	forces, stays this run's).
=============================================================================*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#if defined(__i386__) && !defined(__SSE2_MATH__)
#include <fpu_control.h>
#endif

#include "KarmaTrace.h"

#include "MePrecision.h"
#include "MeMessage.h"
#include "MeDict.h"
#include "MePool.h"
#include "Mdt.h"
#include "Mcd.h"
#include "McdPrimitives.h"
#include "McdConvexMesh.h"
#include "Mst.h"
#include "MeAssetDB.h"
#include "MeAssetFactory.h"
#include "MdtSkeletalGlm.h"

/*-----------------------------------------------------------------------------
	The trace.
-----------------------------------------------------------------------------*/

struct KrEvent
{
	int Tick;
	unsigned Seq;
	size_t Pos;							// line index (lines are written when the call ends)
	std::vector<std::string> Names;		// the label's names ('|'), without '~' and '@dll'
	std::string Label;
	std::vector<std::pair<std::string,std::string> > Ins, Outs;
	std::vector<KrEvent*> Children;
	int Parent;
	bool Done;
};

static std::vector<KrEvent> kr_events;
static int kr_tick = -1;
static std::unordered_map<int, void*> kr_map;					// trace id -> this run's object
static std::unordered_map<int, std::string> kr_kind;			// trace id -> what made it (a name prefix)
static std::unordered_map<void*, int> kr_ids;					// this run's object -> trace id
static int kr_problems;

static const std::string* kr_find( const std::vector<std::pair<std::string,std::string> >& V, const char* Name )
{
	for( size_t i = 0; i < V.size(); i++ )
		if( V[i].first == Name )
			return &V[i].second;
	return NULL;
}
// An argument by its name, else (a site logged with another of its folded names' parameter names) by its place.
static const std::string& kr_get( KrEvent& E, const char* Name, int Index )
{
	const std::string* S = kr_find( E.Ins, Name );
	if( !S && Index >= 0 && Index < (int)E.Ins.size() )
		S = &E.Ins[Index].second;
	if( !S )
	{
		static std::string Empty;
		fprintf( stderr, "karma-replay: tick %d seq %u %s: no argument %s\n", E.Tick, E.Seq, E.Label.c_str(), Name );
		kr_problems++;
		return Empty;
	}
	return *S;
}

static int kr_id( const std::string& V, bool* Fresh = NULL )
{
	const char* P = V.c_str();
	if( Fresh ) *Fresh = *P == '+';
	if( *P == '+' ) P++;
	if( *P == '#' ) P++;
	return atoi( P );
}

static MeReal kr_parse_f( const char* S )
{
	bool Neg = *S == '-';
	if( Neg ) S++;
	if( !strncmp( S, "nan:", 4 ) )
	{
		unsigned B = 0x7f800000u | (unsigned)strtoul( S+4, NULL, 16 ) | (Neg ? 0x80000000u : 0);
		MeReal F; memcpy( &F, &B, 4 ); return F;
	}
	if( !strncmp( S, "inf", 3 ) )
	{
		unsigned B = 0x7f800000u | (Neg ? 0x80000000u : 0);
		MeReal F; memcpy( &F, &B, 4 ); return F;
	}
	MeReal F = strtof( S, NULL );
	return Neg ? -F : F;
}

static MeReal kr_f( KrEvent& E, const char* Name, int I )		{ return kr_parse_f( kr_get( E, Name, I ).c_str() ); }
static long kr_i( KrEvent& E, const char* Name, int I )		{ return strtol( kr_get( E, Name, I ).c_str(), NULL, 10 ); }
static const char* kr_s( KrEvent& E, const char* Name, int I )	{ return kr_get( E, Name, I ).c_str(); }
static void kr_fa( KrEvent& E, const char* Name, int I, MeReal* Out, int N )
{
	const std::string& V = kr_get( E, Name, I );
	const char* P = V.c_str();
	for( int i = 0; i < N; i++ )
	{
		Out[i] = *P ? kr_parse_f( P ) : 0.f;
		while( *P && *P != ',' ) P++;
		if( *P == ',' ) P++;
	}
}
static MeReal* kr_persistent( int N )
{
	return (MeReal*)calloc( N > 0 ? N : 1, sizeof(MeReal) );
}

// A handle argument: this run's object for the trace's id; an id first seen here is the engine's own data (user data,
// the level), stood in for by a block of its own.
static void* kr_h( KrEvent& E, const char* Name, int I )
{
	int Id = kr_id( kr_get( E, Name, I ) );
	if( !Id )
		return NULL;
	std::unordered_map<int, void*>::iterator It = kr_map.find( Id );
	if( It != kr_map.end() )
		return It->second;
	void* P = calloc( 1, 64 );
	kr_map[Id] = P;
	return P;
}

// A handle result: the trace's id now means this run's object.
static void kr_result( KrEvent& E, const char* Name, void* P )
{
	const std::string* V = kr_find( E.Outs, Name );
	if( !V )
		return;
	int Id = kr_id( *V );
	if( Id )
	{
		kr_map[Id] = P;
		kr_ids[P] = Id;
		std::string Fn = E.Names.empty() ? std::string() : E.Names[0];
		size_t Cut = Fn.find( "Create" );
		if( Cut != std::string::npos )
			kr_kind[Id] = Fn.substr( 0, Cut );
	}
}

/*-----------------------------------------------------------------------------
	Callbacks: answered from the trace.
-----------------------------------------------------------------------------*/

struct KrContext
{
	KrEvent* Call;
	size_t Next;
};
static std::vector<KrContext> kr_stack;
static void kr_exec( KrEvent& E );

// The callback of the running call that answers this one: of the trace's callbacks not answered yet, the one for
// the same pair of models (the first call the engine made in it, McdModelPairGetModels) whose position is nearest,
// so a contact order that differs (Karma orders pairs by their objects' addresses) is answered all the same; Karma's
// messages are skipped.
extern "C" void __real_McdModelPairGetModels( McdModelPairID, McdModelID*, McdModelID* );
static KrEvent* kr_next_cb( const char* Prefix, McdModelPair* Pair = NULL, const MeReal* Pos = NULL )
{
	if( kr_stack.empty() )
		return NULL;
	KrContext& C = kr_stack.back();
	int M1 = -1, M2 = -1;
	if( Pair )
	{
		McdModelID A = NULL, B = NULL;
		__real_McdModelPairGetModels( Pair, &A, &B );
		M1 = kr_ids.count( A ) ? kr_ids[A] : -1;
		M2 = kr_ids.count( B ) ? kr_ids[B] : -1;
	}
	KrEvent* Best = NULL;
	double BestD = 1e30;
	for( size_t i = C.Next; i < C.Call->Children.size(); i++ )
	{
		KrEvent* Cb = C.Call->Children[i];
		if( Cb->Done || strncmp( Cb->Label.c_str(), Prefix, strlen(Prefix) ) )
			continue;
		double D = 0;
		if( Pair && Cb->Children.size() && Cb->Children[0]->Label == "McdModelPairGetModels" )
		{
			const std::string* A = kr_find( Cb->Children[0]->Outs, "a1" );
			const std::string* B = kr_find( Cb->Children[0]->Outs, "a2" );
			int I1 = A ? kr_id( *A ) : -2, I2 = B ? kr_id( *B ) : -2;
			if( !((I1 == M1 && I2 == M2) || (I1 == M2 && I2 == M1)) )
				D += 1e20;
		}
		if( Pos )
		{
			MeReal P[3];
			kr_fa( *Cb, "pos", -1, P, 3 );
			D += (P[0]-Pos[0])*(P[0]-Pos[0]) + (P[1]-Pos[1])*(P[1]-Pos[1]) + (P[2]-Pos[2])*(P[2]-Pos[2]);
		}
		if( D < BestD )
		{
			BestD = D;
			Best = Cb;
		}
		if( !Pair && !Pos )
			break;
	}
	if( !Best )
	{
		fprintf( stderr, "karma-replay: tick %d: Karma calls %s more often than in the trace (in %s)\n", kr_tick, Prefix,
			C.Call->Label.c_str() );
		kr_problems++;
		return NULL;
	}
	Best->Done = true;
	while( C.Next < C.Call->Children.size() && C.Call->Children[C.Next]->Done )
		C.Next++;
	return Best;
}
static void kr_run_children( KrEvent& Cb )
{
	KrContext C = { &Cb, 0 };
	kr_stack.push_back( C );
	for( size_t i = 0; i < Cb.Children.size(); i++ )
		kr_exec( *Cb.Children[i] );
	kr_stack.pop_back();
}

static MeBool MEAPI kr_cb_PerContact_fn( McdIntersectResult* Result, McdContact* ColC, MdtContactID DynC )
{
	KrEvent* Cb = kr_next_cb( "cb:PerContact", Result ? Result->pair : NULL, ColC ? ColC->position : NULL );
	if( !Cb )
		return 1;
	const std::string* Pair = kr_find( Cb->Ins, "pair" );
	const std::string* Dyn = kr_find( Cb->Ins, "dynC" );
	if( Pair && kr_id( *Pair ) ) kr_map[kr_id( *Pair )] = Result ? Result->pair : NULL;
	if( Dyn && kr_id( *Dyn ) ) { kr_map[kr_id( *Dyn )] = DynC; kr_kind[kr_id( *Dyn )] = "MdtContact"; }
	kr_run_children( *Cb );
	const std::string* R = kr_find( Cb->Outs, "r" );
	return R ? atoi( R->c_str() ) : 1;
}

static int MEAPI kr_cb_TriList_fn( McdModelPair* Pair, McdUserTriangle* Tris, MeVector3 Pos, MeReal Radius, int Max )
{
	KrEvent* Cb = kr_next_cb( "cb:TriList", NULL, Pos );
	if( !Cb )
		return 0;
	const std::string* P = kr_find( Cb->Ins, "pair" );
	if( P && kr_id( *P ) ) kr_map[kr_id( *P )] = Pair;
	kr_run_children( *Cb );
	const std::string* R = kr_find( Cb->Outs, "r" );
	int N = R ? atoi( R->c_str() ) : 0;
	static MeVector3 Store[4096][4];
	for( int i = 0; i < N && i < Max && i < 4096; i++ )
	{
		char Name[16];
		snprintf( Name, sizeof(Name), "t%d", i );
		const std::string* T = kr_find( Cb->Outs, Name );
		MeReal V[13] = { 0 };
		int Flags = 0;
		if( T )
		{
			const char* Q = T->c_str();
			for( int k = 0; k < 12; k++ )
			{
				V[k] = kr_parse_f( Q );
				while( *Q && *Q != ',' ) Q++;
				if( *Q == ',' ) Q++;
			}
			if( *Q == 'f' ) Flags = atoi( Q+1 );
		}
		for( int v = 0; v < 4; v++ )
			for( int k = 0; k < 3; k++ )
				Store[i][v][k] = V[v*3+k];
		Tris[i].vertices[0] = &Store[i][0];
		Tris[i].vertices[1] = &Store[i][1];
		Tris[i].vertices[2] = &Store[i][2];
		Tris[i].normal = &Store[i][3];
		Tris[i].flags = (McdTriangleFlags)Flags;
		Tris[i].triangleData.ptr = NULL;
	}
	return N;
}

static void MEAPI kr_cb_Handler_fn( const int, const char* const, va_list ) {}
static void MEAPI kr_cb_Show_fn( const int, const char* const ) {}

static void* kr_cb_PerContact()	{ return (void*)&kr_cb_PerContact_fn; }
static void* kr_cb_TriList()	{ return (void*)&kr_cb_TriList_fn; }
static void* kr_cb_Handler()	{ return (void*)&kr_cb_Handler_fn; }
static void* kr_cb_Show()		{ return (void*)&kr_cb_Show_fn; }

/*-----------------------------------------------------------------------------
	The calls (generated).
-----------------------------------------------------------------------------*/

typedef void (*KrCall)( KrEvent& );
struct KrFn { const char* Name; KrCall Call; };

#include "KarmaReplayGen.inc"

static KrCall kr_lookup( const std::string& Name )
{
	static std::unordered_map<std::string, KrCall> Table;
	if( Table.empty() )
		for( size_t i = 0; i < sizeof(kr_fns)/sizeof(kr_fns[0]); i++ )
			Table[kr_fns[i].Name] = kr_fns[i].Call;
	std::unordered_map<std::string, KrCall>::iterator It = Table.find( Name );
	return It == Table.end() ? NULL : It->second;
}

// The function a folded stock address stood for: the name whose type prefix is that of the first handle argument's
// maker (a body, a contact, a skeletal joint...), else the first name.
static std::string kr_resolve( KrEvent& E )
{
	if( E.Names.size() == 1 )
		return E.Names[0];
	std::string Kind;
	for( size_t i = 0; i < E.Ins.size() && Kind.empty(); i++ )
		if( E.Ins[i].second.c_str()[0] == '#' )
		{
			std::unordered_map<int, std::string>::iterator It = kr_kind.find( kr_id( E.Ins[i].second ) );
			if( It != kr_kind.end() )
				Kind = It->second;
		}
	if( !Kind.empty() )
		for( size_t i = 0; i < E.Names.size(); i++ )
			if( !E.Names[i].compare( 0, Kind.size(), Kind ) && kr_lookup( E.Names[i] ) )
				return E.Names[i];
	for( size_t i = 0; i < E.Names.size(); i++ )
		if( kr_lookup( E.Names[i] ) )
			return E.Names[i];
	return E.Names[0];
}

// --force: a body as the trace has it after a step ("=body"), set without being traced.
extern "C" void __real_MdtBodySetPosition( const MdtBodyID, const MeReal, const MeReal, const MeReal );
extern "C" void __real_MdtBodySetLinearVelocity( const MdtBodyID, const MeReal, const MeReal, const MeReal );
extern "C" void __real_MdtBodyEnable( const MdtBodyID );
extern "C" void __real_MdtBodyDisable( const MdtBodyID );
static bool kr_force;
static void kr_force_body( KrEvent& E )
{
	const std::string* Id = kr_find( E.Ins, "b" );
	if( !Id || !kr_map.count( kr_id( *Id ) ) )
		return;
	MdtBodyID B = (MdtBodyID)kr_map[kr_id( *Id )];
	MeReal P[3], Q[4], V[3], W[3];
	kr_fa( E, "pos", -1, P, 3 );
	kr_fa( E, "q", -1, Q, 4 );
	kr_fa( E, "v", -1, V, 3 );
	kr_fa( E, "w", -1, W, 3 );
	__real_MdtBodySetPosition( B, P[0], P[1], P[2] );
	MdtBodySetQuaternion( B, Q[0], Q[1], Q[2], Q[3] );
	__real_MdtBodySetLinearVelocity( B, V[0], V[1], V[2] );
	MdtBodySetAngularVelocity( B, W[0], W[1], W[2] );
	int En = kr_i( E, "en", -1 );
	if( En && !MdtBodyIsEnabled( B ) )
		__real_MdtBodyEnable( B );
	else if( !En && MdtBodyIsEnabled( B ) )
		__real_MdtBodyDisable( B );
}

static void kr_exec( KrEvent& E )
{
	if( kr_force && E.Label == "=body" )
	{
		kr_force_body( E );
		return;
	}
	if( E.Label[0] == '=' || !E.Label.compare( 0, 3, "cb:" ) || !E.Label.compare( 0, 3, "fn:" ) )
		return;
	std::string Name = kr_resolve( E );
	KrCall Call = kr_lookup( Name );
	if( !Call )
	{
		fprintf( stderr, "karma-replay: tick %d seq %u: %s is not a traced function here\n", E.Tick, E.Seq, E.Label.c_str() );
		kr_problems++;
		return;
	}
	kr_tick = E.Tick;
	KrContext C = { &E, 0 };
	kr_stack.push_back( C );
	Call( E );
	KrContext& Left = kr_stack.back();
	for( ; Left.Next < E.Children.size(); Left.Next++ )
		if( !E.Children[Left.Next]->Done && E.Children[Left.Next]->Label.compare( 0, 9, "cb:Handle" ) && E.Children[Left.Next]->Label.compare( 0, 7, "cb:Show" ) )
		{
			fprintf( stderr, "karma-replay: tick %d: Karma calls back less often than in the trace (%s in %s)\n", E.Tick,
				E.Children[Left.Next]->Label.c_str(), E.Label.c_str() );
			kr_problems++;
			break;
		}
	kr_stack.pop_back();
	// The engine's inline writes into Karma's data (KInitLevelKarma, after the default request's address).
	if( Name == "McdFrameworkGetDefaultRequestPtr" )
	{
		const std::string* R = kr_find( E.Outs, "r" );
		McdRequest* Request = R ? (McdRequest*)kr_map[kr_id( *R )] : NULL;
		if( Request && E.Ins.size() && kr_find( E.Ins, "frame" ) )
		{
			Request->faceNormalsFirst = 1;
			Request->contactMaxCount = 10;
		}
	}
}

static void kr_parse_values( const char* P, std::vector<std::pair<std::string,std::string> >& Out )
{
	while( *P )
	{
		while( *P == ' ' ) P++;
		const char* Start = P;
		while( *P && *P != ' ' ) P++;
		std::string Tok( Start, P - Start );
		size_t Eq = Tok.find( '=' );
		if( Eq != std::string::npos )
			Out.push_back( std::make_pair( Tok.substr( 0, Eq ), Tok.substr( Eq+1 ) ) );
	}
}

// The engine's pool functions (KUtils.cpp's KPoolMalloc*): structures from the heap, no count limit.
static void MEAPI kr_pool_init( MePool* U, int PoolSize, int StructSize, int Alignment )
{
	U->t = MePoolMALLOC;
	U->u.malloc.usedStructs = 0;
	U->u.malloc.poolSize = PoolSize;
	U->u.malloc.structSize = StructSize;
	U->u.malloc.alignment = Alignment;
}
static void MEAPI kr_pool_destroy( MePool* ) {}
static void* MEAPI kr_pool_get( MePool* U )
{
	struct MePoolMalloc* P = &U->u.malloc;
	void* S = P->alignment ? MeMemoryAPI.createAligned( P->structSize, P->alignment ) : MeMemoryAPI.create( P->structSize );
	if( S )
		P->usedStructs++;
	return S;
}
static void MEAPI kr_pool_put( MePool* U, void* S )
{
	struct MePoolMalloc* P = &U->u.malloc;
	if( !S )
		return;
	if( P->alignment )
		MeMemoryAPI.destroyAligned( S );
	else
		MeMemoryAPI.destroy( S );
	if( P->usedStructs > 0 )
		P->usedStructs--;
}
static int MEAPI kr_pool_unused( MePool* U )	{ return U->u.malloc.poolSize - U->u.malloc.usedStructs; }

int main( int argc, char** argv )
{
	if( argc > 1 && !strcmp( argv[1], "--force" ) )
	{
		kr_force = true;
		argv++;
		argc--;
	}
	if( argc != 3 )
	{
		fprintf( stderr, "usage: karma-replay [--force] <trace in> <trace out>\n" );
		return 2;
	}
	FILE* F = fopen( argv[1], "r" );
	if( !F )
	{
		perror( argv[1] );
		return 2;
	}
	static char Line[1<<18];
	size_t Pos = 0;
	while( fgets( Line, sizeof(Line), F ) )
	{
		Pos++;
		size_t N = strlen( Line );
		while( N && (Line[N-1] == '\n' || Line[N-1] == '\r') ) Line[--N] = 0;
		if( !N || Line[0] == '#' )
			continue;
		KrEvent E;
		char Label[4096];
		int Used = 0;
		if( sscanf( Line, "%d %u %4095s %n", &E.Tick, &E.Seq, Label, &Used ) < 3 )
			continue;
		E.Pos = Pos;
		E.Parent = -1;
		E.Done = false;
		std::string L( Label );
		size_t At = L.rfind( '@' );
		if( At != std::string::npos && L[0] != '=' )
			L = L.substr( 0, At );
		while( !L.empty() && L[L.size()-1] == '~' )
			L.erase( L.size()-1 );
		E.Label = L;
		size_t S = 0;
		while( true )
		{
			size_t Bar = L.find( '|', S );
			E.Names.push_back( L.substr( S, Bar == std::string::npos ? std::string::npos : Bar - S ) );
			if( Bar == std::string::npos ) break;
			S = Bar + 1;
		}
		const char* Rest = Line + Used;
		const char* Arrow = strstr( Rest, " ->" );
		std::string In = Arrow ? std::string( Rest, Arrow - Rest ) : std::string( Rest );
		kr_parse_values( In.c_str(), E.Ins );
		if( Arrow )
			kr_parse_values( Arrow + 3, E.Outs );
		if( L == "=fpu" )
			continue;
		kr_events.push_back( E );
	}
	fclose( F );

	// Nesting: an event lies inside another when it began after it (seq) and ended before it (line).
	std::vector<KrEvent*> BySeq;
	for( size_t i = 0; i < kr_events.size(); i++ )
		BySeq.push_back( &kr_events[i] );
	std::sort( BySeq.begin(), BySeq.end(), []( KrEvent* A, KrEvent* B ) { return A->Seq != B->Seq ? A->Seq < B->Seq : A->Pos < B->Pos; } );
	std::vector<KrEvent*> Open, Top;
	for( size_t i = 0; i < BySeq.size(); i++ )
	{
		KrEvent* X = BySeq[i];
		while( !Open.empty() && Open.back()->Pos < X->Pos )
			Open.pop_back();
		if( Open.empty() || X->Label[0] == '=' )
			Top.push_back( X );
		else
			Open.back()->Children.push_back( X );
		if( X->Label[0] != '=' )
			Open.push_back( X );
	}

#if defined(__i386__) && !defined(__SSE2_MATH__)
	// The x87 as the game runs it (SDLLaunch.cpp, and the stock game under Direct3D: 53-bit precision, 0x27f).
	{
		fpu_control_t Cw = 0x27f;
		_FPU_SETCW( Cw );
	}
#endif
	// Pools on the heap, as the engine sets them (KInitGameKarma: no fixed-size pools, so a world made for one body
	// takes a ragdoll's bodies).
	MePoolAPI = MePoolMallocAPI;
	MePoolAPI.init = &kr_pool_init;
	MePoolAPI.destroy = &kr_pool_destroy;
	MePoolAPI.getStruct = &kr_pool_get;
	MePoolAPI.putStruct = &kr_pool_put;
	MePoolAPI.getUnused = &kr_pool_unused;
	KarmaTraceInit( argv[2], &kr_tick );
	for( size_t i = 0; i < Top.size(); i++ )
		kr_exec( *Top[i] );
	fprintf( stderr, "karma-replay: %zu events, %zu top-level, %d problems\n", kr_events.size(), Top.size(), kr_problems );
	return kr_problems ? 1 : 0;
}
