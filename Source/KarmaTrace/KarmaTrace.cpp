/*=============================================================================
	KarmaTrace.cpp: the trace of the calls the engine and Golem make into
	Karma, one source for both builds:

	- the stock DLLs (KT_STOCK: the wine build's Unreal2.exe): the boundary
	  functions are detoured at their stock addresses in Engine.dll and
	  GlmLib.dll (each has its own copy of Karma); a site's first
	  instructions move to a trampoline, its entry jumps through a stub that
	  names the site to the typed hook, which calls the trampoline;
	- the native build (U2_KARMA_TRACE): unreal2-bin is linked with
	  -Wl,--wrap=<fn> for the functions of KarmaTraceWrap.txt.

	The hooks and the sites are generated (KarmaTraceGen.inc,
	tools/test/karma-trace/gen.py). Only the outermost call is logged (a
	depth count: Karma's own calls are not); a callback the engine registers
	is wrapped, and the engine's calls inside it are logged again. A line:

		<tick> <seq> <function>[@E|@G] <name>=<value>... -> <name>=<value>...

	values: #<id> a handle (ids in first-seen order, +#<id> a new one at a
	create), an integer, a float as C's %a (exact), several floats joined by
	commas, a string in quotes. After every MdtWorldStep a "=body" line per
	body of that world gives its position, quaternion, velocities and
	whether it is enabled. tools/test/karma-trace/compare.py compares two.
=============================================================================*/

#if defined(_WIN32)
#define KT_STOCK 1
#pragma pack(push,8)
#include <windows.h>
#pragma pack(pop)
#else
#define KT_STOCK 0
#include <pthread.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "KarmaTrace.h"

#include "MePrecision.h"
#include "MeMessage.h"
#include "MeDict.h"
#include "Mdt.h"
#include "Mcd.h"
#include "McdPrimitives.h"
#include "McdConvexMesh.h"
#include "Mst.h"
#include "MeAssetDB.h"
#include "MeAssetFactory.h"

#if KT_STOCK
#define KT_CDECL __cdecl
#else
#define KT_CDECL
#endif

typedef unsigned int KtU32;

/*-----------------------------------------------------------------------------
	State.
-----------------------------------------------------------------------------*/

static FILE*		kt_file;
static int			kt_on;
static int			kt_depth;
static unsigned		kt_seq;
static const int*	kt_tick;
static int			kt_last_tick = -2;
static unsigned		kt_cw = 0xffffffffu, kt_mxcsr = 0xffffffffu;
#if KT_STOCK
static DWORD		kt_thread;
static volatile int	kt_site;		// written by a site's stub just before its hook runs
#else
static pthread_t	kt_thread;
#endif

static int kt_main_thread()
{
#if KT_STOCK
	return GetCurrentThreadId() == kt_thread;
#else
	return pthread_equal( pthread_self(), kt_thread );
#endif
}

struct KtSite
{
	char			Dll;			// 'E' Engine.dll, 'G' GlmLib.dll
	KtU32			Rva;
	unsigned char	Count;			// bytes moved to the trampoline (whole instructions, at least 5)
	unsigned short	Moved;			// bit k: byte k is part of an absolute address the loader relocates
	unsigned char	Bytes[16];		// what they must be
	signed char		Rel32;			// offset of a call/jmp rel32 among them, or -1
	short			Fn;
	const char*		Label;			// the SDK names of the address ('|' between folded names, '~': placed)
	void*			Tramp;
};
struct KtUtil
{
	const char*		Name;
	char			Dll;
	KtU32			Rva;
};

/*-----------------------------------------------------------------------------
	Handles: stable ids in first-seen order (a fresh one at a create).
-----------------------------------------------------------------------------*/

#define KT_HBITS 18
#define KT_HSIZE (1<<KT_HBITS)
struct KtHandle { const void* P; int Id; };
static KtHandle kt_handles[KT_HSIZE];
static int kt_next_id = 1;

static KtHandle* kt_hslot( const void* P )
{
	size_t h = ((size_t)P >> 3) * 2654435761u;
	for( KtU32 i = (KtU32)(h >> 7) & (KT_HSIZE-1); ; i = (i+1) & (KT_HSIZE-1) )
		if( kt_handles[i].P == P || !kt_handles[i].P )
			return &kt_handles[i];
}
static int kt_hid( const void* P, int Fresh )
{
	if( !P )
		return 0;
	KtHandle* H = kt_hslot( P );
	if( !H->P || H->Id <= 0 || Fresh )
	{
		H->P = P;
		H->Id = kt_next_id++;
	}
	return H->Id;
}
static void kt_retire( const void* P )
{
	if( P )
	{
		KtHandle* H = kt_hslot( P );
		if( H->P )
			H->Id = -1;
	}
}

/*-----------------------------------------------------------------------------
	Lines.
-----------------------------------------------------------------------------*/

#define KT_NEST 8
#define KT_LINE (1<<17)
static char kt_bufs[KT_NEST][KT_LINE];
static int kt_nest;

struct KtLine
{
	char* P;
	char* End;
	char* Buf;
	int Log;
};

static void kt_put( KtLine& L, const char* S )
{
	while( *S && L.P < L.End )
		*L.P++ = *S++;
}
static void kt_putn( KtLine& L, const char* S, int N )
{
	while( N-- > 0 && L.P < L.End )
		*L.P++ = *S++;
}
static void kt_putu( KtLine& L, unsigned long long V )
{
	char T[24]; int N = 0;
	do { T[N++] = (char)('0' + V % 10); V /= 10; } while( V );
	while( N-- && L.P < L.End )
		*L.P++ = T[N];
}
static void kt_putd( KtLine& L, long long V )
{
	if( V < 0 ) { kt_put( L, "-" ); kt_putu( L, (unsigned long long)-V ); }
	else kt_putu( L, (unsigned long long)V );
}
static void kt_puthex( KtLine& L, KtU32 V, int Digits )
{
	static const char H[] = "0123456789abcdef";
	for( int i = Digits-1; i >= 0; i-- )
		if( L.P < L.End )
			*L.P++ = H[(V >> (i*4)) & 15];
}

// A float as C's %a prints it (as a double: the same text on every C library).
static void kt_putf( KtLine& L, MeReal F )
{
	KtU32 B;
	memcpy( &B, &F, 4 );
	int Sign = B >> 31, Exp = (B >> 23) & 0xff;
	KtU32 Man = B & 0x7fffff;
	if( Sign ) kt_put( L, "-" );
	if( Exp == 0xff )
	{
		if( Man ) { kt_put( L, "nan:" ); kt_puthex( L, Man, 6 ); }
		else kt_put( L, "inf" );
		return;
	}
	if( !Exp && !Man ) { kt_put( L, "0x0p+0" ); return; }
	int E;
	if( !Exp )
	{
		// subnormal: normalise
		E = -126;
		while( !(Man & 0x800000) ) { Man <<= 1; E--; }
		Man &= 0x7fffff;
	}
	else
		E = Exp - 127;
	KtU32 M = Man << 1;		// 24 bits, 6 hex digits
	int Digits = 6;
	while( Digits && !(M & 0xf) ) { M >>= 4; Digits--; }
	kt_put( L, "0x1" );
	if( Digits ) { kt_put( L, "." ); kt_puthex( L, M, Digits ); }
	kt_put( L, E < 0 ? "p-" : "p+" );
	kt_putu( L, (unsigned)(E < 0 ? -E : E) );
}

static void kt_name( KtLine& L, const char* Name )
{
	kt_put( L, " " );
	kt_put( L, Name );
	kt_put( L, "=" );
}
static void kt_f( KtLine& L, const char* Name, MeReal V )			{ kt_name( L, Name ); kt_putf( L, V ); }
static void kt_i( KtLine& L, const char* Name, long V )				{ kt_name( L, Name ); kt_putd( L, V ); }
static void kt_h( KtLine& L, const char* Name, const void* P )		{ kt_name( L, Name ); kt_put( L, "#" ); kt_putd( L, kt_hid( P, 0 ) ); }
static void kt_hn( KtLine& L, const char* Name, const void* P )		{ kt_name( L, Name ); kt_put( L, P ? "+#" : "#" ); kt_putd( L, kt_hid( P, 1 ) ); }
static void kt_fa( KtLine& L, const char* Name, const MeReal* V, int N )
{
	kt_name( L, Name );
	if( !V ) { kt_put( L, "null" ); return; }
	for( int i = 0; i < N; i++ )
	{
		if( i ) kt_put( L, "," );
		kt_putf( L, V[i] );
	}
}
static void kt_s( KtLine& L, const char* Name, const char* S )
{
	kt_name( L, Name );
	if( !S ) { kt_put( L, "null" ); return; }
	kt_put( L, "\"" );
	for( ; *S && L.P < L.End - 8; S++ )
	{
		unsigned char C = (unsigned char)*S;
		if( C == '"' || C == '\\' ) { kt_put( L, "\\" ); kt_putn( L, S, 1 ); }
		else if( C < 32 || C > 126 ) { kt_put( L, "\\x" ); kt_puthex( L, C, 2 ); }
		else kt_putn( L, S, 1 );
	}
	kt_put( L, "\"" );
}
static void kt_sep( KtLine& L )	{ kt_put( L, " ->" ); }

static void kt_write( const char* S, size_t N )
{
	if( kt_file )
		fwrite( S, 1, N, kt_file );
}

// The x87 control word (and SSE's MXCSR natively) whenever it changes: what the floats were computed under.
static void kt_fpu_check()
{
#if defined(__i386__) || defined(_M_IX86)
	unsigned short Cw;
	__asm__ __volatile__( "fnstcw %0" : "=m"(Cw) );
	if( Cw != kt_cw )
	{
		kt_cw = Cw;
		char T[96];
		int N = snprintf( T, sizeof(T), "%d %u =fpu x87cw=0x%04x\n", kt_tick ? *kt_tick : -1, kt_seq, (unsigned)Cw );
		kt_write( T, N );
	}
#endif
#if !KT_STOCK && (defined(__SSE__) || defined(__x86_64__))
	unsigned Mx;
	__asm__ __volatile__( "stmxcsr %0" : "=m"(Mx) );
	Mx &= ~0x3fu;		// (the control bits, not the exception flags)
	if( Mx != kt_mxcsr )
	{
		kt_mxcsr = Mx;
		char T[96];
		int N = snprintf( T, sizeof(T), "%d %u =fpu mxcsr=0x%04x\n", kt_tick ? *kt_tick : -1, kt_seq, Mx );
		kt_write( T, N );
	}
#endif
}

static int kt_begin_label( KtLine& L, const char* Label, char Dll )
{
	L.Log = 0;
	if( !kt_on || kt_depth || kt_nest >= KT_NEST || !kt_main_thread() )
		return 0;
	int Tick = kt_tick ? *kt_tick : -1;
	if( Tick != kt_last_tick )
	{
		kt_last_tick = Tick;
		if( kt_file )
			fflush( kt_file );
	}
	kt_fpu_check();
	L.Buf = L.P = kt_bufs[kt_nest++];
	L.End = L.Buf + KT_LINE - 2;
	L.Log = 1;
	kt_putd( L, Tick );
	kt_put( L, " " );
	kt_putu( L, ++kt_seq );
	kt_put( L, " " );
	kt_put( L, Label );
	if( Dll )
	{
		char D[3] = { '@', Dll, 0 };
		kt_put( L, D );
	}
	return 1;
}
static void kt_end( KtLine& L )
{
	if( !L.Log )
		return;
	*L.P++ = '\n';
	kt_write( L.Buf, L.P - L.Buf );
	kt_nest--;
	L.Log = 0;
}

/*-----------------------------------------------------------------------------
	Bodies: their state after each step of their world.
-----------------------------------------------------------------------------*/

typedef void (MEAPI *KtGetV)( const MdtBodyID, MeReal* );
typedef MeBool (MEAPI *KtIsEnabled)( const MdtBodyID );
typedef MdtWorldID (MEAPI *KtGetWorld)( const MdtBodyID );
static KtGetV kt_get_pos, kt_get_quat, kt_get_lin, kt_get_ang;
static KtIsEnabled kt_is_enabled;
static KtGetWorld kt_get_world;

static void** kt_bodies;
static int kt_nbodies, kt_maxbodies;

static void kt_body_add( void* B )
{
	if( !B )
		return;
	if( kt_nbodies == kt_maxbodies )
	{
		kt_maxbodies = kt_maxbodies ? kt_maxbodies*2 : 256;
		kt_bodies = (void**)realloc( kt_bodies, kt_maxbodies * sizeof(void*) );
	}
	kt_bodies[kt_nbodies++] = B;
}
static void kt_body_remove( void* B )
{
	for( int i = 0; i < kt_nbodies; i++ )
		if( kt_bodies[i] == B )
		{
			memmove( kt_bodies+i, kt_bodies+i+1, (kt_nbodies-i-1) * sizeof(void*) );
			kt_nbodies--;
			return;
		}
}
static void kt_snapshot( void* World )
{
	if( !kt_get_pos || !kt_get_world )
		return;
	kt_depth++;
	for( int i = 0; i < kt_nbodies; i++ )
	{
		MdtBodyID B = (MdtBodyID)kt_bodies[i];
		if( kt_get_world( B ) != (MdtWorldID)World )
			continue;
		MeReal P[3], Q[4], V[3], W[3];
		kt_get_pos( B, P );
		kt_get_quat( B, Q );
		kt_get_lin( B, V );
		kt_get_ang( B, W );
		int En = kt_is_enabled( B );
		kt_depth--;
		KtLine L;
		if( kt_begin_label( L, "=body", 0 ) )
		{
			kt_h( L, "b", B );
			kt_fa( L, "pos", P, 3 );
			kt_fa( L, "q", Q, 4 );
			kt_fa( L, "v", V, 3 );
			kt_fa( L, "w", W, 3 );
			kt_i( L, "en", En );
			kt_end( L );
		}
		kt_depth++;
	}
	kt_depth--;
}

/*-----------------------------------------------------------------------------
	Callbacks the engine gives Karma, and Karma functions it gets back.
-----------------------------------------------------------------------------*/

// A callback runs engine code: its own calls into Karma are the engine's again.
struct KtCb
{
	int Depth;
	int Main;
};
static void kt_cb_enter( KtCb& C )
{
	C.Main = kt_main_thread();
	C.Depth = kt_depth;
	if( C.Main )
		kt_depth = 0;
}
static void kt_cb_leave( KtCb& C )
{
	if( C.Main )
		kt_depth = C.Depth;
}

#define KT_SLOTS(X) X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15)
#define KT_NSLOTS 16

// A table of thunks per callback type; slot i calls kt_cb_<T>_call(i, ...).
#define KT_CB_TABLE(T) \
	static void* const kt_cb_##T##_thunk[KT_NSLOTS] = { KT_SLOTS(KT_CB_THUNK_PTR_##T) }; \
	static void* kt_cb_##T##_wrap( void* F ) \
	{ \
		if( !F ) return F; \
		for( int i = 0; i < KT_NSLOTS; i++ ) \
			if( kt_cb_##T##_thunk[i] == F || kt_cb_##T##_orig[i] == F ) \
				return kt_cb_##T##_thunk[i]; \
		for( int i = 0; i < KT_NSLOTS; i++ ) \
			if( !kt_cb_##T##_orig[i] ) \
			{ \
				kt_cb_##T##_orig[i] = F; \
				return kt_cb_##T##_thunk[i]; \
			} \
		return F; \
	}

static void* kt_cb_PerContact_orig[KT_NSLOTS];
static void* kt_cb_TriList_orig[KT_NSLOTS];
static void* kt_cb_Handler_orig[KT_NSLOTS];
static void* kt_cb_Show_orig[KT_NSLOTS];
static void* kt_cb_LineSeg_orig[KT_NSLOTS];

// Contacts: MstBridgeSetPerContactCB.
static MeBool kt_cb_PerContact_call( int Slot, McdIntersectResult* Result, McdContact* ColC, MdtContactID DynC )
{
	MstPerContactCBPtr F = (MstPerContactCBPtr)kt_cb_PerContact_orig[Slot];
	KtCb C;
	kt_cb_enter( C );
	KtLine L;
	char Label[32];
	snprintf( Label, sizeof(Label), "cb:PerContact.%d", Slot );
	if( kt_begin_label( L, Label, 0 ) )
	{
		kt_hn( L, "pair", Result ? Result->pair : 0 );
		if( Result )
		{
			kt_i( L, "count", Result->contactCount );
			kt_i( L, "touch", Result->touch );
			kt_fa( L, "rnormal", Result->normal, 3 );
		}
		if( ColC )
		{
			kt_fa( L, "pos", ColC->position, 3 );
			kt_fa( L, "normal", ColC->normal, 3 );
			kt_f( L, "sep", ColC->separation );
			kt_i( L, "dims", ColC->dims );
		}
		kt_hn( L, "dynC", DynC );
	}
	MeBool R = F( Result, ColC, DynC );
	if( L.Log )
	{
		kt_sep( L );
		kt_i( L, "r", R );
		kt_end( L );
	}
	kt_cb_leave( C );
	return R;
}
#define KT_CB_THUNK_PerContact(i) static MeBool MEAPI kt_cb_PerContact_##i( McdIntersectResult* A, McdContact* B, MdtContactID C ) { return kt_cb_PerContact_call( i, A, B, C ); }
KT_SLOTS(KT_CB_THUNK_PerContact)
#define KT_CB_THUNK_PTR_PerContact(i) (void*)&kt_cb_PerContact_##i,
KT_CB_TABLE(PerContact)

// The level's triangles: McdTriangleListCreate's generator.
static int kt_cb_TriList_call( int Slot, McdModelPair* Pair, McdUserTriangle* Tris, MeReal* Pos, MeReal Radius, int Max )
{
	McdTriangleListFnPtr F = (McdTriangleListFnPtr)kt_cb_TriList_orig[Slot];
	KtCb C;
	kt_cb_enter( C );
	KtLine L;
	char Label[32];
	snprintf( Label, sizeof(Label), "cb:TriList.%d", Slot );
	if( kt_begin_label( L, Label, 0 ) )
	{
		kt_hn( L, "pair", Pair );
		kt_fa( L, "pos", Pos, 3 );
		kt_f( L, "radius", Radius );
		kt_i( L, "max", Max );
	}
	int R = F( Pair, Tris, Pos, Radius, Max );
	if( L.Log )
	{
		kt_sep( L );
		kt_i( L, "r", R );
		for( int i = 0; Tris && i < R && i < Max; i++ )
		{
			char N[16];
			snprintf( N, sizeof(N), "t%d", i );
			kt_name( L, N );
			for( int v = 0; v < 3; v++ )
				for( int k = 0; k < 3; k++ )
				{
					if( v || k ) kt_put( L, "," );
					if( Tris[i].vertices[v] ) kt_putf( L, (*Tris[i].vertices[v])[k] ); else kt_put( L, "null" );
				}
			for( int k = 0; k < 3; k++ )
			{
				kt_put( L, "," );
				if( Tris[i].normal ) kt_putf( L, (*Tris[i].normal)[k] ); else kt_put( L, "null" );
			}
			kt_put( L, ",f" );
			kt_putd( L, (int)Tris[i].flags );
		}
		kt_end( L );
	}
	kt_cb_leave( C );
	return R;
}
#define KT_CB_THUNK_TriList(i) static int MEAPI kt_cb_TriList_##i( McdModelPair* A, McdUserTriangle* B, MeVector3 P, MeReal R, int M ) { return kt_cb_TriList_call( i, A, B, P, R, M ); }
KT_SLOTS(KT_CB_THUNK_TriList)
#define KT_CB_THUNK_PTR_TriList(i) (void*)&kt_cb_TriList_##i,
KT_CB_TABLE(TriList)

// Karma's messages: MeSet*Handler (a format and its arguments) and MeSet*Show (the text).
static void kt_cb_Handler_call( int Slot, int Level, const char* Format, va_list Ap )
{
	MeHandler F = (MeHandler)kt_cb_Handler_orig[Slot];
	KtCb C;
	kt_cb_enter( C );
	KtLine L;
	char Label[32];
	snprintf( Label, sizeof(Label), "cb:Handler.%d", Slot );
	if( kt_begin_label( L, Label, 0 ) )
	{
		char Text[1024];
		va_list Copy;
		va_copy( Copy, Ap );
#if KT_STOCK
		_vsnprintf( Text, sizeof(Text)-1, Format, Copy );
		Text[sizeof(Text)-1] = 0;
#else
		vsnprintf( Text, sizeof(Text), Format, Copy );
#endif
		va_end( Copy );
		kt_i( L, "level", Level );
		kt_s( L, "format", Format );
		kt_s( L, "text", Text );
		kt_end( L );
	}
	F( Level, Format, Ap );
	kt_cb_leave( C );
}
#define KT_CB_THUNK_Handler(i) static void MEAPI kt_cb_Handler_##i( const int A, const char* const B, va_list C ) { kt_cb_Handler_call( i, A, B, C ); }
KT_SLOTS(KT_CB_THUNK_Handler)
#define KT_CB_THUNK_PTR_Handler(i) (void*)&kt_cb_Handler_##i,
KT_CB_TABLE(Handler)

static void kt_cb_Show_call( int Slot, int Level, const char* Text )
{
	MeShow F = (MeShow)kt_cb_Show_orig[Slot];
	KtCb C;
	kt_cb_enter( C );
	KtLine L;
	char Label[32];
	snprintf( Label, sizeof(Label), "cb:Show.%d", Slot );
	if( kt_begin_label( L, Label, 0 ) )
	{
		kt_i( L, "level", Level );
		kt_s( L, "text", Text );
		kt_end( L );
	}
	F( Level, Text );
	kt_cb_leave( C );
}
#define KT_CB_THUNK_Show(i) static void MEAPI kt_cb_Show_##i( const int A, const char* const B ) { kt_cb_Show_call( i, A, B ); }
KT_SLOTS(KT_CB_THUNK_Show)
#define KT_CB_THUNK_PTR_Show(i) (void*)&kt_cb_Show_##i,
KT_CB_TABLE(Show)

// A geometry's line check, which McdGeometryGetLineSegIntersectFnPtr hands the engine: Karma's code, called by the
// engine through the pointer.
static int kt_fn_LineSeg_call( int Slot, const McdModelID Cm, MeReal* const Orig, MeReal* const Dest, McdLineSegIntersectResult* Out )
{
	McdLineSegIntersectFnPtr F = (McdLineSegIntersectFnPtr)kt_cb_LineSeg_orig[Slot];
	KtLine L;
	char Label[32];
	snprintf( Label, sizeof(Label), "fn:LineSeg.%d", Slot );
	if( !kt_begin_label( L, Label, 0 ) )
		return F( Cm, Orig, Dest, Out );
	kt_h( L, "cm", Cm );
	kt_fa( L, "orig", Orig, 3 );
	kt_fa( L, "dest", Dest, 3 );
	kt_depth++;
	int R = F( Cm, Orig, Dest, Out );
	kt_depth--;
	kt_sep( L );
	kt_i( L, "r", R );
	if( R && Out )
	{
		kt_h( L, "model", Out->model );
		kt_fa( L, "position", Out->position, 3 );
		kt_fa( L, "normal", Out->normal, 3 );
		kt_f( L, "distance", Out->distance );
	}
	kt_end( L );
	return R;
}
#define KT_CB_THUNK_LineSeg(i) static int MEAPI kt_fn_LineSeg_##i( const McdModelID A, MeReal* const B, MeReal* const C, McdLineSegIntersectResult* D ) { return kt_fn_LineSeg_call( i, A, B, C, D ); }
KT_SLOTS(KT_CB_THUNK_LineSeg)
#define KT_CB_THUNK_PTR_LineSeg(i) (void*)&kt_fn_LineSeg_##i,
KT_CB_TABLE(LineSeg)
static void* kt_fn_LineSeg_wrap( void* F ) { return kt_cb_LineSeg_wrap( F ); }

/*-----------------------------------------------------------------------------
	The hooks (generated).
-----------------------------------------------------------------------------*/

#if KT_STOCK
#define KT_DEF(Ret,Conv,Name,Params)	typedef Ret (Conv *kt_t_##Name) Params; static Ret Conv kt_hook_##Name Params
#define KT_REAL(Name)					((kt_t_##Name)kt_sites[site].Tramp)
#define KT_SITE(Name)					const int site = kt_site
#define kt_begin(L,Site)				kt_begin_label( L, kt_sites[Site].Label, kt_sites[Site].Dll )
#else
#define KT_DEF(Ret,Conv,Name,Params)	extern "C" Ret Conv __real_##Name Params; extern "C" Ret Conv __wrap_##Name Params
#define KT_REAL(Name)					__real_##Name
#define KT_SITE(Name)					const int site = KT_FN_##Name
#define kt_begin(L,Site)				kt_begin_label( L, kt_fn_names[Site], 0 )
#endif

#include "KarmaTraceGen.inc"

/*-----------------------------------------------------------------------------
	Start.
-----------------------------------------------------------------------------*/

#if KT_STOCK

static int kt_install()
{
	HMODULE Engine = GetModuleHandleA( "Engine.dll" ), Glm = GetModuleHandleA( "GlmLib.dll" );
	unsigned char* Mem = (unsigned char*)VirtualAlloc( NULL, KT_NSITES * 64, MEM_COMMIT|MEM_RESERVE, PAGE_EXECUTE_READWRITE );
	if( !Mem )
		return 0;
	int Done = 0;
	for( int i = 0; i < KT_NSITES; i++ )
	{
		KtSite& S = kt_sites[i];
		HMODULE Base = S.Dll == 'E' ? Engine : Glm;
		if( !Base )
			continue;
		unsigned char* At = (unsigned char*)Base + S.Rva;
		char T[256];
		int Same = 1;
		for( int k = 0; k < S.Count; k++ )
			if( !(S.Moved & (1 << k)) && At[k] != S.Bytes[k] )
				Same = 0;
		if( !Same )
		{
			int N = snprintf( T, sizeof(T), "# skipped %s@%c +0x%06x: not the stock bytes\n", S.Label, S.Dll, S.Rva );
			kt_write( T, N );
			continue;
		}
		unsigned char* Stub = Mem + i*64;
		unsigned char* Tramp = Stub + 16;
		// stub: mov dword [kt_site], i; jmp hook
		Stub[0] = 0xc7; Stub[1] = 0x05;
		*(KtU32*)(Stub+2) = (KtU32)(size_t)&kt_site;
		*(KtU32*)(Stub+6) = (KtU32)i;
		Stub[10] = 0xe9;
		*(KtU32*)(Stub+11) = (KtU32)((unsigned char*)kt_fn_hook[S.Fn] - (Stub+15));
		// trampoline: the first instructions, then back
		memcpy( Tramp, At, S.Count );
		if( S.Rel32 >= 0 )
		{
			unsigned char* Target = At + S.Rel32 + 5 + *(int*)(At + S.Rel32 + 1);
			*(int*)(Tramp + S.Rel32 + 1) = (int)(Target - (Tramp + S.Rel32 + 5));
		}
		Tramp[S.Count] = 0xe9;
		*(int*)(Tramp + S.Count + 1) = (int)((At + S.Count) - (Tramp + S.Count + 5));
		S.Tramp = Tramp;
		// the site: jmp stub
		DWORD Old;
		if( !VirtualProtect( At, 5, PAGE_EXECUTE_READWRITE, &Old ) )
			continue;
		At[0] = 0xe9;
		*(int*)(At+1) = (int)(Stub - (At+5));
		VirtualProtect( At, 5, Old, &Old );
		Done++;
	}
	FlushInstructionCache( GetCurrentProcess(), NULL, 0 );
	// The utilities: GlmLib.dll's copy of the body getters.
	for( size_t i = 0; i < sizeof(kt_util_stock)/sizeof(kt_util_stock[0]); i++ )
	{
		HMODULE Base = kt_util_stock[i].Dll == 'E' ? Engine : Glm;
		if( !Base )
			continue;
		void* F = (unsigned char*)Base + kt_util_stock[i].Rva;
		const char* N = kt_util_stock[i].Name;
		if( !strcmp( N, "MdtBodyGetPosition" ) )			kt_get_pos = (KtGetV)F;
		else if( !strcmp( N, "MdtBodyGetQuaternion" ) )		kt_get_quat = (KtGetV)F;
		else if( !strcmp( N, "MdtBodyGetLinearVelocity" ) )	kt_get_lin = (KtGetV)F;
		else if( !strcmp( N, "MdtBodyGetAngularVelocity" ) )	kt_get_ang = (KtGetV)F;
		else if( !strcmp( N, "MdtBodyIsEnabled" ) )			kt_is_enabled = (KtIsEnabled)F;
		else if( !strcmp( N, "MdtBodyGetWorld" ) )			kt_get_world = (KtGetWorld)F;
	}
	return Done;
}

#else

static int kt_install()
{
	kt_get_pos = (KtGetV)&MdtBodyGetPosition;
	kt_get_quat = (KtGetV)&MdtBodyGetQuaternion;
	kt_get_lin = (KtGetV)&MdtBodyGetLinearVelocity;
	kt_get_ang = (KtGetV)&MdtBodyGetAngularVelocity;
	kt_is_enabled = (KtIsEnabled)&MdtBodyIsEnabled;
	kt_get_world = (KtGetWorld)&MdtBodyGetWorld;
	return KT_NFN;
}

#endif

static void kt_atexit()
{
	if( kt_file )
	{
		kt_on = 0;
		fclose( kt_file );
		kt_file = NULL;
	}
}

extern "C" int KarmaTraceInit( const char* File, const int* Tick )
{
	if( kt_file || !File || !*File )
		return 0;
	kt_file = fopen( File, "wb" );
	if( !kt_file )
		return 0;
	setvbuf( kt_file, NULL, _IOFBF, 1<<20 );
#if KT_STOCK
	kt_thread = GetCurrentThreadId();
#else
	kt_thread = pthread_self();
#endif
	kt_tick = Tick;
	char T[256];
	int N = snprintf( T, sizeof(T), "# karmatrace %s ptr=%d functions=%d\n", KT_STOCK ? "stock" : "native", (int)sizeof(void*), KT_NFN );
	kt_write( T, N );
	int Done = kt_install();
	N = snprintf( T, sizeof(T), "# traced %d\n", Done );
	kt_write( T, N );
	atexit( kt_atexit );
	kt_on = 1;
	return Done;
}
