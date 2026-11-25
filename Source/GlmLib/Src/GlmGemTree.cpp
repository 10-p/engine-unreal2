/*=============================================================================
	GlmGemTree.cpp: Golem's workspace tree (part 2 of the rewrite): tree
	items and folders, and GEM_Init/GEM_Shutdown. Written from the stock
	GlmLib.dll; each function names the stock function it is. The workspace
	itself is in GlmGemWorkspace.cpp.

	Not written: RGemImageList (the editor tree view's images; the stock
	DLL's, through its exports).
=============================================================================*/

#include "GlmGemPrivate.h"

namespace GLM
{

// The image list of the editor's tree view (window system: stays the stock DLL's).
class RGemImageList
{
public:
	static RGemImageList* StaticGetInstance();
	virtual void RetailSlot0();
	virtual void RetailSlot1();
	virtual ~RGemImageList();
	GLM_DATA static RGemImageList* sInstance;
};
#if !U2_STOCK_ABI && !GLM_HYBRID
RGemImageList* RGemImageList::sInstance = 0;	// (natively never made: no editor; the DLL has it from its generated stubs)
#endif

/*-----------------------------------------------------------------------------
	GEM_.
-----------------------------------------------------------------------------*/

// (Stock 0x100a4740: nothing.)
void GEM_Init()
{
}
GLM_HOOK( 0x100a4740, GEM_Init )

// (Stock 0x100a4750.)
void GEM_Shutdown()
{
	if( RGemImageList::sInstance )
	{
		delete RGemImageList::sInstance;
		RGemImageList::sInstance = 0;
	}
}
GLM_HOOK( 0x100a4750, GEM_Shutdown )

/*-----------------------------------------------------------------------------
	RGemTreeItem.
-----------------------------------------------------------------------------*/

// (Stock 0x100a6980.)
RGemTreeItem::RGemTreeItem()
:	TDatTreeItem<RGemTreeItem>( 0 )
{
}
GLM_HOOK_SYM( 0x100a6980, "??0RGemTreeItem@GLM@@QAE@XZ" )

//
// Its children are deleted (from the end of the list), then it leaves its parent. (Stock 0x100ab400.)
//
RGemTreeItem::~RGemTreeItem()
{
	TDatTreeItem<RGemTreeItem>* Link = mChildPrev;
	TDatTreeItem<RGemTreeItem>* Next = Link->mPrev;
	while( Link && Link->mObject )
	{
		delete Link->mObject;
		Link = Next;
		Next = Next->mPrev;
	}
	GemItemSetParent( 0 );
}
GLM_HOOK_SYM( 0x100ab400, "??1RGemTreeItem@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x10086bf0, "??_GRGemTreeItem@GLM@@UAEPAXI@Z" )

// (Stock 0x10086b00: always the size of a tree item, zeroed.)
void* RGemTreeItem::operator new( unsigned int Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemTreeItem) );
	memset( Memory, 0, sizeof(RGemTreeItem) );
	return Memory;
}
GLM_HOOK_SYM( 0x10086b00, "??2RGemTreeItem@GLM@@SAPAXI@Z" )

// (Stock 0x10086b20.)
void RGemTreeItem::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
GLM_HOOK_SYM( 0x10086b20, "??3RGemTreeItem@GLM@@SAXPAX@Z" )

// (Stock 0x10086af0: a tree item as such is not made.)
RGemTreeItem* RGemTreeItem::StaticNew()
{
	return 0;
}

// (Stock 0x10086b40.)
unsigned long RGemTreeItem::StaticGetClassFlags()
{
	return 0;
}

// (Stock 0x10086b50: nothing.)
void RGemTreeItem::StaticClassInit()
{
}

// (Stock 0x1008af30; GetClass, 0x1008b290, is the same code.)
RClass* RGemTreeItem::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RGemTreeItem", RObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RObject::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x1008af30, RGemTreeItem::StaticGetClass )

RClass* RGemTreeItem::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b290, "?GetClass@RGemTreeItem@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x10086b90: nothing.)
void RGemTreeItem::RefPtrOwnerPtrModified()
{
}
GLM_HOOK_SYM( 0x10086b90, "?RefPtrOwnerPtrModified@RGemTreeItem@GLM@@UAEXXZ" )

// (Stock 0x10071d50, RObject's, shared by the linker with every function that returns an empty string.)
CDatString RGemTreeItem::RefPtrOwnerGetName()
{
	return CDatString();
}

// (Stock 0x10089760.)
const char* RGemTreeItem::GemItemGetName()
{
	return *mName;
}
GLM_HOOK_SYM( 0x10089760, "?GemItemGetName@RGemTreeItem@GLM@@UAEPBDXZ" )

// (Stock 0x10086b60.)
const CGemRefString& RGemTreeItem::GemItemGetNameRef()
{
	return mName;
}
GLM_HOOK_SYM( 0x10086b60, "?GemItemGetNameRef@RGemTreeItem@GLM@@UAEABVCGemRefString@2@XZ" )

// (Stock 0x100a8d80.)
void RGemTreeItem::GemItemSetName( const CGemRefString& Name )
{
	mName = Name;
	GemItemPostEvent( GEMITEM_Renamed );
}
GLM_HOOK_SYM( 0x100a8d80, "?GemItemSetName@RGemTreeItem@GLM@@UAEXABVCGemRefString@2@@Z" )

//
// The name with the names of the folders above, separated by backslashes (Disk: as the workspace folder gives
// its own, its path on disk). (Stock 0x100a6350.)
//
CDatString RGemTreeItem::GemItemGetFullName( bool Disk )
{
	CDatString Name;
	Name = GemItemGetName();
	if( mParent )
	{
		CDatString Path = mParent->GemItemGetFullName( Disk );
		if( Path.mCount!=0 && Path.mCount-1!=0 )
			Name = *(Path + "\\" + Name);
	}
	return Name;
}
GLM_HOOK_SYM( 0x100a6350, "?GemItemGetFullName@RGemTreeItem@GLM@@UAE?AVCDatString@2@_N@Z" )

// (Stock 0x10086b70.)
bool RGemTreeItem::GemItemGetModified()
{
	return false;
}
GLM_HOOK_SYM( 0x10086b70, "?GemItemGetModified@RGemTreeItem@GLM@@UAE_NXZ" )

// (Stock 0x10086b80.)
unsigned long RGemTreeItem::GemItemGetImageListIndex( bool )
{
	return 0;
}
GLM_HOOK_SYM( 0x10086b80, "?GemItemGetImageListIndex@RGemTreeItem@GLM@@UAEK_N@Z" )

// The workspace the item is in: the first workspace folder from the item up. (Stock 0x100a8d10.)
RGemWorkspaceFolder* RGemTreeItem::GemItemGetWorkspace()
{
	for( RGemTreeItem* Item = this; Item; Item = Item->mParent )
		if( RGemWorkspaceFolder* Workspace = GlmCast<RGemWorkspaceFolder>( Item ) )
			return Workspace;
	return 0;
}
GLM_HOOK( 0x100a8d10, RGemTreeItem::GemItemGetWorkspace )

// Tells the workspace above (from the parent up) of a change to this item. (Stock 0x100a8d30.)
void RGemTreeItem::GemItemPostEvent( EGemTreeItemEvent Event )
{
	RGemTreeItem* Item = mParent;
	if( !Item )
		return;
	while( !GlmCast<RGemWorkspaceFolder>( Item ) )
	{
		Item = Item->mParent;
		if( !Item )
			return;
	}
	GlmCast<RGemWorkspaceFolder>( Item )->GemWorkspaceEventSpyEvent( this, Event );
}
GLM_HOOK_SYM( 0x100a8d30, "?GemItemPostEvent@RGemTreeItem@GLM@@QAEXW4EGemTreeItemEvent@12@@Z" )

// Moves the item to Parent, as its first child (or out of the tree). (Stock 0x100a9d00.)
void RGemTreeItem::GemItemSetParent( RGemTreeItem* Parent )
{
	if( mParent )
		GemItemPostEvent( GEMITEM_Removed );
	TreeSetParent( Parent, false );
	if( mParent )
		GemItemPostEvent( GEMITEM_Added );
}
GLM_HOOK( 0x100a9d00, RGemTreeItem::GemItemSetParent )

//
// The child (Deep: or the item anywhere below, children first) of the name. (Stock 0x100a58d0; not reached by
// the game.)
//
RGemTreeItem* RGemTreeItem::GemItemFindChildNamed( CGemRefString& Name, bool Deep )
{
	TDatTreeItem<RGemTreeItem>* Link = mChildPrev;
	TDatTreeItem<RGemTreeItem>* Next = Link->mPrev;
	for( ; Link && Link->mObject; Link = Next, Next = Next->mPrev )
		if( Link->mObject->GemItemGetNameRef().mIndex==Name.mIndex )
			return Link->mObject;
	if( Deep )
	{
		Link = mChildPrev;
		Next = Link->mPrev;
		for( ; Link && Link->mObject; Link = Next, Next = Next->mPrev )
			if( RGemTreeItem* Found = Link->mObject->GemItemFindChildNamed( Name, true ) )
				return Found;
	}
	return 0;
}

/*-----------------------------------------------------------------------------
	RGemFolder.
-----------------------------------------------------------------------------*/

// (Stock 0x100a69d0.)
RGemFolder::RGemFolder()
{
}
GLM_HOOK_SYM( 0x100a69d0, "??0RGemFolder@GLM@@QAE@XZ" )

// (Stock 0x10087140.)
RGemFolder::~RGemFolder()
{
}
GLM_HOOK_SYM( 0x10087140, "??1RGemFolder@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x10087180, "??_GRGemFolder@GLM@@UAEPAXI@Z" )

// (Stock 0x100870e0: always the size of a folder, zeroed.)
void* RGemFolder::operator new( unsigned int Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemFolder) );
	memset( Memory, 0, sizeof(RGemFolder) );
	return Memory;
}
void RGemFolder::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}

// (Stock 0x10087f70.)
RGemFolder* RGemFolder::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemFolder) );
	memset( Memory, 0, sizeof(RGemFolder) );
	return Memory ? GlmConstruct<RGemFolder>( Memory ) : 0;
}

// (Stock 0x1008b070; GetClass, 0x1008b440, is the same code.)
RClass* RGemFolder::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RGemFolder", RGemTreeItem::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemTreeItem::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x1008b070, RGemFolder::StaticGetClass )
GLM_HOOK( 0x10087f70, RGemFolder::StaticNew )

RClass* RGemFolder::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b440, "?GetClass@RGemFolder@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a6540.)
CDatString RGemFolder::RefPtrOwnerGetName()
{
	CDatString Name;
	Name.Printf( (char*)"Folder: %s", *GemItemGetFullName( false ) );
	return Name;
}
GLM_HOOK_SYM( 0x100a6540, "?RefPtrOwnerGetName@RGemFolder@GLM@@UAE?AVCDatString@2@XZ" )

// Whether a file or folder below is modified. (Stock 0x100abaa0.)
bool RGemFolder::GemItemGetModified()
{
	TDatTreeItem<RGemTreeItem>* Link = mChildPrev;
	TDatTreeItem<RGemTreeItem>* Next = Link->mPrev;
	for( ; Link && Link->mObject; Link = Next, Next = Next->mPrev )
	{
		RGemTreeItem* Item = GlmCast<RGemFile>( Link->mObject );
		if( !Item )
			Item = GlmCast<RGemFolder>( Link->mObject );
		if( Item && Item->GemItemGetModified() )
			return true;
	}
	return false;
}
GLM_HOOK_SYM( 0x100abaa0, "?GemItemGetModified@RGemFolder@GLM@@UAE_NXZ" )

// (Stock 0x100aae50.)
unsigned long RGemFolder::GemItemGetImageListIndex( bool Open )
{
	RGemImageList::StaticGetInstance();
	return Open ? 3 : 4;
}
GLM_HOOK_SYM( 0x100aae50, "?GemItemGetImageListIndex@RGemFolder@GLM@@UAEK_N@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
