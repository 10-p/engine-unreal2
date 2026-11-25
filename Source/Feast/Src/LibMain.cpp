/*=============================================================================
	LibMain.cpp: FEAST's client interface: memory and errors.
	Written from LibMain.obj of feast_mtdll.lib (see FeastPrivate.h).
=============================================================================*/

#include "FeastPrivate.h"

namespace FEAST {

/*-----------------------------------------------------------------------------
	The default client.
-----------------------------------------------------------------------------*/

class CLibClient : public ILibClient
{
public:
	virtual void* LibMalloc( unsigned long inSize );
	virtual void* LibRealloc( void* inPtr, unsigned long inNewSize );
	virtual void LibFree( void* inPtr );
	virtual void LibError( const char* inErrorStr );
};

// LibMain.obj: ?LibMalloc@CLibClient@FEAST@@UAEPAXK@Z
void* CLibClient::LibMalloc( unsigned long inSize )
{
	void* Result = malloc( inSize );
	if( !Result )
		LibError( "Out of memory" );
	return Result;
}

// LibMain.obj: ?LibRealloc@CLibClient@FEAST@@UAEPAXPAXK@Z
void* CLibClient::LibRealloc( void* inPtr, unsigned long inNewSize )
{
	void* Result = realloc( inPtr, inNewSize );
	if( !Result )
		LibError( "Out of memory" );
	return Result;
}

// LibMain.obj: ?LibFree@CLibClient@FEAST@@UAEXPAX@Z
void CLibClient::LibFree( void* inPtr )
{
	if( inPtr )
		free( inPtr );
}

// LibMain.obj: ?LibError@CLibClient@FEAST@@UAEXPBD@Z
void CLibClient::LibError( const char* inErrorStr )
{
	printf( "FEAST Error: %s", inErrorStr );
	exit( 1 );
}

// LibMain.obj: ?LIB_GetDefaultClient@FEAST@@YAPAVILibClient@1@XZ
ILibClient* LIB_GetDefaultClient()
{
	static CLibClient sClient;
	return &sClient;
}

// LibMain.obj: ?LIB_GetClientRef@FEAST@@YAAAPAVILibClient@1@XZ
ILibClient*& LIB_GetClientRef()
{
	static ILibClient* spClient = LIB_GetDefaultClient();
	return spClient;
}

/*-----------------------------------------------------------------------------
	Memory.
-----------------------------------------------------------------------------*/

// In front of every block: the client it was allocated with. The stock library keeps the pointer alone (four
// bytes); where pointers are larger the room is 16 bytes, so the block stays aligned as malloc aligned it.
enum { LIB_BLOCK_HEADER = sizeof(void*)==4 ? 4 : 16 };

static inline ILibClient*& LibBlockClient( void* inBlock )
{
	return *(ILibClient**)inBlock;
}

// LibMain.obj: ?LIB_ClientMalloc@FEAST@@YAPAXK@Z
void* LIB_ClientMalloc( unsigned long inSize )
{
	void* Block = LIB_GetClientRef()->LibMalloc( inSize + LIB_BLOCK_HEADER );
	LibBlockClient(Block) = LIB_GetClientRef();
	return (char*)Block + LIB_BLOCK_HEADER;
}

// LibMain.obj: ?LIB_ClientRealloc@FEAST@@YAPAXPAXK@Z
void* LIB_ClientRealloc( void* inPtr, unsigned long inNewSize )
{
	void* Block = (char*)inPtr - LIB_BLOCK_HEADER;
	ILibClient* Client = LibBlockClient(Block);
	Block = Client->LibRealloc( Block, inNewSize + LIB_BLOCK_HEADER );
	LibBlockClient(Block) = Client;
	return (char*)Block + LIB_BLOCK_HEADER;
}

// LibMain.obj: ?LIB_ClientFree@FEAST@@YAXPAX@Z
void LIB_ClientFree( void* inPtr )
{
	if( inPtr )
	{
		void* Block = (char*)inPtr - LIB_BLOCK_HEADER;
		LibBlockClient(Block)->LibFree( Block );
	}
}

/*-----------------------------------------------------------------------------
	Errors.
-----------------------------------------------------------------------------*/

static char GLibVaBuf[4096];

// LibMain.obj: ?LIB_Va@FEAST@@YAPADAAPADPAD@Z
// The stock function takes a reference to its caller's format parameter and reads the caller's other arguments
// from the stack behind it ( vsprintf(buf,inFmt,(va_list)(&inFmt+1)) ): that is how 32-bit x86 passes arguments
// and nothing else does. Kept for that target and for the library's symbols; LIB_Errorf below, its one caller,
// does the same with a va_list. Elsewhere the format is copied without its arguments.
char* LIB_Va( char*& inFmt, char* outBuf )
{
	if( !inFmt )
		return 0;
	if( !outBuf )
		outBuf = GLibVaBuf;
#if defined(_M_IX86) && defined(_MSC_VER)
	vsprintf( outBuf, inFmt, (va_list)(&inFmt + 1) );
#else
	strcpy( outBuf, inFmt );
#endif
	return outBuf;
}

// LibMain.obj: ?LIB_Errorf@FEAST@@YAXPADZZ
void LIB_Errorf( char* inFmt, ... )
{
	char* Text = 0;
	if( inFmt )
	{
		va_list Args;
		va_start( Args, inFmt );
		vsprintf( GLibVaBuf, inFmt, Args );
		va_end( Args );
		Text = GLibVaBuf;
	}
	LIB_GetClientRef()->LibError( Text );
}

/*-----------------------------------------------------------------------------
	The public functions.
-----------------------------------------------------------------------------*/

// LibMain.obj: ?LIB_SetClient@FEAST@@YAPAVILibClient@1@PAV21@@Z
ILibClient* LIB_SetClient( ILibClient* inClient )
{
	ILibClient* Previous = LIB_GetClientRef();
	if( !inClient )
		inClient = LIB_GetDefaultClient();
	LIB_GetClientRef() = inClient;
	return Previous;
}

// LibMain.obj: ?LIB_GetClient@FEAST@@YAPAVILibClient@1@XZ
ILibClient* LIB_GetClient()
{
	return LIB_GetClientRef();
}

// LibMain.obj: ?LIB_GetVersion@FEAST@@YAMXZ
float LIB_GetVersion()
{
	return 1.03f;
}

} // namespace FEAST
