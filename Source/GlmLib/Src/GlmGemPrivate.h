/*=============================================================================
	GlmGemPrivate.h: what the sources of part 2 (gem objects and files) share
	and nobody else needs: pieces of the library core the stock code has
	inline (string appending and formatting), the stock variables of the
	part, and the stock functions not written yet.
=============================================================================*/

#ifndef _INC_GLMGEMPRIVATE
#define _INC_GLMGEMPRIVATE

#include "GlmLib.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace GLM
{

// Taking a stock function by address (hybrid build) when it is not written yet and not exported.
#define GLM_STOCK(type,address) ((type)GlmStock( address ))

//
// The stock code's walk over an item's children (inline everywhere): from the list's mChildPrev end along mPrev,
// with the next link taken before the current child is used, so that the child may leave the list or be deleted.
// It ends at the list's head, whose object slot is 0.
//
struct FGemChildIterator
{
	TDatTreeItem<RGemTreeItem>*	Link;
	TDatTreeItem<RGemTreeItem>*	Next;
	FGemChildIterator( RGemTreeItem* Item )
	:	Link( Item ? Item->mChildPrev : 0 ), Next( Item ? Item->mChildPrev->mPrev : 0 )
	{}
	operator bool() const { return Link && Link->mObject; }
	RGemTreeItem* operator*() const { return Link->mObject; }
	void operator++() { Link = Next; Next = Next->mPrev; }
};

// Library functions this part calls (the stock DLL's exports; part 1 writes them).
GLM_API const char* DISK_GetFullPath( const char* Name );
GLM_API const char* DISK_GetCurrentFolder();
GLM_API bool DISK_SetCurrentFolder( const char* Folder );
GLM_API bool DISK_FindFiles( const char* Pattern, TDatArray<CDatString>& Names, bool Folders, bool Deep );
GLM_API IFileRead* DISK_OpenFileRead( const char* Name );
GLM_API void WIN_OkBox( const char* Title, char* Fmt, ... );
GLM_API bool WIN_YesNoBox( const char* Title, char* Fmt, ... );
GLM_API RVssDatabase* VSS_CreateDatabase( const char* IniPath, const char* User, const char* Password );
enum EMemOneWayHash { MEMHASH_MD5 = 1 };
GLM_API bool MEM_OneWayHash( EMemOneWayHash Kind, void* Data, GlmUnsignedLong Size, TDatArray<unsigned char>& Result );

} // namespace GLM

#endif
