/*=============================================================================
	GlmRefString.cpp: Golem's reference strings (part 1 of the rewrite): names
	kept once in a table and held by index. Written from the stock GlmLib.dll;
	each function names the stock function it is.

	Not written yet, and so the stock DLL's in the hybrid build: the table's
	destructor and its Table* functions, StaticIndexForString, and the
	out-of-line AddReference, RemoveReference and StringForIndex.
=============================================================================*/

#include "GlmLib.h"
#include <string.h>

namespace GLM
{

// The one table (a static of StaticGetGlobalTable in the stock DLL).
GLM_VAR( CGemRefStringTable*, GRefStringTable, 0x1029c170 )

// (Stock 0x100893b0.)
CGemRefStringTable* CGemRefString::StaticGetGlobalTable()
{
	if( !GRefStringTable() )
	{
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CGemRefStringTable) );
		GRefStringTable() = Memory ? GlmConstruct<CGemRefStringTable>( Memory ) : 0;
	}
	return GRefStringTable();
}
GLM_HOOK( 0x100893b0, CGemRefString::StaticGetGlobalTable )

// The entry of an index that is not 0.
static inline CGemRefStringTable::CStringEntry* Entry( CGemRefStringTable* Table, GlmUnsignedLong Index )
{
	return Table->mEntries.mData[Index-1];
}

// One holder more of the name. (Inline in the stock functions; the exported AddReference is the same.)
static inline void Hold( GlmUnsignedLong Index )
{
	CGemRefStringTable* Table = CGemRefString::StaticGetGlobalTable();
	if( Index )
		Entry( Table, Index )->mReferences++;
}

// (Stock 0x100868d0.)
CGemRefString::CGemRefString()
{
	mIndex = 0;
}
GLM_HOOK_SYM( 0x100868d0, "??0CGemRefString@GLM@@QAE@XZ" )

// (Stock 0x100894e0.)
CGemRefString::CGemRefString( GlmUnsignedLong Index )
{
	mIndex = Index;
	Hold( mIndex );
}
GLM_HOOK_SYM( 0x100894e0, "??0CGemRefString@GLM@@QAE@K@Z" )

// (Stock 0x10089510.)
CGemRefString::CGemRefString( const CGemRefString& Other )
{
	mIndex = Other.mIndex;
	Hold( mIndex );
}
GLM_HOOK_SYM( 0x10089510, "??0CGemRefString@GLM@@QAE@ABV01@@Z" )

// (Stock 0x10089540.)
CGemRefString::CGemRefString( const char* Text )
{
	CGemRefStringTable* Table = StaticGetGlobalTable();
	mIndex = (Text && *Text) ? Table->AddEntry( Text )->mIndex + 1 : 0;
	Hold( mIndex );
}
GLM_HOOK_SYM( 0x10089540, "??0CGemRefString@GLM@@QAE@PBD@Z" )

// One holder fewer; the name leaves the table with its last holder. (Inline in the stock functions. A macro,
// because RemoveEntry is the table's private business and only CGemRefString's members may call it.)
#define Release(Index) \
	{ \
		GlmUnsignedLong ReleaseIndex = (Index); \
		CGemRefStringTable* ReleaseTable = StaticGetGlobalTable(); \
		if( ReleaseIndex ) \
		{ \
			CGemRefStringTable::CStringEntry* E = Entry( ReleaseTable, ReleaseIndex ); \
			if( E->mReferences && --E->mReferences==0 ) \
				ReleaseTable->RemoveEntry( E ); \
		} \
	}

// (Stock 0x10089590.)
CGemRefString::~CGemRefString()
{
	Release( mIndex );
}
GLM_HOOK_SYM( 0x10089590, "??1CGemRefString@GLM@@QAE@XZ" )

// The text, never null. (Stock 0x100895c0.)
const char* CGemRefString::operator*() const
{
	GlmUnsignedLong Index = mIndex;
	CGemRefStringTable* Table = StaticGetGlobalTable();
	if( !Index || !Entry( Table, Index )->mText.mData )
		return "";
	return Entry( Table, Index )->mText.mData;
}
GLM_HOOK_SYM( 0x100895c0, "??DCGemRefString@GLM@@QBEPBDXZ" )

// (Stock 0x100895e0.)
CGemRefString& CGemRefString::operator=( GlmUnsignedLong Index )
{
	Release( mIndex );
	mIndex = Index;
	Hold( mIndex );
	return *this;
}
GLM_HOOK_SYM( 0x100895e0, "??4CGemRefString@GLM@@QAEAAV01@K@Z" )

// (Stock 0x10089630.)
CGemRefString& CGemRefString::operator=( const CGemRefString& Other )
{
	Release( mIndex );
	mIndex = Other.mIndex;
	Hold( mIndex );
	return *this;
}
GLM_HOOK_SYM( 0x10089630, "??4CGemRefString@GLM@@QAEAAV01@ABV01@@Z" )

// (Stock 0x10089680.)
CGemRefString& CGemRefString::operator=( const char* Text )
{
	Release( mIndex );
	CGemRefStringTable* Table = StaticGetGlobalTable();
	mIndex = (Text && *Text) ? Table->AddEntry( Text )->mIndex + 1 : 0;
	Hold( mIndex );
	return *this;
}
GLM_HOOK_SYM( 0x10089680, "??4CGemRefString@GLM@@QAEAAV01@PBD@Z" )

//
// The entry of a name, whatever its case, or nothing. An entry found moves to the front of its chain.
// (Stock 0x10087e80.)
//
CGemRefStringTable::CStringEntry* CGemRefStringTable::FindEntry( const char* Text )
{
	CStringEntry* Head = HashHead( STR_Hashi( Text ) );
	for( CStringEntry* E = Head->mPrev; E!=Head; E = E->mPrev )
		if( _stricmp( *E->mText, Text )==0 )
		{
			E->ListLinkAfter( Head );
			return E;
		}
	return 0;
}
GLM_HOOK_SYM( 0x10087e80, "?FindEntry@CGemRefStringTable@GLM@@AAEPAVCStringEntry@12@PBD@Z" )

// An entry with no name, linked to nothing. (Stock 0x10088ba0.)
CGemRefStringTable::CStringEntry::CStringEntry()
{
}
GLM_HOOK_SYM( 0x10088ba0, "??0CStringEntry@CGemRefStringTable@GLM@@QAE@XZ" )

// (Stock 0x10088be0: the text, then out of its list; here the other way round, which comes to the same.)
CGemRefStringTable::CStringEntry::~CStringEntry()
{
	ListUnlink();
}
GLM_HOOK_SYM( 0x10088be0, "??1CStringEntry@CGemRefStringTable@GLM@@QAE@XZ" )

GLM_HOOK( 0x100856e0, TDatArray<CGemRefStringTable::CStringEntry*>::AddUninitialized )

// An empty table. (Stock 0x10089140: the members' constructors.)
CGemRefStringTable::CGemRefStringTable()
{
}
GLM_HOOK_SYM( 0x10089140, "??0CGemRefStringTable@GLM@@QAE@XZ" )

//
// The entry of a name, made when the table has none: an entry whose name went away is used again (it keeps
// its index), else a new one is added. The caller counts the reference. (Stock 0x10089030.)
//
CGemRefStringTable::CStringEntry* CGemRefStringTable::AddEntry( const char* Text )
{
	CStringEntry* E = FindEntry( Text );
	if( !E )
	{
		E = mFree.mPrev;
		if( E==&mFree )
		{
			GlmUnsignedLong Saved = MEM_GetAlloc()->MemGetOption( 1 );
			MEM_GetAlloc()->MemSetOption( 1, 0 );
			void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CStringEntry) );
			E = Memory ? GlmConstruct<CStringEntry>( Memory ) : 0;
			MEM_GetAlloc()->MemSetOption( 1, Saved );
			GlmUnsignedLong Index = mEntries.AddUninitialized( 1 );
			mEntries.mData[Index] = E;
			E->mIndex = Index;
		}
		E->mText = Text;
		E->mReferences = 0;
		E->ListLinkAfter( HashHead( STR_Hashi( Text ) ) );
	}
	return E;
}
GLM_HOOK_SYM( 0x10089030, "?AddEntry@CGemRefStringTable@GLM@@AAEPAVCStringEntry@12@PBD@Z" )

//
// The name of an entry goes away; the entry waits to be used again. (Stock 0x10088580.)
//
void CGemRefStringTable::RemoveEntry( CStringEntry* Entry )
{
	if( Entry )
	{
		Entry->mText = (const char*)0;
		Entry->mReferences = 0;
		Entry->ListLinkAfter( &mFree );
	}
}
GLM_HOOK_SYM( 0x10088580, "?RemoveEntry@CGemRefStringTable@GLM@@AAEXPAVCStringEntry@12@@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
