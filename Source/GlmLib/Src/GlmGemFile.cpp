/*=============================================================================
	GlmGemFile.cpp: Golem's .gem files (part 2 of the rewrite): RGemFile, the
	reader of the game's model files (format: analysis/glmlib/GEM-FORMAT.md),
	and the fixups that turn the numbers of a file into names and objects.
	Written from the stock GlmLib.dll; each function names the stock function
	it is.

	Not written (tool side, not reached by the game): GemFileSave,
	StaticFindFile, GemFileGetFolder.
=============================================================================*/

#include "GlmGemPrivate.h"

namespace GLM
{

class RGemImageList
{
public:
	static RGemImageList* StaticGetInstance();
};

// The records of a file, as GemFileLoad reads them (GEM-FORMAT.md).
struct SGemFileHeader
{
	GlmUnsignedLong	mMagic;				// 0x00: 'LGEM'
	unsigned char	mVersionMajor;		// 0x04: 1
	unsigned char	mVersionMinor;		// 0x05: 0
	unsigned short	mRetailUnknown06;
	GlmUnsignedLong	mFileSize;			// 0x08 (not read)
	GlmUnsignedLong	mNameBytes;			// 0x0c
	GlmUnsignedLong	mNameCount;			// 0x10
	GlmUnsignedLong	mNameOffset;		// 0x14
	GlmUnsignedLong	mObjectCount;		// 0x18
	GlmUnsignedLong	mObjectOffset;		// 0x1c
	GlmUnsignedLong	mLinkCount;			// 0x20
	GlmUnsignedLong	mLinkOffset;		// 0x24
	GlmUnsignedLong	mFixupCount;		// 0x28
	GlmUnsignedLong	mFixupOffset;		// 0x2c
	GlmUnsignedLong	mAttrCount;			// 0x30
	GlmUnsignedLong	mAttrOffset;		// 0x34
	GlmUnsignedLong	mRetailUnknown38[17];
	GlmUnsignedLong	mBuildKey;			// 0x7c
};
struct SGemFileObject
{
	GlmUnsignedLong	mName;				// 0x00
	GlmUnsignedLong	mTypeName;			// 0x04
	unsigned short	mDataVersion;		// 0x08
	unsigned short	mRetailUnknown0a;
	GlmUnsignedLong	mRetailUnknown0c;
	GlmUnsignedLong	mDataSize;			// 0x10
	GlmUnsignedLong	mDataOffset;		// 0x14
	GlmUnsignedLong	mFixupCount;		// 0x18
	GlmUnsignedLong	mFirstFixup;		// 0x1c
	GlmUnsignedLong	mAttrCount;			// 0x20
	GlmUnsignedLong	mFirstAttr;			// 0x24
	GlmUnsignedLong	mRetailUnknown28[2];
	unsigned char	mDataHash[16];		// 0x30
};
struct SGemFileLink
{
	GlmUnsignedLong	mName;				// 0x00
	GlmUnsignedLong	mTypeName;			// 0x04
	GlmUnsignedLong	mRetailUnknown08[2];
};
struct SGemFileAttr
{
	GlmUnsignedLong	mData[4];			// the first 16 bytes of CGemAttrTable::SAttr
};
GLM_LAYOUT( sizeof(SGemFileHeader)==0x80 && sizeof(SGemFileObject)==0x40 && sizeof(SGemFileLink)==0x10 );

/*-----------------------------------------------------------------------------
	RGemFile: making and the class.
-----------------------------------------------------------------------------*/

// (The constructor of a link: stock 0x100a6d80.)
RGemFile::SLink::SLink()
:	mObject( (RObject*)0 )
{
}

// (Stock 0x100ab750: not read from disk yet.)
RGemFile::RGemFile()
:	mFlags( GEMFILE_InMemoryOnly ), mReloaded( 0 )
{
}
GLM_HOOK_SYM( 0x100ab750, "??0RGemFile@GLM@@QAE@XZ" )

// (Stock 0x100ab7d0.)
RGemFile::~RGemFile()
{
	GemFileClose();
	RGemTreeItem::GemItemSetName( CGemRefString() );
}
GLM_HOOK_SYM( 0x100ab7d0, "??1RGemFile@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x10087080, "??_GRGemFile@GLM@@UAEPAXI@Z" )

// (Stock 0x10086fb0: always the size of a file, zeroed.)
void* RGemFile::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemFile) );
	memset( Memory, 0, sizeof(RGemFile) );
	return Memory;
}

// (Stock 0x10086fd0.)
void RGemFile::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}

// (Stock 0x10087f10.)
RGemFile* RGemFile::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemFile) );
	memset( Memory, 0, sizeof(RGemFile) );
	return Memory ? GlmConstruct<RGemFile>( Memory ) : 0;
}
GLM_HOOK( 0x10087f10, RGemFile::StaticNew )

// (Stock 0x10086ff0.)
GlmUnsignedLong RGemFile::StaticGetClassFlags()
{
	return 0;
}

// (Stock 0x10087000: nothing.)
void RGemFile::StaticClassInit()
{
}

// (Stock 0x1008b020; GetClass, 0x1008b390, is the same code.)
RClass* RGemFile::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RGemFile", RGemTreeItem::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemTreeItem::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x1008b020, RGemFile::StaticGetClass )

RClass* RGemFile::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1008b390, "?GetClass@RGemFile@GLM@@UAEPAVRClass@2@XZ" )

/*-----------------------------------------------------------------------------
	RGemFile: state.
-----------------------------------------------------------------------------*/

// (Stock 0x10087010.)
bool RGemFile::GemItemGetModified()
{
	return (mFlags & GEMFILE_Modified)!=0;
}
GLM_HOOK_SYM( 0x10087010, "?GemItemGetModified@RGemFile@GLM@@UAE_NXZ" )

// (Stock 0x10087020.)
bool RGemFile::GemFileIsInMemoryOnly()
{
	return (mFlags & GEMFILE_InMemoryOnly)!=0;
}

// (Stock 0x10087030.)
bool RGemFile::GemFileHasBrokenLinks()
{
	return (mFlags & GEMFILE_BrokenLinks)!=0;
}

// A link's object was redirected: the file is modified. (Stock 0x10087040.)
void RGemFile::RefPtrOwnerPtrModified()
{
	mFlags |= GEMFILE_Modified;
	GemItemPostEvent( GEMITEM_Modified );
}
GLM_HOOK_SYM( 0x10087040, "?RefPtrOwnerPtrModified@RGemFile@GLM@@UAEXXZ" )

// (Stock 0x100a9020.)
bool RGemFile::GemFileSetModified()
{
	mFlags |= GEMFILE_Modified;
	GemItemPostEvent( GEMITEM_Modified );
	return true;
}
GLM_HOOK( 0x100a9020, RGemFile::GemFileSetModified )

// (Stock 0x100a6480.)
CDatString RGemFile::RefPtrOwnerGetName()
{
	CDatString Name;
	Name.Printf( (char*)"File: %s", *GemItemGetFullName( false ) );
	return Name;
}
GLM_HOOK_SYM( 0x100a6480, "?RefPtrOwnerGetName@RGemFile@GLM@@UAE?AVCDatString@2@XZ" )

// (Stock 0x100aa100.)
GlmUnsignedLong RGemFile::GemItemGetImageListIndex( bool )
{
	if( mFlags & GEMFILE_BrokenLinks )
	{
		RGemImageList::StaticGetInstance();
		return 2;
	}
	RGemImageList::StaticGetInstance();
	return 1;
}
GLM_HOOK_SYM( 0x100aa100, "?GemItemGetImageListIndex@RGemFile@GLM@@UAEK_N@Z" )

//
// The file in source control: its path below the workspace's project root, bound in the workspace's database
// (0 when the workspace has none). (Stock 0x100a9040.)
//
RVssFile* RGemFile::GemFileCreateVssFile()
{
	CDatString Path;
	Path = GemItemGetName();
	for( RGemTreeItem* Item = mParent; Item; Item = Item->mParent )
	{
		RGemWorkspaceFolder* Workspace = GlmCast<RGemWorkspaceFolder>( Item );
		if( !Workspace )
		{
			CDatString Name;
			Name = Item->GemItemGetName();
			Path = *(Name + "/" + Path);
			continue;
		}
		void* Database = Workspace->mVssDatabase;
		if( !Database )
			return 0;
#if !U2_STOCK_ABI
		// (Natively there is no source control: VSS_CreateDatabase, GlmTool.cpp, makes no database, so this is not
		// reached. Its classes are the editor's, called by MSVC slot numbers below.)
		return 0;
#else
		CDatString Root;
		Root = *Workspace->mVssProjectRoot;
		Path = *(Root + "/" + Path);
		RObject* VssItem = ((RObject* (__thiscall*)( void*, const char* ))(*(void***)Database)[9])( Database, *Path );
		if( !VssItem )
			return 0;
		if( RVssFile* File = GlmCast<RVssFile>( VssItem ) )
			return File;
		((void* (__thiscall*)( void*, unsigned int ))(*(void***)VssItem)[2])( VssItem, 1 );
		return 0;
#endif
	}
	return 0;
}
GLM_HOOK( 0x100a9040, RGemFile::GemFileCreateVssFile )

// Whether the file may be modified: checked out of source control when it is there. (Stock 0x100aae10.)
bool RGemFile::GemFileRequestModify()
{
	RVssFile* File = GemFileCreateVssFile();
	if( !File )
		return true;
#if !U2_STOCK_ABI
	return true;	// (natively never reached: no source control, see GemFileCreateVssFile)
#else
	bool CheckedOut;
	bool Result = ((bool (__thiscall*)( void*, bool* ))(*(void***)File)[9])( File, &CheckedOut );
	((void* (__thiscall*)( void*, unsigned int ))(*(void***)File)[2])( File, 1 );
	return Result ? CheckedOut : false;
#endif
}
GLM_HOOK( 0x100aae10, RGemFile::GemFileRequestModify )

/*-----------------------------------------------------------------------------
	RGemFile: fixups.
-----------------------------------------------------------------------------*/

//
// A name of the file: loading (Save false), the file's name number becomes the name; saving, the name becomes a
// name number of the file (added when the file has none of it yet). (Stock 0x100a6e50.)
//
bool RGemFile::GemFileApplyStringFixup( GlmUnsignedLong* Place, bool Save )
{
	if( !Save )
	{
		*Place = mNames.mData[*Place].mIndex;
		return true;
	}
	for( GlmUnsignedLong i=0; i<mNames.mCount; i++ )
		if( *Place==mNames.mData[i].mIndex )
		{
			*Place = i;
			return true;
		}
	CGemRefString Name( *Place );
	GlmUnsignedLong Index = mNames.AddUninitialized( 1 );
	GlmConstruct<CGemRefString>( &mNames.mData[Index] );
	mNames.mData[Index] = Name;
	*Place = Index;
	return true;
}
GLM_HOOK_SYM( 0x100a6e50, "?GemFileApplyStringFixup@RGemFile@GLM@@AAE_NPAK_N@Z" )

//
// An object of the file or of a link (GEM-FORMAT.md: n > 0 the file's object n-1, n < 0 link -n-1). Loading, the
// number becomes the object; a link's object is not known before GemFilePostLoad, so with Defer the place is
// kept for it. Saving, the object becomes a number (a link is added for an object of another file). (Stock
// 0x100a7130.)
//
bool RGemFile::GemFileApplyObjectFixup( GlmUnsignedLong* Place, bool Defer, bool Save )
{
	GlmUnsignedLong Value = *Place;
	if( !Value )
		return true;
	if( !Save )
	{
		if( (GlmLong)Value > 0 )
		{
			*Place = GemFixupValue( mObjects.mData[Value-1].mLink->mObject );
			return true;
		}
		SLink& Link = mLinks.mData[-(GlmLong)Value-1];
		if( !Defer )
		{
			*Place = GemFixupValue( Link.mObject.mLink->mObject );
			return true;
		}
		GlmUnsignedLong Index = Link.mPlaces.AddUninitialized( 1 );
		Link.mPlaces.mData[Index] = Place;
		return true;
	}
	for( GlmUnsignedLong i=0; i<mObjects.mCount; i++ )
		if( Value==GemFixupValue( mObjects.mData[i].mLink->mObject ) )
		{
			*Place = i+1;
			return true;
		}
	for( GlmUnsignedLong i=0; i<mLinks.mCount; i++ )
		if( Value==GemFixupValue( mLinks.mData[i].mObject.mLink->mObject ) )
		{
			*Place = -(GlmLong)i-1;
			return true;
		}
	GlmUnsignedLong Index = mLinks.Add( 1 );
	SLink& Link = mLinks.mData[Index];
	RGemObject* Object = (RGemObject*)GemFixupObject( *Place );
	Link.mObject.Set( Object );
	Link.mObject.mLink->mOwner = this;
	Link.mTypeName = Object->GemObjGetTypeName();
	Link.mName = Object->GemItemGetName();
	*Place = -(GlmLong)Index-1;
	return true;
}
GLM_HOOK_SYM( 0x100a7130, "?GemFileApplyObjectFixup@RGemFile@GLM@@AAE_NPAK_N1@Z" )

// The fixup commands of Table applied to Data (GEM-FORMAT.md, fixup table). (Stock 0x100a7380.)
bool RGemFile::GemFileApplyFixupTable( IGemFixupTable* Table, void* Data, bool Defer, bool Save )
{
	if( !Table || !Data )
		return false;
	GlmUnsignedLong Count = Table->FixupGetCount();
	GlmUnsignedLong* Commands = Table->FixupGetData();
	GlmUnsignedLong High = 0;
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		GlmUnsignedLong Command = Commands[i];
		GlmUnsignedLong Kind = Command & 0xf0000000;
		if( Kind<=0x80000000 )
		{
			if( Kind==0x80000000 )
				High = Command << 16;
			else if( Kind==0x40000000 || Kind==0x50000000 )
			{
				GlmUnsignedLong* Place = (GlmUnsignedLong*)((char*)Data + ((Command & 0xffff) | High));
				GlmUnsignedLong Num = ((Command >> 16) & 0xfff) + 1;
				if( Kind==0x40000000 )
					for( ; Num; Num--, Place++ )
						GemFileApplyStringFixup( Place, Save );
				else if( Kind==0x50000000 )
					for( ; Num; Num--, Place++ )
						GemFileApplyObjectFixup( Place, Defer, Save );
			}
		}
		else if( Kind==0xf0000000 )
			return true;
	}
	return true;
}
GLM_HOOK_SYM( 0x100a7380, "?GemFileApplyFixupTable@RGemFile@GLM@@AAE_NPAVIGemFixupTable@2@PAX_N2@Z" )

/*-----------------------------------------------------------------------------
	RGemFile: loading.
-----------------------------------------------------------------------------*/

// Every object deleted, the names, objects and links let go of. (Stock 0x100a76b0.)
bool RGemFile::GemFileClose()
{
	for( FGemChildIterator It( this ); It; ++It )
		delete *It;
	mFlags = 0;
	mNames.Remove( 0, mNames.mCount );
	mNames.Shrink();
	mObjects.Remove( 0, mObjects.mCount );
	mObjects.Shrink();
	mLinks.Remove( 0, mLinks.mCount );
	mLinks.Shrink();
	return true;
}
GLM_HOOK_SYM( 0x100a76b0, "?GemFileClose@RGemFile@GLM@@AAE_NXZ" )

//
// Reads the file's tables (GEM-FORMAT.md): its objects become its children, with their attributes and the
// places of the names and objects in their data; the data itself is read when it is asked for
// (RGemObject::GemObjGetData), the links once every file is loaded (GemFilePostLoad). A file that has objects
// already is loaded into a second file, which GemWorkspaceEndFileLoading puts in its place. (Stock 0x100ac320.)
//
bool RGemFile::GemFileLoad()
{
	RGemWorkspaceFolder* Workspace = GemItemGetWorkspace();
	if( !Workspace )
		return false;
	GlmUnsignedLong Children = 0;
	for( TDatTreeItem<RGemTreeItem>* Link = mChildPrev; Link!=ChildHead(); Link = Link->mPrev )
		Children++;
	if( Children )
	{
		mReloaded = StaticNew();
		mReloaded->GemItemSetName( CGemRefString( GemItemGetName() ) );
		mReloaded->TreeSetParent( mParent, false );
		if( !mReloaded->GemFileLoad() )
		{
			if( mReloaded )
				delete mReloaded;
			mReloaded = 0;
			return false;
		}
		Workspace->mLoadedFiles.mData[Workspace->mLoadedFiles.mCount-1] = this;
		return true;
	}

	IFileRead* File = DISK_OpenFileRead( *GemItemGetFullName( true ) );
	if( !File )
		return false;
	SGemFileHeader Header;
	if( !File->FileRead( &Header, sizeof(Header) ) )
		goto Fail;
	if( Header.mMagic!=0x4d45474c || Header.mVersionMajor!=1 || Header.mVersionMinor>0 )
	{
		LOG_Logf( (char*)"GemFileLoad header/version mismatch" );
		goto Fail;
	}
	if( Header.mBuildKey )
		LOG_Logf( (char*)"\"%s\" : Unauthorized IHV build (0x%08x) .gem file", GemItemGetName(), Header.mBuildKey );

	// The names.
	if( Header.mNameCount )
	{
		File->FileSeek( Header.mNameOffset );
		TDatArray<unsigned char> Names( Header.mNameBytes );
		if( !File->FileRead( Names.mData, Header.mNameBytes ) )
			goto Fail;
		GlmUnsignedLong First = mNames.AddUninitialized( Header.mNameCount );
		for( GlmUnsignedLong i=First; i<First+Header.mNameCount; i++ )
			GlmConstruct<CGemRefString>( &mNames.mData[i] );
		const char* Text = (const char*)Names.mData;
		for( GlmUnsignedLong i=0; i<Header.mNameCount; i++ )
		{
			mNames.mData[i] = Text;
			Text += strlen( Text )+1;
		}
	}
	{
		// The objects: made by class name, an unknown class as RGemObjectUnknown.
		TDatArray<SGemFileObject> Objects;
		if( Header.mObjectCount )
		{
			Objects.AddUninitialized( Header.mObjectCount );
			File->FileSeek( Header.mObjectOffset );
			if( !File->FileRead( Objects.mData, Header.mObjectCount << 6 ) )
				goto Fail;
			for( GlmUnsignedLong i=0; i<Header.mObjectCount; i++ )
			{
				GemFileApplyStringFixup( &Objects.mData[i].mName, false );
				GemFileApplyStringFixup( &Objects.mData[i].mTypeName, false );
			}
			GlmUnsignedLong First = mObjects.AddUninitialized( Header.mObjectCount );
			for( GlmUnsignedLong i=First; i<First+Header.mObjectCount; i++ )
				::new( &mObjects.mData[i], GlmPlacement ) CRefPtr( (RObject*)0 );
			for( GlmUnsignedLong i=0; i<Header.mObjectCount; i++ )
			{
				SGemFileObject& Record = Objects.mData[i];
				if( !Record.mTypeName )
					continue;
				RGemObjectClass* Class;
				{
					CGemRefString TypeName( Record.mTypeName );
					Class = RGemObjectClass::StaticFindObjectClass( TypeName );
				}
				if( !Class )
					Class = RGemObjectUnknown::StaticGetClass();
				RGemObject* Object = GlmCast<RGemObject>( Class->mStaticNew() );
				if( !Object )
					continue;
				if( Class==RGemObjectUnknown::StaticGetClass() )
					GlmCast<RGemObjectUnknown>( Object )->mTypeName = Record.mTypeName;
				Object->GemItemSetName( CGemRefString( Record.mName ) );
				Object->mDataVersion = Record.mDataVersion;
				Object->mDataSize = Record.mDataSize;
				Object->mDataOffset = Record.mDataOffset;
				memcpy( Object->mDataHash, Record.mDataHash, sizeof(Object->mDataHash) );
				Object->TreeSetParent( this, false );
				mObjects.mData[i].Set( Object );
				mObjects.mData[i].mLink->mOwner = this;
			}
		}

		// The links: objects of other files, found in GemFilePostLoad.
		TDatArray<SGemFileLink> Links;
		if( Header.mLinkCount )
		{
			Links.AddUninitialized( Header.mLinkCount );
			File->FileSeek( Header.mLinkOffset );
			if( !File->FileRead( Links.mData, Header.mLinkCount << 4 ) )
				goto Fail;
			for( GlmUnsignedLong i=0; i<Header.mLinkCount; i++ )
			{
				GemFileApplyStringFixup( &Links.mData[i].mName, false );
				GemFileApplyStringFixup( &Links.mData[i].mTypeName, false );
			}
			mLinks.Add( Header.mLinkCount );
			for( GlmUnsignedLong i=0; i<Header.mLinkCount; i++ )
			{
				mLinks.mData[i].mObject.mLink->mOwner = this;
				mLinks.mData[i].mTypeName = Links.mData[i].mTypeName;
				mLinks.mData[i].mName = Links.mData[i].mName;
			}
		}

		// Each object's fixups (applied to its data when the data is read).
		if( Header.mFixupCount )
			for( GlmUnsignedLong i=0; i<Header.mObjectCount; i++ )
			{
				RGemObject* Object = GlmCast<RGemObject>( mObjects.mData[i].mLink->mObject );
				if( !Object || !Objects.mData[i].mFixupCount )
					continue;
				CGemFixupTable* Fixups = (CGemFixupTable*)Object->mFixups;
				Fixups->mCommands.SetCountExact( Objects.mData[i].mFixupCount );
				File->FileSeek( Header.mFixupOffset + Objects.mData[i].mFirstFixup*4 );
				File->FileRead( Fixups->mCommands.mData, Fixups->mCommands.mCount*4 );
				Fixups->mLast = ~0u;
			}

		// Each object's attributes, as the file has them (made live in GemFilePostLoad).
		if( Header.mAttrCount )
			for( GlmUnsignedLong i=0; i<Header.mObjectCount; i++ )
			{
				RGemObject* Object = GlmCast<RGemObject>( mObjects.mData[i].mLink->mObject );
				if( !Object || !Objects.mData[i].mAttrCount )
					continue;
				File->FileSeek( Header.mAttrOffset + Objects.mData[i].mFirstAttr*16 );
				TDatArray<SGemFileAttr> Records( Objects.mData[i].mAttrCount );
				File->FileRead( Records.mData, Records.mCount << 4 );
				TDatArray<CGemAttrTable::SAttr>& Attrs = ((CGemAttrTable*)Object->mAttributes)->mAttrs;
				Attrs.Remove( 0, Attrs.mCount );
				Attrs.Shrink();
				Attrs.Add( Records.mCount );
				Attrs.Shrink();
				for( GlmUnsignedLong j=0; j<Attrs.mCount; j++ )
				{
					memcpy( &Attrs.mData[j], &Records.mData[j], sizeof(SGemFileAttr) );
					Attrs.mData[j].mObject.mLink->mOwner = Object;
					Attrs.mData[j].mUser = 0;
				}
				for( GlmUnsignedLong j=0; j<Attrs.mCount; j++ )
				{
					CGemAttrTable::SAttr& Attr = Attrs.mData[j];
					GemFileApplyStringFixup( &Attr.mFileName, false );
					if( Attr.mType==IGemAttrTable::ATTR_String )
						GemFileApplyStringFixup( &Attr.mFileValue, false );
					else if( Attr.mType==IGemAttrTable::ATTR_Object )
						GemFileApplyObjectFixup( &Attr.mFileValue, true, false );
				}
			}

		File->FileClose();
		mFlags &= ~GEMFILE_InMemoryOnly;
		GlmUnsignedLong Index = Workspace->mLoadedFiles.AddUninitialized( 1 );
		Workspace->mLoadedFiles.mData[Index] = this;
		return true;
	}
Fail:
	File->FileClose();
	GemFileClose();
	return false;
}
GLM_HOOK( 0x100ac320, RGemFile::GemFileLoad )

//
// After every file of the workspace is loaded: each link's object found (a missing one is logged and the file
// marked as having broken links) and put in the places kept for it, and the objects' attributes made live.
// (Stock 0x100aa130.)
//
bool RGemFile::GemFilePostLoad()
{
	bool Broken = false;
	for( GlmUnsignedLong i=0; i<mLinks.mCount; i++ )
	{
		SLink& Link = mLinks.mData[i];
		Link.mObject.Set( RGemObject::StaticFindObject( Link.mTypeName, Link.mName ) );
		if( !GlmCast<RGemObject>( Link.mObject.mLink->mObject ) )
		{
			LOG_Logf( (char*)"%s: Unable to locate %s'%s'", GemItemGetName(), *Link.mTypeName, *Link.mName );
			Broken = true;
		}
		for( GlmUnsignedLong j=0; j<Link.mPlaces.mCount; j++ )
			*Link.mPlaces.mData[j] = GemFixupValue( GlmCast<RGemObject>( Link.mObject.mLink->mObject ) );
		if( Link.mPlaces.mCount || Link.mPlaces.mAlloc )
		{
			Link.mPlaces.mAlloc = 0;
			Link.mPlaces.mCount = 0;
			Link.mPlaces.mElemSize = sizeof(GlmUnsignedLong*);
			if( Link.mPlaces.mData )
				MEM_GetAlloc()->MemFree( Link.mPlaces.mData );
			Link.mPlaces.mData = 0;
		}
	}
	for( GlmUnsignedLong i=0; i<mObjects.mCount; i++ )
	{
		RGemObject* Object = GlmCast<RGemObject>( mObjects.mData[i].mLink->mObject );
		if( Object && Object->mAttributes )
			((CGemAttrTable*)Object->mAttributes)->AttrPostLoad();
	}
	if( Broken )
		mFlags |= GEMFILE_BrokenLinks;
	return true;
}
GLM_HOOK( 0x100aa130, RGemFile::GemFilePostLoad )

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ > 4
/*-----------------------------------------------------------------------------
	Objects in the words of .gem data where addresses are wider than 32 bits
	(GemFixupValue, GlmGem.h; no stock code: the stock word holds the address).
-----------------------------------------------------------------------------*/

// Number n is GFixupObjects[n-1]; a hash table of the objects (open addressing, by address; 0: a free entry) finds
// an object's number. A number is never given back: a word that holds it may outlive the object, as a stock word
// holding a freed address does, and an object made later at the same address gets the same number, as it would
// get the same address there.
static RObject** GFixupObjects = 0;
static GlmUnsignedLong GFixupCount = 0, GFixupAlloc = 0;
static GlmUnsignedLong* GFixupHash = 0;
static GlmUnsignedLong GFixupHashSize = 0;		// a power of two, more than twice the count

static GlmUnsignedLong FixupHashSlot( RObject* Object )
{
	uint64_t Bits = (uint64_t)(uintptr_t)Object;
	Bits ^= Bits >> 33;
	Bits *= 0xff51afd7ed558ccdull;
	Bits ^= Bits >> 33;
	return (GlmUnsignedLong)Bits & (GFixupHashSize-1);
}

GlmUnsignedLong GemFixupValue( RObject* Object )
{
	if( !Object )
		return 0;
	if( GFixupHashSize )
		for( GlmUnsignedLong Slot = FixupHashSlot( Object ); GFixupHash[Slot]; Slot = (Slot+1) & (GFixupHashSize-1) )
			if( GFixupObjects[GFixupHash[Slot]-1]==Object )
				return GFixupHash[Slot];
	if( GFixupCount==GFixupAlloc )
	{
		GFixupAlloc = GFixupAlloc ? GFixupAlloc*2 : 4096;
		if( GFixupObjects )
			GFixupObjects = (RObject**)MEM_GetAlloc()->MemRealloc( GFixupObjects, GFixupAlloc*sizeof(RObject*) );
		else
			GFixupObjects = (RObject**)MEM_GetAlloc()->MemMalloc( GFixupAlloc*sizeof(RObject*) );
	}
	GFixupObjects[GFixupCount++] = Object;
	if( GFixupCount*2 >= GFixupHashSize )
	{
		// A table twice as big, every number in it again.
		if( GFixupHash )
			MEM_GetAlloc()->MemFree( GFixupHash );
		GFixupHashSize = GFixupHashSize ? GFixupHashSize*2 : 8192;
		GFixupHash = (GlmUnsignedLong*)MEM_GetAlloc()->MemMalloc( GFixupHashSize*sizeof(GlmUnsignedLong) );
		memset( GFixupHash, 0, GFixupHashSize*sizeof(GlmUnsignedLong) );
		for( GlmUnsignedLong n=1; n<GFixupCount; n++ )
		{
			GlmUnsignedLong Slot = FixupHashSlot( GFixupObjects[n-1] );
			while( GFixupHash[Slot] )
				Slot = (Slot+1) & (GFixupHashSize-1);
			GFixupHash[Slot] = n;
		}
	}
	GlmUnsignedLong Slot = FixupHashSlot( Object );
	while( GFixupHash[Slot] )
		Slot = (Slot+1) & (GFixupHashSize-1);
	GFixupHash[Slot] = GFixupCount;
	return GFixupCount;
}

RObject* GemFixupObject( GlmUnsignedLong Value )
{
	if( !Value )
		return 0;
	if( Value>GFixupCount )
	{
		// (Not a number given out: a word the fixups did not reach. The stock code would take it for an address.)
		LOG_Logf( (char*)"!!GemFixupObject: %u is not an object's number", Value );
		return 0;
	}
	return GFixupObjects[Value-1];
}
#endif

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
