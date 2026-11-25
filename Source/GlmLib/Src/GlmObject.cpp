/*=============================================================================
	GlmObject.cpp: Golem's objects, classes and reference pointers (part 1 of
	the rewrite). Written from the stock GlmLib.dll; each function names the
	stock function it is.

	Not written yet, and so the stock DLL's in the hybrid build: RClass's
	constructors and destructor (its command array needs RegisterCommand's
	types first), the command functions (RegisterCommand,
	StaticParseCommandVarTypes, GetCommand*, RObject::ExecuteCommand*), and
	the class list itself (StaticGetClassList: its array is registered with
	the stock C runtime's atexit).
=============================================================================*/

#include "GlmLib.h"
#include <string.h>

namespace GLM
{

/*-----------------------------------------------------------------------------
	CRefPtr.
-----------------------------------------------------------------------------*/

//
// A link for a new reference pointer: a used one from the free list, or a new one. (Stock 0x100705b0. The
// allocator's option 1 is switched off around the allocation and put back.)
//
CRefPtrLink* CRefPtr::StaticPoolAlloc()
{
	CRefPtrLink* Link = sFreeList.mPrev;
	if( Link==&sFreeList )
	{
		unsigned long Saved = MEM_GetAlloc()->MemGetOption( 1 );
		MEM_GetAlloc()->MemSetOption( 1, 0 );
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CRefPtrLink) );
		Link = Memory ? GlmConstruct<CRefPtrLink>( Memory ) : 0;
		MEM_GetAlloc()->MemSetOption( 1, Saved );
		return Link;
	}
	Link->ListUnlink();
	return Link;
}
GLM_HOOK_SYM( 0x100705b0, "?StaticPoolAlloc@CRefPtr@GLM@@CAPAVCRefPtrLink@2@XZ" )

//
// Points at Object, or at nothing. (Stock 0x100713e0.)
//
void CRefPtr::Set( RObject* Object )
{
	mLink->ListUnlink();
	mLink->mObject = Object;
	if( mLink->mObject )
		mLink->ListLinkAfter( &mLink->mObject->mRefs );
}
GLM_HOOK_SYM( 0x100713e0, "?Set@CRefPtr@GLM@@QAEXPAVRObject@2@@Z" )

//
// Lets go of the object and gives the link back to the free list. (Stock 0x100714b0.)
//
CRefPtr::~CRefPtr()
{
	mLink->ListUnlink();
	mLink->mObject = 0;
	if( mLink->mObject )
		mLink->ListLinkAfter( &mLink->mObject->mRefs );
	mLink->mObject = 0;
	mLink->mOwner = 0;
	mLink->ListLinkAfter( &sFreeList );
}
GLM_HOOK_SYM( 0x100714b0, "??1CRefPtr@GLM@@QAE@XZ" )

/*-----------------------------------------------------------------------------
	RObject.
-----------------------------------------------------------------------------*/

// (Stock 0x100712f0.)
RObject::RObject()
{
	mRefs.mObject = 0;
	mRefs.mOwner = 0;
	mRefs.mObject = this;
}
GLM_HOOK_SYM( 0x100712f0, "??0RObject@GLM@@IAE@XZ" )

//
// Every reference pointer to the object is made to point at nothing, and its owner told. (Stock 0x10070190.)
//
RObject::~RObject()
{
	SetReferences( 0, true );
	mRefs.ListUnlink();
}
GLM_HOOK_SYM( 0x10070190, "??1RObject@GLM@@MAE@XZ" )

// (Stock 0x10071d50, a function the linker shares with everything that returns an empty string. Not hooked.)
CDatString RObject::RefPtrOwnerGetName()
{
	return CDatString();
}

// (Stock 0x100701f0, the linker's one empty function. Not hooked.)
void RObject::RefPtrOwnerPtrModified()
{
}

//
// The class of RObject, made at the first call. (Stock 0x10075990; GetClass, 0x100702c0, is the same code.)
//
RClass* RObject::StaticGetClass()
{
	if( !sClass )
	{
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RClass) );
		memset( Memory, 0, sizeof(RClass) );
		sClass = Memory ? GlmConstruct<RClass>( Memory ) : 0;
		sClass->ClassInit( "RObject", 0, 0, StaticNew );
	}
	return sClass;
}
GLM_HOOK( 0x10075990, RObject::StaticGetClass )

RClass* RObject::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100702c0, "?GetClass@RObject@GLM@@UAEPAVRClass@2@XZ" )

// An RObject as such cannot be made. (Stock 0x100702d0.)
RObject* RObject::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x100702d0, RObject::StaticNew )

// (Stock 0x10074ca0.)
bool RObject::IsA( RClass* Class )
{
	return GetClass()->IsDerivedFrom( Class, 0 );
}
GLM_HOOK( 0x10074ca0, RObject::IsA )

//
// The object as an object of Class: itself, or the base class or interface inside it; nothing when it is
// not of that class. (Stock 0x10074cc0.)
//
void* RObject::Cast( RClass* Class )
{
	if( Class )
	{
		unsigned long Offset = (unsigned long)Class;	// (the stock function uses its parameter's place for the result)
		if( GetClass()->IsDerivedFrom( Class, &Offset ) )
			return (char*)this + Offset;
	}
	return 0;
}
GLM_HOOK( 0x10074cc0, RObject::Cast )

//
// Makes every reference pointer to this object point at Object (or at nothing), and with Notify tells each
// pointer's owner. (Stock 0x10074d00.)
//
bool RObject::SetReferences( RObject* Object, bool Notify )
{
	for( CRefPtrLink* Link = mRefs.mPrev; Link!=&mRefs; )
	{
		CRefPtrLink* Prev = Link->mPrev;
		Link->ListUnlink();
		Link->mObject = Object;
		if( Object )
			Link->ListLinkAfter( &Object->mRefs );
		IRefPtrOwner* Owner = Link->mOwner;
		Link = Prev;
		if( Owner && Notify )
			Owner->RefPtrOwnerPtrModified();
	}
	return true;
}
GLM_HOOK( 0x10074d00, RObject::SetReferences )

/*-----------------------------------------------------------------------------
	RClass.
-----------------------------------------------------------------------------*/

// (Stock 0x10072a40.)
RClass* RClass::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RClass) );
	memset( Memory, 0, sizeof(RClass) );
	return Memory ? GlmConstruct<RClass>( Memory ) : 0;
}
GLM_HOOK( 0x10072a40, RClass::StaticNew )

//
// The class of RClass. An RClass can be used as an RObject (interface at offset 0). (Stock 0x10072aa0;
// GetClass, 0x10072c70, is the same code.)
//
RClass* RClass::StaticGetClass()
{
	if( !sClass )
	{
		sClass = StaticNew();
		sClass->ClassInit( "RClass", RObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RObject::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x10072aa0, RClass::StaticGetClass )

RClass* RClass::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x10072c70, "?GetClass@RClass@GLM@@UAEPAV12@XZ" )

//
// Whether objects of this class are of Class too: the class itself, or an interface of it or of one of its
// parents; *Offset is then where that part is in the object. (Stock 0x10074a40. As there, the offset of an
// interface found in a parent is read from this class's own interfaces at the same index.)
//
bool RClass::IsDerivedFrom( RClass* Class, unsigned long* Offset )
{
	if( !Class )
		return false;
	if( Class==this )
	{
		if( Offset )
			*Offset = 0;
		return true;
	}
	for( RClass* Test = this; Test; Test = Test->mSuper )
		for( unsigned long i=0; i<Test->mInterfaces.mCount; i++ )
			if( Test->mInterfaces.mData[i].mClass==Class )
			{
				if( Offset )
					*Offset = mInterfaces.mData[i].mOffset;
				return true;
			}
	return false;
}
GLM_HOOK( 0x10074a40, RClass::IsDerivedFrom )

// (Stock 0x10075010.)
void RClass::AddInterface( RClass* Class, unsigned long Offset )
{
	unsigned long i = mInterfaces.AddUninitialized( 1 );
	mInterfaces.mData[i].mClass = Class;
	mInterfaces.mData[i].mOffset = Offset;
}
GLM_HOOK( 0x10075010, RClass::AddInterface )

// (Stock 0x100756d0.)
RClass* RClass::StaticGetClassNamed( const char* Name )
{
	if( !Name )
		return 0;
	unsigned long Hash = STR_Hashi( Name );
	for( unsigned long i=0; i<StaticGetClassList()->mCount; i++ )
	{
		RClass* Class = StaticGetClassList()->mData[i];
		if( Class->mNameHash==Hash && _stricmp( *Class->mName, Name )==0 )
			return Class;
	}
	return 0;
}
GLM_HOOK( 0x100756d0, RClass::StaticGetClassNamed )

//
// Names the class and puts it on the list of classes. (Stock 0x10075750.)
//
void RClass::ClassInit( const char* Name, RClass* Super, unsigned long Flags, RObject* (*InStaticNew)() )
{
	mName = Name;
	mNameHash = STR_Hashi( Name );
	mSuper = Super;
	mFlags = Flags;
	mStaticNew = InStaticNew;
	TDatArray<RClass*>* List = StaticGetClassList();
	unsigned long i = List->AddUninitialized( 1 );
	List->mData[i] = this;
}
GLM_HOOK_SYM( 0x10075750, "?ClassInit@RClass@GLM@@UAEXPBDPAV12@KP6APAVRObject@2@XZ@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
