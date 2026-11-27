/*=============================================================================
	GlmGemObject.cpp: Golem's gem objects (part 2 of the rewrite): RGemObject
	and RGemObjectData, the class objects RGemObjectClass and
	RGemObjectDataClass, objects of unknown classes, and the attribute and
	fixup tables of objects. Written from the stock GlmLib.dll; each function
	names the stock function it is.

	Not written here: RGemObjectDataUnknown (the data of an unknown class,
	0x100abb90: in GlmStandalone.cpp), and the exported getters and
	setters of the class objects that nothing in the game calls.
=============================================================================*/

#include "GlmGemPrivate.h"
#include <stdlib.h>

namespace GLM
{

class RGemImageList
{
public:
	static RGemImageList* StaticGetInstance();
};

GLM_VAR( char[256], GAttrTextBuffer, 0x102ae218 )		// what AttrGetString makes of a number or an object
GLM_VAR( char[256], GAttrObjectBuffer, 0x102ae318 )		// AttrGetObject's "Type'Name'"

/*-----------------------------------------------------------------------------
	RGemObjectClass.
-----------------------------------------------------------------------------*/

// (Stock 0x1008a920.)
RGemObjectClass::RGemObjectClass()
:	mDataClass( 0 ), mImage( ~0u )
{
}
GLM_HOOK_SYM( 0x1008a920, "??0RGemObjectClass@GLM@@QAE@XZ" )

// (Stock 0x1008a9a0.)
RGemObjectClass::~RGemObjectClass()
{
}
GLM_HOOK_SYM( 0x1008a9a0, "??1RGemObjectClass@GLM@@UAE@XZ" )

// (Stock 0x1008ae80.)
RGemObjectClass* RGemObjectClass::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectClass) );
	memset( Memory, 0, sizeof(RGemObjectClass) );
	return Memory ? GlmConstruct<RGemObjectClass>( Memory ) : 0;
}
GLM_HOOK( 0x1008ae80, RGemObjectClass::StaticNew )

// (Stock 0x1008aee0; GetClass, 0x1008b280, is the same code.)
RClass* RGemObjectClass::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RGemObjectClass", RClass::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RClass::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x1008aee0, RGemObjectClass::StaticGetClass )

RClass* RGemObjectClass::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b280, "?GetClass@RGemObjectClass@GLM@@UAEPAVRClass@2@XZ" )

// The class of a type name of the files ("GemModel"). (Stock 0x100a8cc0.)
RGemObjectClass* RGemObjectClass::StaticFindObjectClass( CGemRefString& TypeName )
{
	for( GlmUnsignedLong i=0; i<StaticGetClassList()->mCount; i++ )
	{
		RGemObjectClass* Class = GlmCast<RGemObjectClass>( StaticGetClassList()->mData[i] );
		if( Class && Class->mTypeName.mIndex==TypeName.mIndex )
			return Class;
	}
	return 0;
}
GLM_HOOK( 0x100a8cc0, RGemObjectClass::StaticFindObjectClass )

// Where the class's image is in the editor's image list (10 on). (Stock 0x100a9cc0.)
GlmUnsignedLong RGemObjectClass::GemObjClassGetImageListIndex()
{
	RGemImageList* List = RGemImageList::StaticGetInstance();
	RGemObjectClass* volatile Self = this;	// (the stock code is called on a null class too)
	if( !Self )
		return 0;
	TDatArray<RGemObjectClass*>& Classes = *(TDatArray<RGemObjectClass*>*)((char*)List + 0x18);
	for( GlmUnsignedLong i=0; i<Classes.mCount; i++ )
		if( Classes.mData[i]==this )
			return i+10;
	return 0;
}
GLM_HOOK( 0x100a9cc0, RGemObjectClass::GemObjClassGetImageListIndex )

/*-----------------------------------------------------------------------------
	RGemObjectDataClass.
-----------------------------------------------------------------------------*/

// (Inline in StaticNew, stock 0x1008adb0.)
RGemObjectDataClass::RGemObjectDataClass()
:	mVersion( 0 ), mFlushable( true )
{
}

// (Stock 0x1008a850.)
RGemObjectDataClass::~RGemObjectDataClass()
{
}
GLM_HOOK_SYM( 0x1008a850, "??1RGemObjectDataClass@GLM@@UAE@XZ" )

// (Stock 0x1008adb0.)
RGemObjectDataClass* RGemObjectDataClass::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectDataClass) );
	memset( Memory, 0, sizeof(RGemObjectDataClass) );
	return Memory ? GlmConstruct<RGemObjectDataClass>( Memory ) : 0;
}
GLM_HOOK( 0x1008adb0, RGemObjectDataClass::StaticNew )

// (Stock 0x1008ae30; GetClass, 0x1008b270, is the same code.)
RClass* RGemObjectDataClass::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RGemObjectDataClass", RClass::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RClass::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x1008ae30, RGemObjectDataClass::StaticGetClass )

RClass* RGemObjectDataClass::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b270, "?GetClass@RGemObjectDataClass@GLM@@UAEPAVRClass@2@XZ" )

/*-----------------------------------------------------------------------------
	The fixup table of an object's data.
-----------------------------------------------------------------------------*/

// (Stock 0x100a6030.)
CGemFixupTable::CGemFixupTable()
:	mLast( 0 )
{
}
GLM_HOOK_SYM( 0x100a6030, "??0CGemFixupTable@GLM@@QAE@XZ" )

// (Stock 0x100a6790.)
CGemFixupTable::~CGemFixupTable()
{
}
GLM_HOOK_SYM( 0x100a6790, "??1CGemFixupTable@GLM@@QAE@XZ" )

// (Stock 0x100a6770.)
void CGemFixupTable::FixupRelease()
{
	delete this;
}

// (Stock 0x100a5070.)
bool CGemFixupTable::FixupClear()
{
	if( mCommands.mCount || mCommands.mAlloc )
	{
		mCommands.mAlloc = 0;
		mCommands.mCount = 0;
		mCommands.mElemSize = 4;
		if( mCommands.mData )
			MEM_GetAlloc()->MemFree( mCommands.mData );
		mCommands.mData = 0;
	}
	mLast = 0;
	return true;
}

// (Stock 0x100a60b0.)
GlmUnsignedLong CGemFixupTable::FixupGetCount()
{
	return mCommands.mCount;
}

// (Stock 0x100a60c0.)
GlmUnsignedLong* CGemFixupTable::FixupGetData()
{
	return mCommands.mCount ? mCommands.mData : 0;
}

//
// Count dwords from Offset on, as runs of at most 0x1000 (a run's offset in the lower 16 bits, an upper-bits
// command before it when they change). (Stock 0x100a60f0.)
//
bool CGemFixupTable::FixupAddRun( GlmUnsignedLong Kind, GlmUnsignedLong Offset, GlmUnsignedLong Count )
{
	if( !Count )
		return false;
	if( Offset < mLast )
		return false;
	if( Count > 0x1000 )
		for( GlmUnsignedLong Runs = ((Count-0x1001) >> 12) + 1; Runs; Runs-- )
		{
			FixupAddRun( Kind, Offset, 0x1000 );
			Offset += 0x4000;
			Count -= 0x1000;
		}
	if( (Offset >> 16)!=(mLast >> 16) )
	{
		GlmUnsignedLong Index = mCommands.AddUninitialized( 1 );
		mCommands.mData[Index] = (Offset >> 16) | 0x80000000;
	}
	GlmUnsignedLong Index = mCommands.AddUninitialized( 1 );
	mCommands.mData[Index] = ((Count-1) << 16) | (Offset & 0xffff) | Kind;
	return true;
}

// (Stock 0x100a60d0.)
bool CGemFixupTable::FixupAddNames( GlmUnsignedLong Offset, GlmUnsignedLong Count )
{
	return FixupAddRun( 0x40000000, Offset, Count );
}

// (Stock 0x100a61a0.)
bool CGemFixupTable::FixupAddObjects( GlmUnsignedLong Offset, GlmUnsignedLong Count )
{
	return FixupAddRun( 0x50000000, Offset, Count );
}

// (Stock 0x100a61c0.)
bool CGemFixupTable::FixupEnd()
{
	GlmUnsignedLong Index = mCommands.AddUninitialized( 1 );
	mCommands.mData[Index] = 0xf0000000;
	mCommands.Shrink();
	mLast = ~0u;
	return true;
}

// (Stock 0x10071d50, shared with every function that returns an empty string.)
CDatString CGemFixupTable::FixupGetName()
{
	return CDatString();
}

/*-----------------------------------------------------------------------------
	The attribute table of an object.
-----------------------------------------------------------------------------*/

// (Stock 0x100a66d0.)
CGemAttrTable::SAttr::SAttr()
:	mObject( (RObject*)0 )
{
}
GLM_HOOK_SYM( 0x100a66d0, "??0SAttr@CGemAttrTable@GLM@@QAE@XZ" )

// (Stock 0x100a8380.)
CGemAttrTable::SAttr::SAttr( const SAttr& Other )
:	mFileName( Other.mFileName ), mFileValue( Other.mFileValue ), mType( Other.mType ), mIndex( Other.mIndex ),
	mRetailUnknown0c( Other.mRetailUnknown0c ), mName( Other.mName ), mString( Other.mString ),
	mObject( Other.mObject.mLink->mObject ), mUser( Other.mUser )
{
}
GLM_HOOK_SYM( 0x100a8380, "??0SAttr@CGemAttrTable@GLM@@QAE@ABU012@@Z" )

// (Stock 0x100a68e0.)
CGemAttrTable::SAttr::~SAttr()
{
}
GLM_HOOK_SYM( 0x100a68e0, "??1SAttr@CGemAttrTable@GLM@@QAE@XZ" )

// (Stock 0x100a80e0.)
CGemAttrTable::SAttr& CGemAttrTable::SAttr::operator=( const SAttr& Other )
{
	mFileName = Other.mFileName;
	mFileValue = Other.mFileValue;
	mType = Other.mType;
	mIndex = Other.mIndex;
	mRetailUnknown0c = Other.mRetailUnknown0c;
	mName = Other.mName;
	mString = Other.mString;
	mObject.Set( Other.mObject.mLink->mObject );
	mUser = Other.mUser;
	return *this;
}
GLM_HOOK_SYM( 0x100a80e0, "??4SAttr@CGemAttrTable@GLM@@QAEAAU012@ABU012@@Z" )

// (Inline: RGemObject's constructor, GemObjCreatePrivateAttributes.)
CGemAttrTable::CGemAttrTable( RGemObject* Owner, bool NoNotify )
:	mOwner( Owner ), mNotifyModify( true ), mNotifySet( false ), mNotifyGet( false ), mNoNotify( NoNotify )
{
}

// (Stock 0x100a98a0.)
CGemAttrTable::~CGemAttrTable()
{
}
GLM_HOOK_SYM( 0x100a98a0, "??1CGemAttrTable@GLM@@QAE@XZ" )

// (Stock 0x100a9880.)
void CGemAttrTable::AttrRelease()
{
	delete this;
}

// (Stock 0x100a7800.)
void CGemAttrTable::AttrSetNotifyModify( bool Notify )
{
	mNotifyModify = Notify;
}

// (Stock 0x100a7810.)
void CGemAttrTable::AttrSetNotifyAccess( bool Set, bool Get )
{
	mNotifySet = Set;
	mNotifyGet = Get;
}

// (Stock 0x100a7830.)
GlmUnsignedLong CGemAttrTable::AttrGetCount()
{
	return mAttrs.mCount;
}

// (Stock 0x100a78a0.)
bool CGemAttrTable::AttrCanModify()
{
	if( mOwner && mNotifyModify )
		return mOwner->GemObjRequestModify();
	return true;
}
GLM_HOOK( 0x100a78a0, CGemAttrTable::AttrCanModify )

// (Stock 0x100a78c0.)
void CGemAttrTable::AttrModified( bool Set, GlmUnsignedLong Attr )
{
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	if( Set && mOwner && mNotifySet )
		mOwner->GemObjAttributeSet( Attr );
}
GLM_HOOK( 0x100a78c0, CGemAttrTable::AttrModified )

// The attribute of a name and index. (Stock 0x100a7960.)
GlmUnsignedLong CGemAttrTable::AttrFind( const char* Name, GlmUnsignedLong Index )
{
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
	{
		SAttr& Attr = mAttrs.mData[i];
		if( Attr.mType && Attr.mName.mIndex==Key.mIndex && Attr.mIndex==Index )
			return i+1;
	}
	return 0;
}

//
// The attribute of a name and index, made when there is none (in a free entry, as an int; for an index above 0, a
// copy of the one of index 0 when there is one). (Stock 0x100a7fa0.)
//
GlmUnsignedLong CGemAttrTable::AttrAdd( const char* Name, GlmUnsignedLong Index )
{
	if( mOwner && mNotifyModify && !mOwner->GemObjRequestModify() )
		return 0;
	GlmUnsignedLong Attr = AttrFind( Name, Index );
	if( Attr )
		return Attr;
	for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
		if( mAttrs.mData[i].mType==ATTR_None )
		{
			Attr = i+1;
			break;
		}
	if( !Attr )
	{
		Attr = mAttrs.Add( 1 ) + 1;
		mAttrs.Shrink();
	}
	SAttr& Entry = mAttrs.mData[Attr-1];
	GlmUnsignedLong Model;
	if( Index && (Model = AttrFind( Name, 0 ))!=0 )
	{
		Entry = mAttrs.mData[Model-1];
		Entry.mIndex = (unsigned short)Index;
		Entry.mObject.mLink->mOwner = mOwner;
	}
	else
	{
		Entry.mName = Name;
		Entry.mFileName = Entry.mName.mIndex;
		Entry.mFileValue = 0;
		Entry.mType = ATTR_Int;
		Entry.mIndex = (unsigned short)Index;
		Entry.mRetailUnknown0c = 0;
		Entry.mUser = 0;
		Entry.mObject.mLink->mOwner = mOwner;
	}
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	if( mOwner && mNotifySet )
		mOwner->GemObjAttributeSet( Attr );
	return Attr;
}

// The entry made free (and marked removed). (Stock 0x100a7a70.)
bool CGemAttrTable::AttrRemove( GlmUnsignedLong Attr )
{
	if( mOwner && mNotifyModify && !mOwner->GemObjRequestModify() )
		return false;
	if( !Attr )
		return false;
	SAttr& Entry = mAttrs.mData[Attr-1];
	Entry.mType = ATTR_None;
	Entry.mName = CGemRefString();
	Entry.mString = CGemRefString();
	Entry.mObject.Set( (RObject*)0 );
	Entry.mUser = 1;
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	if( mOwner && mNotifySet )
		mOwner->GemObjAttributeSet( 0 );
	return true;
}

// One more than the highest index of the attributes of a name (or of names matching a pattern). (Stock 0x100a7b90.)
GlmUnsignedLong CGemAttrTable::AttrGetNextIndex( const char* Name )
{
	if( !Name )
		return 0;
	GlmLong Highest = -1;
	if( !strchr( Name, '*' ) && !strchr( Name, '?' ) )
	{
		CGemRefString Key( Name );
		for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
			if( mAttrs.mData[i].mType && mAttrs.mData[i].mName.mIndex==Key.mIndex && Highest<(GlmLong)mAttrs.mData[i].mIndex )
				Highest = mAttrs.mData[i].mIndex;
	}
	else
	{
		for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
			if( mAttrs.mData[i].mType && STR_FileWild( Name, *mAttrs.mData[i].mName ) && Highest<(GlmLong)mAttrs.mData[i].mIndex )
				Highest = mAttrs.mData[i].mIndex;
	}
	return Highest+1;
}

// (Stock 0x100a7cd0.)
const char* CGemAttrTable::AttrGetName( GlmUnsignedLong Attr )
{
	if( !Attr )
		return "";
	return *mAttrs.mData[Attr-1].mName;
}

// (Stock 0x100a7d10.)
bool CGemAttrTable::AttrSetName( GlmUnsignedLong Attr, const char* Name )
{
	if( mOwner && mNotifyModify && !mOwner->GemObjRequestModify() )
		return false;
	if( !Attr )
		return false;
	{
		CGemRefString NewName( Name );
		mAttrs.mData[Attr-1].mName = NewName;
	}
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	if( mOwner && mNotifySet )
		mOwner->GemObjAttributeSet( Attr );
	return true;
}

// (Stock 0x100a7840.)
unsigned short CGemAttrTable::AttrGetIndex( GlmUnsignedLong Attr )
{
	if( !Attr )
		return 0;
	return mAttrs.mData[Attr-1].mIndex;
}

// (Stock 0x100a7860.)
bool CGemAttrTable::AttrSetIndex( GlmUnsignedLong Attr, unsigned short Index )
{
	if( !AttrCanModify() || !Attr )
		return false;
	mAttrs.mData[Attr-1].mIndex = Index;
	AttrModified( true, Attr );
	return true;
}

// (Stock 0x100a7900.)
GlmUnsignedLong CGemAttrTable::AttrGetUser( GlmUnsignedLong Attr )
{
	if( !Attr )
		return 0;
	return mAttrs.mData[Attr-1].mUser;
}

// (Stock 0x100a7920.)
bool CGemAttrTable::AttrSetUser( GlmUnsignedLong Attr, GlmUnsignedLong Value )
{
	if( !Attr )
		return false;
	mAttrs.mData[Attr-1].mUser = Value;
	return true;
}

// (Stock 0x100a7940.)
unsigned short CGemAttrTable::AttrGetType( GlmUnsignedLong Attr )
{
	if( !Attr )
		return 0;
	return mAttrs.mData[Attr-1].mType;
}

// Before a value is read: the owner may make it (GemObjAttributeGet). (Inline in the four Get slots.)
void CGemAttrTable::AttrBeforeGet( GlmUnsignedLong Attr, SAttr& Entry )
{
	if( mNoNotify )
		return;
	bool Notify = (Entry.mUser & 4) || mNotifyGet;
	if( mOwner && Notify )
	{
		bool Saved = mNotifyModify;
		mNotifyModify = false;
		mOwner->GemObjAttributeGet( Attr );
		mNotifyModify = Saved;
	}
}

//
// After a value is changed: the owner may refuse it (then the entry is put back as it was in Saved).
// (Stock 0x100a82f0.)
//
bool CGemAttrTable::AttrCommit( GlmUnsignedLong Attr, SAttr& Entry, SAttr& Saved )
{
	if( mOwner && mNotifyModify && !mOwner->GemObjRequestModify() )
	{
		Entry = Saved;
		return false;
	}
	if( mNoNotify )
		return true;
	bool Notify = (Entry.mUser & 2) || mNotifySet;
	if( mOwner && Notify && !mOwner->GemObjAttributeSet( Attr ) )
	{
		Entry = Saved;
		return false;
	}
	return true;
}
GLM_HOOK( 0x100a82f0, CGemAttrTable::AttrCommit )

// (Stock 0x100a81a0.)
bool CGemAttrTable::AttrSetInt( GlmUnsignedLong Attr, GlmLong Value )
{
	if( !Attr )
		return false;
	SAttr& Entry = mAttrs.mData[Attr-1];
	SAttr Saved( Entry );
	Entry.mType = ATTR_Int;
	Entry.mFileValue = Value;
	Entry.mString = CGemRefString();
	Entry.mObject.Set( (RObject*)0 );
	if( !AttrCommit( Attr, Entry, Saved ) )
		return false;
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	return true;
}

// (Stock 0x100a7e00.)
GlmLong CGemAttrTable::AttrGetInt( GlmUnsignedLong Attr, GlmLong Default )
{
	if( !Attr )
		return Default;
	SAttr& Entry = mAttrs.mData[Attr-1];
	AttrBeforeGet( Attr, Entry );
	switch( Entry.mType )
	{
		case ATTR_Int:		return (GlmLong)Entry.mFileValue;
		case ATTR_Float:	return (GlmLong)*(float*)&Entry.mFileValue;
		case ATTR_String:	return atoi( *Entry.mString );
		case ATTR_Object:	return Entry.mObject.mLink->mObject!=0;
		default:			return Default;
	}
}

// (Stock 0x100a8430.)
bool CGemAttrTable::AttrSetFloat( GlmUnsignedLong Attr, float Value )
{
	if( !Attr )
		return false;
	SAttr& Entry = mAttrs.mData[Attr-1];
	SAttr Saved( Entry );
	Entry.mType = ATTR_Float;
	Entry.mFileValue = *(GlmUnsignedLong*)&Value;
	Entry.mString = CGemRefString();
	Entry.mObject.Set( (RObject*)0 );
	if( !AttrCommit( Attr, Entry, Saved ) )
		return false;
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	return true;
}

// (Stock 0x100a7ed0.)
float CGemAttrTable::AttrGetFloat( GlmUnsignedLong Attr, float Default )
{
	if( !Attr )
		return Default;
	SAttr& Entry = mAttrs.mData[Attr-1];
	AttrBeforeGet( Attr, Entry );
	switch( Entry.mType )
	{
		case ATTR_Int:		return (float)(GlmLong)Entry.mFileValue;
		case ATTR_Float:	return *(float*)&Entry.mFileValue;
		case ATTR_String:	return (float)atof( *Entry.mString );
		case ATTR_Object:	return (float)(Entry.mObject.mLink->mObject!=0);
		default:			return Default;
	}
}

// (Stock 0x100a8580.)
bool CGemAttrTable::AttrSetString( GlmUnsignedLong Attr, const char* Value )
{
	if( !Attr )
		return false;
	SAttr& Entry = mAttrs.mData[Attr-1];
	SAttr Saved( Entry );
	Entry.mType = ATTR_String;
	Entry.mString = Value;
	Entry.mFileValue = Entry.mString.mIndex;
	Entry.mObject.Set( (RObject*)0 );
	if( !AttrCommit( Attr, Entry, Saved ) )
		return false;
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	return true;
}

// A string (numbers and objects written out in a buffer of the library). (Stock 0x100a98b0.)
const char* CGemAttrTable::AttrGetString( GlmUnsignedLong Attr, const char* Default )
{
	if( !Attr )
		return Default;
	SAttr& Entry = mAttrs.mData[Attr-1];
	AttrBeforeGet( Attr, Entry );
	switch( Entry.mType )
	{
		case ATTR_Int:
			sprintf( GAttrTextBuffer(), "%d", (GlmLong)Entry.mFileValue );
			return GAttrTextBuffer();
		case ATTR_Float:
			sprintf( GAttrTextBuffer(), "%f", (double)*(float*)&Entry.mFileValue );
			return GAttrTextBuffer();
		case ATTR_String:
			return *Entry.mString;
		case ATTR_Object:
		{
			RGemObject* Object = GlmCast<RGemObject>( Entry.mObject.mLink->mObject );
			if( !Object )
				return "";
			sprintf( GAttrTextBuffer(), "%s'%s'", Object->GemObjGetTypeName(), Object->GemItemGetName() );
			return GAttrTextBuffer();
		}
		default:
			return Default;
	}
}

// (Stock 0x100a86b0.)
bool CGemAttrTable::AttrSetObject( GlmUnsignedLong Attr, RObject* Value )
{
	if( !Attr )
		return false;
	SAttr& Entry = mAttrs.mData[Attr-1];
	SAttr Saved( Entry );
	Entry.mType = ATTR_Object;
	Entry.mFileValue = GemFixupValue( Value );
	Entry.mString = CGemRefString();
	Entry.mObject.Set( Value );
	if( !AttrCommit( Attr, Entry, Saved ) )
		return false;
	if( mOwner && mNotifyModify )
		mOwner->GemObjSetModified();
	return true;
}

// An object (a string "Type'Name'" is looked up). (Stock 0x100a99c0.)
RGemObject* CGemAttrTable::AttrGetObject( GlmUnsignedLong Attr, RGemObject* Default )
{
	if( !Attr )
		return Default;
	SAttr& Entry = mAttrs.mData[Attr-1];
	AttrBeforeGet( Attr, Entry );
	switch( Entry.mType )
	{
		case ATTR_Int:
		case ATTR_Float:
			return 0;
		case ATTR_String:
		{
			char* Text = GAttrObjectBuffer();
			strcpy( Text, STR_TrimWhitespace( *Entry.mString ) );
			if( !Text[0] )
				return 0;
			if( Text[strlen( Text )-1]!='\'' )
				return 0;
			Text[strlen( Text )-1] = 0;
			char* Quote = strchr( Text, '\'' );
			if( !Quote )
				return 0;
			*Quote = 0;
			CGemRefString Name( Quote+1 );
			CGemRefString TypeName( Text );
			return RGemObject::StaticFindObject( TypeName, Name );
		}
		case ATTR_Object:
			return GlmCast<RGemObject>( Entry.mObject.mLink->mObject );
		default:
			return Default;
	}
}

// The records (the part of an entry the files have) made live: names, strings, objects. (Stock 0x100a67a0.)
void CGemAttrTable::AttrPostLoad()
{
	for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
	{
		SAttr& Entry = mAttrs.mData[i];
		Entry.mName = Entry.mFileName;
		if( Entry.mType==ATTR_String )
			Entry.mString = Entry.mFileValue;
		else if( Entry.mType==ATTR_Object )
			Entry.mObject.Set( GemFixupObject( Entry.mFileValue ) );
	}
}
GLM_HOOK( 0x100a67a0, CGemAttrTable::AttrPostLoad )

// The live values back into the records, asking the owner first for the values it makes. (Stock 0x100a50b0.)
void CGemAttrTable::AttrSyncRecords()
{
	for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
	{
		if( mNoNotify )
			continue;
		bool Notify = (mAttrs.mData[i].mUser & 4) || mNotifyGet;
		if( mOwner && Notify )
		{
			bool Saved = mNotifyModify;
			mNotifyModify = false;
			mOwner->GemObjAttributeGet( i+1 );
			mNotifyModify = Saved;
		}
	}
	for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
	{
		SAttr& Entry = mAttrs.mData[i];
		Entry.mFileName = Entry.mName.mIndex;
		if( Entry.mType==ATTR_String )
			Entry.mFileValue = Entry.mString.mIndex;
		else if( Entry.mType==ATTR_Object )
			Entry.mFileValue = GemFixupValue( Entry.mObject.mLink->mObject );
	}
}
GLM_HOOK( 0x100a50b0, CGemAttrTable::AttrSyncRecords )

// Other gets these attributes (not the removed ones), owned by its owner. (Stock 0x100a74e0.)
bool CGemAttrTable::AttrCopyTo( CGemAttrTable* Other )
{
	if( !Other )
		return false;
	AttrSyncRecords();
	struct SRecord { GlmUnsignedLong mData[4]; };
	TDatArray<SRecord> Records;
	for( GlmUnsignedLong i=0; i<mAttrs.mCount; i++ )
		if( !(mAttrs.mData[i].mUser & 1) )
		{
			GlmUnsignedLong Index = Records.AddUninitialized( 1 );
			memcpy( &Records.mData[Index], &mAttrs.mData[i], sizeof(SRecord) );
		}
	Other->mAttrs.Remove( 0, Other->mAttrs.mCount );
	Other->mAttrs.Shrink();
	GlmUnsignedLong First = Other->mAttrs.Add( Records.mCount );
	for( GlmUnsignedLong i=0; i<Records.mCount; i++ )
	{
		SAttr& Entry = Other->mAttrs.mData[First+i];
		memcpy( &Entry, &Records.mData[i], sizeof(SRecord) );
		Entry.mObject.mLink->mOwner = Other->mOwner;
		Entry.mUser = 0;
	}
	Other->mAttrs.Shrink();
	Other->AttrPostLoad();
	return true;
}
GLM_HOOK( 0x100a74e0, CGemAttrTable::AttrCopyTo )

// Other's attributes (not the removed ones) added to these, their indices moved by IndexOffset. (Stock 0x100a87c0.)
bool CGemAttrTable::AttrAppend( IGemAttrTable* OtherTable, unsigned short IndexOffset )
{
	if( !OtherTable )
		return false;
	CGemAttrTable* Other = (CGemAttrTable*)OtherTable;
	Other->AttrSyncRecords();
	struct SRecord { GlmUnsignedLong mData[4]; };
	TDatArray<SRecord> Records;
	for( GlmUnsignedLong i=0; i<Other->mAttrs.mCount; i++ )
		if( !(Other->mAttrs.mData[i].mUser & 1) )
		{
			GlmUnsignedLong Index = Records.AddUninitialized( 1 );
			memcpy( &Records.mData[Index], &Other->mAttrs.mData[i], sizeof(SRecord) );
		}
	GlmUnsignedLong First = mAttrs.Add( Records.mCount );
	for( GlmUnsignedLong i=0; i<Records.mCount; i++ )
	{
		SAttr& Entry = mAttrs.mData[First+i];
		memcpy( &Entry, &Records.mData[i], sizeof(SRecord) );
		Entry.mIndex += IndexOffset;
		Entry.mObject.mLink->mOwner = mOwner;
		Entry.mUser = 0;
	}
	mAttrs.Shrink();
	AttrPostLoad();
	return true;
}

/*-----------------------------------------------------------------------------
	RGemObject.
-----------------------------------------------------------------------------*/

// (Stock 0x10086d80.)
RGemObject::CFlushLink::CFlushLink( RGemObject* Object )
:	mObject( Object ), mTime( 0.f )
{
}

// (Stock 0x10086ec0.)
RGemObject::CFlushLink::~CFlushLink()
{
	ListUnlink();
}

// (Stock 0x100ab520: an attribute table and a fixup table of its own.)
RGemObject::RGemObject()
:	mRetailList38( 0 ), mHashLink( this ), mFlushLink( this ), mModified( false ), mLoading( false ), mNoModify( false ),
	mDataVersion( 0 ), mDataSize( 0 ), mDataOffset( 0 )
{
	memset( mDataHash, 0, sizeof(mDataHash) );
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CGemFixupTable) );
	mFixups = Memory ? GlmConstruct<CGemFixupTable>( Memory ) : 0;
	Memory = MEM_GetAlloc()->MemMalloc( sizeof(CGemAttrTable) );
	mAttributes = Memory ? ::new( Memory, GlmPlacement ) CGemAttrTable( this, false ) : 0;
}

// (Stock 0x100ab650.)
RGemObject::~RGemObject()
{
	TDatTreeItem<RGemTreeItem>* Link = mChildPrev;
	TDatTreeItem<RGemTreeItem>* Next = Link->mPrev;
	while( Link && Link->mObject )
	{
		delete Link->mObject;
		Link = Next;
		Next = Next->mPrev;
	}
	if( mFixups )
		mFixups->FixupRelease();
	if( mAttributes )
		mAttributes->AttrRelease();
	mHashLink.ListUnlink();
	mFlushLink.ListUnlink();
}

// (Stock 0x10086da0: a gem object as such is not made.)
RGemObject* RGemObject::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10086da0, RGemObject::StaticNew )

// (Stock 0x10086e00.)
GlmUnsignedLong RGemObject::StaticGetClassFlags()
{
	return 0;
}

// The image of objects in the editor: resource 0x9c of the library. (Stock 0x100a5180.)
void RGemObject::StaticClassInit()
{
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImageData = Library;
	Class->mImage = 0x9c;
}
GLM_HOOK( 0x100a5180, RGemObject::StaticClassInit )

// (Stock 0x1008afd0; GetClass, 0x1008b300, is the same code.)
RGemObjectClass* RGemObject::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemObject", RGemTreeItem::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemTreeItem::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x1008afd0, RGemObject::StaticGetClass )

RClass* RGemObject::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b300, "?GetClass@RGemObject@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100ac160.)
CDatString RGemObject::RefPtrOwnerGetName()
{
	CDatString Name;
	Name.Printf( (char*)"Object: %s'%s'", GemObjGetTypeName(), GemItemGetName() );
	if( RGemFile* File = GlmCast<RGemFile>( mParent ) )
		Name.Appendf( (char*)" (%s)", *File->GemItemGetFullName( false ) );
	return Name;
}
GLM_HOOK_SYM( 0x100ac160, "?RefPtrOwnerGetName@RGemObject@GLM@@UAE?AVCDatString@2@XZ" )

// An object a reference pointer of this one points at was redirected. (Stock 0x10086e90.)
void RGemObject::RefPtrOwnerPtrModified()
{
	GemObjSetModified();
}
GLM_HOOK_SYM( 0x10086e90, "?RefPtrOwnerPtrModified@RGemObject@GLM@@UAEXXZ" )

// The name, and the object's place in the objects' hash table. (Stock 0x100a8f30.)
void RGemObject::GemItemSetName( const CGemRefString& Name )
{
	RGemTreeItem::GemItemSetName( Name );
	CDatString Key;
	// (The key is the type name and the name run together, "%s%s": the stock pushes the name, then the result of
	// slot 10 (GemObjGetTypeName), then the text at 0x1021fd90. With quotes, every lookup by name missed.)
	Key.Printf( (char*)"%s%s", GemObjGetTypeName(), *mName );
	GlmUnsignedLong Hash = STR_Hashi( *Key ) & (GEM_OBJECT_HASH-1);
	mHashLink.ListLinkAfter( &GGemObjectHash()[Hash] );
}
GLM_HOOK_SYM( 0x100a8f30, "?GemItemSetName@RGemObject@GLM@@UAEXABVCGemRefString@2@@Z" )

// The object of a type and name, from the hash table. (Stock 0x100a8de0.)
RGemObject* RGemObject::StaticFindObject( CGemRefString& TypeName, CGemRefString& Name )
{
	CDatString Key;
	Key.Printf( (char*)"%s%s", *TypeName, *Name );	// (as GemItemSetName: no quotes; stock 0x100a8e68)
	GlmUnsignedLong Hash = STR_Hashi( *Key ) & (GEM_OBJECT_HASH-1);
	CFlushLink* Head = &GGemObjectHash()[Hash];
	for( CFlushLink* Link = Head->mPrev; Link!=Head; Link = Link->mPrev )
	{
		RGemObject* Object = GlmCast<RGemObject>( Link->mObject );
		if( Object->GemObjGetTypeNameRef().mIndex==TypeName.mIndex && Object->GemItemGetNameRef().mIndex==Name.mIndex )
			return Object;
	}
	return 0;
}
GLM_HOOK( 0x100a8de0, RGemObject::StaticFindObject )

// (Stock 0x10086e10.)
bool RGemObject::GemItemGetModified()
{
	return mModified;
}
GLM_HOOK_SYM( 0x10086e10, "?GemItemGetModified@RGemObject@GLM@@UAE_NXZ" )

// (Stock 0x1008b310.)
GlmUnsignedLong RGemObject::GemItemGetImageListIndex( bool )
{
	return GlmCast<RGemObjectClass>( GetClass() )->GemObjClassGetImageListIndex();
}
GLM_HOOK_SYM( 0x1008b310, "?GemItemGetImageListIndex@RGemObject@GLM@@UAEK_N@Z" )

// The class's type name. (Stock 0x1008b330.)
const char* RGemObject::GemObjGetTypeName()
{
	return *GlmCast<RGemObjectClass>( GetClass() )->mTypeName;
}
GLM_HOOK_SYM( 0x1008b330, "?GemObjGetTypeName@RGemObject@GLM@@UAEPBDXZ" )

// (Stock 0x1008b360.)
const CGemRefString& RGemObject::GemObjGetTypeNameRef()
{
	return GlmCast<RGemObjectClass>( GetClass() )->mTypeName;
}
GLM_HOOK_SYM( 0x1008b360, "?GemObjGetTypeNameRef@RGemObject@GLM@@UAEABVCGemRefString@2@XZ" )

// (Stock 0x10086e30: nothing.)
void RGemObject::GemObjInitAttributes()
{
}
GLM_HOOK_SYM( 0x10086e30, "?GemObjInitAttributes@RGemObject@GLM@@UAEXXZ" )

// (Stock 0x10086e40.)
bool RGemObject::GemObjAttributeGet( GlmUnsignedLong )
{
	return true;
}
GLM_HOOK_SYM( 0x10086e40, "?GemObjAttributeGet@RGemObject@GLM@@UAE_NK@Z" )

// (Stock 0x10086e50.)
bool RGemObject::GemObjAttributeSet( GlmUnsignedLong )
{
	return true;
}
GLM_HOOK_SYM( 0x10086e50, "?GemObjAttributeSet@RGemObject@GLM@@UAE_NK@Z" )

// (Stock 0x10086e60: no edit dialogs in the game.)
GlmUnsignedLong RGemObject::GemObjGetEditDialogClassCount()
{
	return 0;
}

// (Stock 0x10086e70.)
WDialogClass* RGemObject::GemObjGetEditDialogClass( GlmUnsignedLong )
{
	return 0;
}

// (Stock 0x10086e80.)
const char* RGemObject::GemObjGetEditDialogName( GlmUnsignedLong )
{
	return 0;
}
GLM_HOOK_SYM( 0x10086e80, "?GemObjGetEditDialogName@RGemObject@GLM@@UAEPBDK@Z" )

// The data read (when it is not), and the object modified; not while the workspace closes. (Stock 0x100ac0e0.)
bool RGemObject::GemObjSetModified()
{
	if( mNoModify )
		return false;
	GemObjGetData( false );
	mModified = true;
	GemItemPostEvent( GEMITEM_Modified );
	if( RGemFile* File = GlmCast<RGemFile>( mParent ) )
		File->GemFileSetModified();
	return true;
}
GLM_HOOK_SYM( 0x100ac0e0, "?GemObjSetModified@RGemObject@GLM@@UAE_NXZ" )

// (Stock 0x100ac130.)
bool RGemObject::GemObjRequestModify()
{
	if( !GlmCast<RGemFile>( mParent ) )
		return true;
	return GlmCast<RGemFile>( mParent )->GemFileRequestModify();
}
GLM_HOOK_SYM( 0x100ac130, "?GemObjRequestModify@RGemObject@GLM@@UAE_NXZ" )

// (Stock 0x10086e20.)
IGemAttrTable* RGemObject::GemObjGetAttributes()
{
	return mAttributes;
}

// (Stock 0x1008b380.)
RGemFile* RGemObject::GemObjGetFile()
{
	return GlmCast<RGemFile>( mParent );
}

// An attribute table of the object that tells nobody of changes, with Base's attributes. (Stock 0x100a8990.)
IGemAttrTable* RGemObject::GemObjCreatePrivateAttributes( IGemAttrTable* Base )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CGemAttrTable) );
	CGemAttrTable* Table = Memory ? ::new( Memory, GlmPlacement ) CGemAttrTable( this, true ) : 0;
	if( Base )
		((CGemAttrTable*)Base)->AttrCopyTo( Table );
	return Table;
}
GLM_HOOK( 0x100a8990, RGemObject::GemObjCreatePrivateAttributes )

//
// The object's data: read from the file the first time (its hash checked, its fixups applied, then read by the
// data class), unless IfLoaded. Data that can be let go of goes (back) to the end of the workspace's flush list
// with the workspace's time. (Stock 0x100abdb0.)
//
RGemObjectData* RGemObject::GemObjGetData( bool IfLoaded )
{
	if( mLoading )
		return 0;
	RGemObjectData* Data = GlmCast<RGemObjectData>( FirstChild() );
	if( !Data )
	{
		if( IfLoaded )
			return 0;
		MEM_GetAlloc()->MemGetBytes();
		RGemObjectClass* Class = GlmCast<RGemObjectClass>( GetClass() );
		if( !Class->mDataClass )
			return 0;
		Data = GlmCast<RGemObjectData>( Class->mDataClass->mStaticNew() );
		Data->TreeSetParent( this, false );
		if( !mDataSize )
			return Data;
		RGemFile* File = GlmCast<RGemFile>( mParent );
		if( !File )
			return Data;
		IFileRead* Disk = DISK_OpenFileRead( *File->GemItemGetFullName( true ) );
		if( !Disk )
			return Data;
		TDatArray<unsigned char> Buffer( mDataSize );
		Disk->FileSeek( mDataOffset );
		if( !Disk->FileRead( Buffer.mData, Buffer.mCount ) )
		{
			Disk->FileClose();
			return Data;
		}
		Disk->FileClose();
		{
			static const unsigned char NoHash[16] = { 0 };	// (stock 0x102ae418)
			TDatArray<unsigned char> Hash;
			if( memcmp( mDataHash, NoHash, sizeof(mDataHash) )!=0
			&&	(MEM_OneWayHash( MEMHASH_MD5, Buffer.mData, Buffer.mCount, Hash ), Hash.mCount==16)
			&&	memcmp( mDataHash, Hash.mData, sizeof(mDataHash) )!=0 )
				LOG_Logf( (char*)"RGemObject::GemObjGetData: File %s Object %s'%s' : Data corruption encountered", *File->GemItemGetFullName( true ), GemObjGetTypeName(), GemItemGetName() );
		}
		if( mFixups )
			File->GemFileApplyFixupTable( mFixups, Buffer.mData, false, false );
		IFileReadWrite* Memory = MEM_CreateMemoryFile( Buffer.mData, Buffer.mCount );
		mLoading = true;
		Data->GemObjDataLoad( Memory, mDataVersion );
		mLoading = false;
		Memory->FileClose();
		MEM_GetAlloc()->MemGetBytes();
	}
	if( Data->GemObjDataGetFlushable() )
	{
		mFlushLink.ListUnlink();
		if( RGemWorkspaceFolder* Workspace = GemItemGetWorkspace() )
		{
			mFlushLink.mTime = Workspace->mTime;
			mFlushLink.ListLinkAfter( &Workspace->mFlushList );
		}
	}
	return Data;
}
GLM_HOOK_SYM( 0x100abdb0, "?GemObjGetData@RGemObject@GLM@@UAEPAVRGemObjectData@2@_N@Z" )

//
// A copy of the object in the same folder, named "<name>_COPY", with the attributes and (through a memory file)
// the data. (Stock 0x100a9e50.)
//
RGemObject* RGemObject::GemObjDuplicate()
{
	CDatString Name;
	Name.Printf( (char*)"%s_COPY", GemItemGetName() );
	RGemObject* Copy = GlmCast<RGemObject>( GetClass()->mStaticNew() );
	Copy->GemItemSetParent( mParent );
	Copy->GemItemSetName( CGemRefString( *Name ) );
	CGemAttrTable* Attributes = (CGemAttrTable*)Copy->mAttributes;
	((CGemAttrTable*)mAttributes)->AttrCopyTo( Attributes );
	Attributes->AttrSetNotifyModify( false );
	Copy->GemObjInitAttributes();
	Attributes->AttrSetNotifyModify( true );
	if( RGemObjectData* Data = GemObjGetData( false ) )
	{
		IFileReadWrite* MemoryFile = MEM_CreateMemoryFile( 0, 0 );
		IFileWrite* Write = MemoryFile;
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CGemFixupTable) );
		CGemFixupTable* Fixups = Memory ? GlmConstruct<CGemFixupTable>( Memory ) : 0;
		Data->GemObjDataSave( Write, Fixups );
		Fixups->FixupRelease();
		if( Write->FileGetSize() && Write->FileGetData() )
		{
			RGemObjectData* NewData = GlmCast<RGemObjectData>( Data->GetClass()->mStaticNew() );
			NewData->TreeSetParent( Copy, false );
			GlmUnsignedLong Size = Write->FileGetSize();
			void* Bytes = Write->FileGetData();
			IFileReadWrite* Read = MEM_CreateMemoryFile( Bytes, Size );
			Copy->mLoading = true;
			NewData->GemObjDataLoad( Read, Data->GemObjDataGetVersion() );
			Copy->mLoading = false;
			Read->FileClose();
		}
		Write->FileClose();
	}
	Copy->GemObjSetModified();
	return Copy;
}
GLM_HOOK_SYM( 0x100a9e50, "?GemObjDuplicate@RGemObject@GLM@@UAEPAV12@XZ" )

/*-----------------------------------------------------------------------------
	RGemObjectData.
-----------------------------------------------------------------------------*/

// (Inline in the data classes' constructors.)
RGemObjectData::RGemObjectData()
{
}

RGemObjectData::~RGemObjectData()
{
}

// (Stock 0x10086c50: data as such is not made.)
RGemObjectData* RGemObjectData::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10086c50, RGemObjectData::StaticNew )

// (Stock 0x10086ca0.)
GlmUnsignedLong RGemObjectData::StaticGetClassFlags()
{
	return 0;
}

// (Stock 0x10086cb0: nothing.)
void RGemObjectData::StaticClassInit()
{
}

// (Stock 0x1008af80; GetClass, 0x1008b2a0, is the same code.)
RGemObjectDataClass* RGemObjectData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemObjectData", RGemTreeItem::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemTreeItem::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x1008af80, RGemObjectData::StaticGetClass )

RClass* RGemObjectData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b2a0, "?GetClass@RGemObjectData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x1008b2b0.)
GlmUnsignedLong RGemObjectData::GemObjDataGetVersion()
{
	return GlmCast<RGemObjectDataClass>( GetClass() )->mVersion;
}
GLM_HOOK_SYM( 0x1008b2b0, "?GemObjDataGetVersion@RGemObjectData@GLM@@UAEKXZ" )

// (Stock 0x1008b2d0.)
bool RGemObjectData::GemObjDataGetFlushable()
{
	return GlmCast<RGemObjectDataClass>( GetClass() )->mFlushable;
}
GLM_HOOK_SYM( 0x1008b2d0, "?GemObjDataGetFlushable@RGemObjectData@GLM@@UAE_NXZ" )

// The object's name, or nothing. (Stock 0x100a9d80.)
CDatString RGemObjectData::RefPtrOwnerGetName()
{
	if( !GlmCast<RGemObject>( mParent ) )
		return CDatString( (const char*)0 );
	return GlmCast<RGemObject>( mParent )->RefPtrOwnerGetName();
}
GLM_HOOK_SYM( 0x100a9d80, "?RefPtrOwnerGetName@RGemObjectData@GLM@@UAE?AVCDatString@2@XZ" )

// (Stock 0x1008b2f0.)
RGemObject* RGemObjectData::GemObjDataGetObject()
{
	return GlmCast<RGemObject>( mParent );
}

/*-----------------------------------------------------------------------------
	RGemObjectUnknown.
-----------------------------------------------------------------------------*/

// (Stock 0x100abd30.)
RGemObjectUnknown::~RGemObjectUnknown()
{
}

// (Stock 0x100abc60.)
RObject* RGemObjectUnknown::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectUnknown) );
	memset( Memory, 0, sizeof(RGemObjectUnknown) );
	return Memory ? GlmConstruct<RGemObjectUnknown>( Memory ) : 0;
}

// (Stock 0x100ac290: its data class is RGemObjectDataUnknown, 0x100abb90.)
GLM_VAR( RGemObjectClass*, GGemObjectUnknownClass, 0x102ae200 )
RGemObjectClass* RGemObjectUnknown::StaticGetClass()
{
	if( !GGemObjectUnknownClass() )
	{
		GGemObjectUnknownClass() = RGemObjectClass::StaticNew();
		GGemObjectUnknownClass()->ClassInit( "RGemObjectUnknown", RGemObject::StaticGetClass(), 0, StaticNew );
		GGemObjectUnknownClass()->AddInterface( RGemObject::StaticGetClass(), 0 );
		RGemObjectDataClass* DataClass = RGemObjectDataUnknown::StaticGetClass();	// (stock 0x100abb90, GlmStandalone.cpp)
		StaticGetClass()->mDataClass = DataClass;
	}
	return GGemObjectUnknownClass();
}
GLM_HOOK( 0x100ac290, RGemObjectUnknown::StaticGetClass )

// (Stock 0x100ac310.)
RClass* RGemObjectUnknown::GetClass()
{
	return StaticGetClass();
}

// (Stock 0x100ab990.)
const char* RGemObjectUnknown::GemObjGetTypeName()
{
	return *mTypeName;
}

// (Stock 0x100ab980.)
const CGemRefString& RGemObjectUnknown::GemObjGetTypeNameRef()
{
	return mTypeName;
}

/*-----------------------------------------------------------------------------
	Allocation (always the size of the class, zeroed; the stock DLL's exports).
-----------------------------------------------------------------------------*/

// (Stock 0x10086db0, 0x10086de0.)
void* RGemObject::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObject) );
	memset( Memory, 0, sizeof(RGemObject) );
	return Memory;
}
void RGemObject::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x10086c60, 0x10086c80.)
void* RGemObjectData::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectData) );
	memset( Memory, 0, sizeof(RGemObjectData) );
	return Memory;
}
void RGemObjectData::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x10086990, 0x100869c0.)
void* RGemObjectClass::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectClass) );
	memset( Memory, 0, sizeof(RGemObjectClass) );
	return Memory;
}
void RGemObjectClass::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x100868f0, 0x10086910.)
void* RGemObjectDataClass::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectDataClass) );
	memset( Memory, 0, sizeof(RGemObjectDataClass) );
	return Memory;
}
void RGemObjectDataClass::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x10086930, 0x10086940.)
GlmUnsignedLong RGemObjectDataClass::StaticGetClassFlags()
{
	return 0;
}
void RGemObjectDataClass::StaticClassInit()
{
}
// (Stock 0x100869e0, 0x100869f0.)
GlmUnsignedLong RGemObjectClass::StaticGetClassFlags()
{
	return 0;
}
void RGemObjectClass::StaticClassInit()
{
}

/*-----------------------------------------------------------------------------
	Hooks of what has no name the stock DLL exports: the deleting destructors,
	the slots of the attribute and fixup tables, the unknown object's slots.
	(The constructors of RGemObject are hooked: every virtual function of the
	object, of its attribute table and of its fixup table is written.)
-----------------------------------------------------------------------------*/

GLM_HOOK_SYM( 0x100ab520, "??0RGemObject@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100ab650, "??1RGemObject@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x10086f50, "??_GRGemObject@GLM@@UAEPAXI@Z" )
GLM_HOOK_SYM( 0x1008ab30, "??_GRGemObjectClass@GLM@@UAEPAXI@Z" )
GLM_HOOK_SYM( 0x1008a8c0, "??_GRGemObjectDataClass@GLM@@UAEPAXI@Z" )
GLM_HOOK_SYM( 0x100abc60, "?StaticNew@RGemObjectUnknown@GLM@@SAPAVRObject@2@XZ" )
GLM_HOOK_SYM( 0x100abd30, "??1RGemObjectUnknown@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x100abd00, "??_GRGemObjectUnknown@GLM@@UAEPAXI@Z" )
GLM_HOOK_SYM( 0x100ac310, "?GetClass@RGemObjectUnknown@GLM@@UAEPAVRClass@2@XZ" )
GLM_HOOK_SYM( 0x100ab990, "?GemObjGetTypeName@RGemObjectUnknown@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100ab980, "?GemObjGetTypeNameRef@RGemObjectUnknown@GLM@@UAEABVCGemRefString@2@XZ" )

// CGemAttrTable (table 0x1021fd30), slot by slot.
GLM_HOOK_SYM( 0x100a9880, "?AttrRelease@CGemAttrTable@GLM@@UAEXXZ" )
GLM_HOOK_SYM( 0x100a7800, "?AttrSetNotifyModify@CGemAttrTable@GLM@@UAEX_N@Z" )
GLM_HOOK_SYM( 0x100a7810, "?AttrSetNotifyAccess@CGemAttrTable@GLM@@UAEX_N0@Z" )
GLM_HOOK_SYM( 0x100a7830, "?AttrGetCount@CGemAttrTable@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100a7960, "?AttrFind@CGemAttrTable@GLM@@UAEKPBDK@Z" )
GLM_HOOK_SYM( 0x100a7fa0, "?AttrAdd@CGemAttrTable@GLM@@UAEKPBDK@Z" )
GLM_HOOK_SYM( 0x100a7a70, "?AttrRemove@CGemAttrTable@GLM@@UAE_NK@Z" )
GLM_HOOK_SYM( 0x100a7b90, "?AttrGetNextIndex@CGemAttrTable@GLM@@UAEKPBD@Z" )
GLM_HOOK_SYM( 0x100a7cd0, "?AttrGetName@CGemAttrTable@GLM@@UAEPBDK@Z" )
GLM_HOOK_SYM( 0x100a7d10, "?AttrSetName@CGemAttrTable@GLM@@UAE_NKPBD@Z" )
GLM_HOOK_SYM( 0x100a7840, "?AttrGetIndex@CGemAttrTable@GLM@@UAEGK@Z" )
GLM_HOOK_SYM( 0x100a7860, "?AttrSetIndex@CGemAttrTable@GLM@@UAE_NKG@Z" )
GLM_HOOK_SYM( 0x100a7900, "?AttrGetUser@CGemAttrTable@GLM@@UAEKK@Z" )
GLM_HOOK_SYM( 0x100a7920, "?AttrSetUser@CGemAttrTable@GLM@@UAE_NKK@Z" )
GLM_HOOK_SYM( 0x100a7940, "?AttrGetType@CGemAttrTable@GLM@@UAEGK@Z" )
GLM_HOOK_SYM( 0x100a81a0, "?AttrSetInt@CGemAttrTable@GLM@@UAE_NKJ@Z" )
GLM_HOOK_SYM( 0x100a7e00, "?AttrGetInt@CGemAttrTable@GLM@@UAEJKJ@Z" )
GLM_HOOK_SYM( 0x100a8430, "?AttrSetFloat@CGemAttrTable@GLM@@UAE_NKM@Z" )
GLM_HOOK_SYM( 0x100a7ed0, "?AttrGetFloat@CGemAttrTable@GLM@@UAEMKM@Z" )
GLM_HOOK_SYM( 0x100a8580, "?AttrSetString@CGemAttrTable@GLM@@UAE_NKPBD@Z" )
GLM_HOOK_SYM( 0x100a98b0, "?AttrGetString@CGemAttrTable@GLM@@UAEPBDKPBD@Z" )
GLM_HOOK_SYM( 0x100a86b0, "?AttrSetObject@CGemAttrTable@GLM@@UAE_NKPAVRObject@2@@Z" )
GLM_HOOK_SYM( 0x100a99c0, "?AttrGetObject@CGemAttrTable@GLM@@UAEPAVRGemObject@2@KPAV32@@Z" )
GLM_HOOK_SYM( 0x100a87c0, "?AttrAppend@CGemAttrTable@GLM@@UAE_NPAVIGemAttrTable@2@G@Z" )
GLM_HOOK_SYM( 0x100a7750, "??1?$TDatArray@USAttr@CGemAttrTable@GLM@@@GLM@@QAE@XZ" )

// CGemFixupTable (table 0x1021fca0).
GLM_HOOK_SYM( 0x100a6770, "?FixupRelease@CGemFixupTable@GLM@@UAEXXZ" )
GLM_HOOK_SYM( 0x100a5070, "?FixupClear@CGemFixupTable@GLM@@UAE_NXZ" )
GLM_HOOK_SYM( 0x100a60b0, "?FixupGetCount@CGemFixupTable@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100a60c0, "?FixupGetData@CGemFixupTable@GLM@@UAEPAKXZ" )
GLM_HOOK_SYM( 0x100a60d0, "?FixupAddNames@CGemFixupTable@GLM@@UAE_NKK@Z" )
GLM_HOOK_SYM( 0x100a61a0, "?FixupAddObjects@CGemFixupTable@GLM@@UAE_NKK@Z" )
GLM_HOOK_SYM( 0x100a61c0, "?FixupEnd@CGemFixupTable@GLM@@UAE_NXZ" )
GLM_HOOK_SYM( 0x100a60f0, "?FixupAddRun@CGemFixupTable@GLM@@QAE_NKKK@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
