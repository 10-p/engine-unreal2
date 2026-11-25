/*=============================================================================
	GlmGem.h: Golem's gem objects and files, written by hand from the stock
	GlmLib.dll (part 2 of the rewrite, <work folder>/analysis/glmlib/MAP.md):
	the workspace tree (items, folders, files, objects and their data), the
	class objects of objects and data, attribute and fixup tables, and the
	.gem reader (format: analysis/glmlib/GEM-FORMAT.md).

	Layouts are the stock DLL's, checked by the static_asserts at the end;
	where a member is read is said with the stock address of the code that
	shows it. Names the stock DLL does not give (members, the slots of the
	attribute and fixup tables) are mine and marked "(name?)" where the
	meaning is not settled.
=============================================================================*/

#ifndef _INC_GLMGEM
#define _INC_GLMGEM

namespace GLM
{

class RGemTreeItem;
class RGemFolder;
class RGemWorkspaceFolder;
class RGemFile;
class RGemObject;
class RGemObjectData;
class RGemObjectClass;
class RGemObjectDataClass;
class WDialogClass;
class RVssFile;
class RVssProject;
class RVssDatabase;

//
// The library's cast: Object as an object of class T (or of the interface T), or nothing. Inline in the stock
// headers; out-of-line copies are reached for some classes (e.g. stock 0x1008b1a0 RGemObject, 0x100a8a20
// RGemWorkspaceFolder, 0x100a8a40 RGemObjectData).
//
template<class T> inline T* GlmCast( RObject* Object )
{
	if( !Object )
		return 0;
	return (T*)Object->Cast( (RClass*)T::StaticGetClass() );
}

//
// An object in a 32-bit word of a .gem object's data or attributes. The file has the object's number there, which
// the load's fixups (RGemFile::GemFileApplyObjectFixup) replace by the object; the data classes read the word back
// as the object. The stock code writes the object's address into the word, and so does ours where addresses are
// 32 bits. Where they are wider, the word gets a number of the object instead (one, from 1 on, for each object ever
// put into a word: GlmGemFile.cpp). GemFixupValue is what goes into a word for Object, GemFixupObject the object a
// word holds; 0 is no object either way.
//
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ > 4
GlmUnsignedLong GemFixupValue( RObject* Object );
RObject* GemFixupObject( GlmUnsignedLong Value );
#else
inline GlmUnsignedLong GemFixupValue( RObject* Object ) { return (GlmUnsignedLong)Object; }
inline RObject* GemFixupObject( GlmUnsignedLong Value ) { return (RObject*)Value; }
#endif

/*-----------------------------------------------------------------------------
	Attribute and fixup tables.
-----------------------------------------------------------------------------*/

//
// The named values of an object (a model's VertexCount, a blueprint's Scripts[1]): an attribute is a handle, its
// index in the table plus one (0: none). The stock DLL has one implementation (CGemAttrTable below, table
// 0x1021fd30); the slot names are mine (none are exported).
//
class IGemAttrTable
{
public:
	enum EAttrType
	{
		ATTR_None	= 0,		// a free entry
		ATTR_Int	= 1,
		ATTR_Float	= 2,
		ATTR_String	= 3,
		ATTR_Object	= 4,
	};
	virtual void AttrRelease() = 0;													// 0: deletes the table
	virtual void AttrSetNotifyModify( bool Notify ) = 0;							// 1 (name?) changes ask the owner first and tell it after
	virtual void AttrSetNotifyAccess( bool Set, bool Get ) = 0;					// 2 (name?) the owner's GemObjAttributeSet/Get are called
	virtual GlmUnsignedLong AttrGetCount() = 0;										// 3: entries, free ones included
	virtual GlmUnsignedLong AttrFind( const char* Name, GlmUnsignedLong Index ) = 0;	// 4
	virtual GlmUnsignedLong AttrAdd( const char* Name, GlmUnsignedLong Index ) = 0;		// 5 (name?)
	virtual bool AttrRemove( GlmUnsignedLong Attr ) = 0;								// 6
	virtual GlmUnsignedLong AttrGetNextIndex( const char* Name ) = 0;					// 7 (name?) one more than the highest index of Name (wildcards)
	virtual const char* AttrGetName( GlmUnsignedLong Attr ) = 0;						// 8
	virtual bool AttrSetName( GlmUnsignedLong Attr, const char* Name ) = 0;			// 9
	virtual unsigned short AttrGetIndex( GlmUnsignedLong Attr ) = 0;					// 10
	virtual bool AttrSetIndex( GlmUnsignedLong Attr, unsigned short Index ) = 0;		// 11
	virtual GlmUnsignedLong AttrGetUser( GlmUnsignedLong Attr ) = 0;					// 12 (name?) flags; 4: GemObjAttributeGet on reading
	virtual bool AttrSetUser( GlmUnsignedLong Attr, GlmUnsignedLong Value ) = 0;		// 13 (name?)
	virtual unsigned short AttrGetType( GlmUnsignedLong Attr ) = 0;					// 14: an EAttrType
	virtual bool AttrSetInt( GlmUnsignedLong Attr, GlmLong Value ) = 0;					// 15
	virtual GlmLong AttrGetInt( GlmUnsignedLong Attr, GlmLong Default ) = 0;				// 16
	virtual bool AttrSetFloat( GlmUnsignedLong Attr, float Value ) = 0;				// 17
	virtual float AttrGetFloat( GlmUnsignedLong Attr, float Default ) = 0;			// 18
	virtual bool AttrSetString( GlmUnsignedLong Attr, const char* Value ) = 0;		// 19
	virtual const char* AttrGetString( GlmUnsignedLong Attr, const char* Default ) = 0;	// 20
	virtual bool AttrSetObject( GlmUnsignedLong Attr, RObject* Value ) = 0;			// 21
	virtual RGemObject* AttrGetObject( GlmUnsignedLong Attr, RGemObject* Default ) = 0;	// 22
	virtual bool AttrAppend( IGemAttrTable* Other, unsigned short IndexOffset ) = 0;	// 23 (name?) Other's attributes added, their indices moved
};

//
// Where the names and object references are inside an object's data (GEM-FORMAT.md, fixup table): commands as
// GemFileApplyFixupTable reads them. One implementation (CGemFixupTable below, table 0x1021fca0); names mine.
//
class IGemFixupTable
{
public:
	virtual void FixupRelease() = 0;											// 0: deletes the table
	virtual bool FixupClear() = 0;												// 1
	virtual GlmUnsignedLong FixupGetCount() = 0;									// 2: commands
	virtual GlmUnsignedLong* FixupGetData() = 0;									// 3: the commands (0 when there are none)
	virtual bool FixupAddNames( GlmUnsignedLong Offset, GlmUnsignedLong Count ) = 0;	// 4
	virtual bool FixupAddObjects( GlmUnsignedLong Offset, GlmUnsignedLong Count ) = 0;	// 5
	virtual bool FixupEnd() = 0;												// 6: the end command; no more can be added
	virtual CDatString FixupGetName() = 0;										// 7 (name?) stock 0x10071d50, an empty string
};

/*-----------------------------------------------------------------------------
	The workspace tree.
-----------------------------------------------------------------------------*/

//
// An item of the workspace's tree (0x38 bytes): an object with a name, the parent's child (TDatTreeItem at 0x14).
// (Stock constructor 0x100a6980, destructor 0x100ab400.)
//
class GLM_API RGemTreeItem : public RObject, public TDatTreeItem<RGemTreeItem>
{
public:
	// What the workspace's event spies are told (GemItemPostEvent; names mine).
	enum EGemTreeItemEvent : int
	{
		GEMITEM_Added		= 1,	// (GemItemSetParent: has a parent now)
		GEMITEM_Removed		= 2,	// (GemItemSetParent: before it leaves its parent)
		GEMITEM_Renamed		= 3,	// (GemItemSetName)
		GEMITEM_Modified	= 4,	// (RGemFile::GemFileSetModified)
		GEMITEM_Reloaded	= 5,	// (a file, GemWorkspaceEndFileLoading)
	};

	CGemRefString	mName;		// 0x34

	virtual CDatString RefPtrOwnerGetName();					// 0 (RObject's)
	virtual void RefPtrOwnerPtrModified();						// 1
	virtual ~RGemTreeItem();									// 2
	virtual RClass* GetClass();									// 3
	virtual const char* GemItemGetName();						// 4
	virtual const CGemRefString& GemItemGetNameRef();			// 5
	virtual void GemItemSetName( const CGemRefString& Name );	// 6
	virtual CDatString GemItemGetFullName( bool Disk );			// 7: with the folders above; Disk: the path on disk
	virtual bool GemItemGetModified();							// 8
	virtual GlmUnsignedLong GemItemGetImageListIndex( bool );		// 9 (the editor's tree view)

	RGemTreeItem();
	RGemTreeItem( const RGemTreeItem& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTreeItem& operator=( const RGemTreeItem& );
	RGemTreeItem* GemItemFindChildNamed( CGemRefString& Name, bool Deep );
	RGemWorkspaceFolder* GemItemGetWorkspace();
	void GemItemPostEvent( EGemTreeItemEvent Event );
	void GemItemSetParent( RGemTreeItem* Parent );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTreeItem* StaticNew();

	// The first child as the stock code takes it (the child list's mChildPrev end; 0 when there is none).
	RGemTreeItem* FirstChild() { return mChildPrev==ChildHead() ? 0 : mChildPrev->mObject; }
private:
	GLM_DATA static RClass* sClass;
};

// A folder of the workspace (0x38 bytes: nothing of its own).
class GLM_API RGemFolder : public RGemTreeItem
{
public:
	virtual CDatString RefPtrOwnerGetName();					// 0
	virtual ~RGemFolder();										// 2
	virtual RClass* GetClass();									// 3
	virtual bool GemItemGetModified();							// 8: a file below is
	virtual GlmUnsignedLong GemItemGetImageListIndex( bool );		// 9

	RGemFolder();
	RGemFolder( const RGemFolder& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemFolder& operator=( const RGemFolder& );
	RVssProject* GemFolderCreateVssProject();
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemFolder* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

/*-----------------------------------------------------------------------------
	Class objects of gem objects and of their data.
-----------------------------------------------------------------------------*/

//
// The class of a gem object (0x94 bytes): its type name in the files (the class name without the R), the class
// of its data, texts and image for the editor, the standard attributes. (Stock constructor 0x1008a920.)
//
class GLM_API RGemObjectClass : public RClass
{
public:
	// A standard attribute of the class (0x14 bytes; GemObjClassGetStdAttrName/Type).
	struct SStdAttr
	{
		CDatString					mName;		// 0x00
		IGemAttrTable::EAttrType	mType;		// 0x10
	};

	CGemRefString			mTypeName;		// 0x54
	CDatString				mLabelText;		// 0x58
	CDatString				mDescription;	// 0x68
	RGemObjectDataClass*	mDataClass;		// 0x78
	GlmUnsignedLong			mImage;			// 0x7c: ~0 none
	void*					mImageData;		// 0x80
	TDatArray<SStdAttr>		mStdAttrs;		// 0x84

	RGemObjectClass();
	RGemObjectClass( const RGemObjectClass& );
	virtual ~RGemObjectClass();						// 2
	virtual RClass* GetClass();						// 3
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemObjectClass& operator=( const RGemObjectClass& );
	void GemObjClassAddStdAttr( const char* Name, IGemAttrTable::EAttrType Type );
	RGemObjectDataClass* GemObjClassGetDataClass();
	const char* GemObjClassGetDescription();
	bool GemObjClassGetImage( GlmUnsignedLong& Image, void*& Data );
	GlmUnsignedLong GemObjClassGetImageListIndex();
	const char* GemObjClassGetLabelText();
	GlmUnsignedLong GemObjClassGetStdAttrCount();
	const char* GemObjClassGetStdAttrName( GlmUnsignedLong Index );
	IGemAttrTable::EAttrType GemObjClassGetStdAttrType( GlmUnsignedLong Index );
	const char* GemObjClassGetTypeName();
	const CGemRefString& GemObjClassGetTypeNameRef();
	void GemObjClassSetDataClass( RGemObjectDataClass* Class );
	void GemObjClassSetDescription( const char* Text );
	void GemObjClassSetImage( GlmUnsignedLong Image, void* Data );
	void GemObjClassSetLabelText( const char* Text );
	void GemObjClassSetTypeName( const char* Name );
	static void StaticClassInit();
	static RGemObjectClass* StaticFindObjectClass( CGemRefString& TypeName );
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemObjectClass* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// The class of an object's data (0x5c bytes): the version it writes, and whether it may be let go of when not
// used (GemWorkspaceFlush). (Stock StaticNew 0x1008adb0, which has the constructor inline.)
//
class GLM_API RGemObjectDataClass : public RClass
{
public:
	GlmUnsignedLong	mVersion;		// 0x54
	bool			mFlushable;		// 0x58: 1

	RGemObjectDataClass();
	RGemObjectDataClass( const RGemObjectDataClass& );
	virtual ~RGemObjectDataClass();					// 2
	virtual RClass* GetClass();						// 3
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemObjectDataClass& operator=( const RGemObjectDataClass& );
	bool GemObjDataClassGetFlushable();
	GlmUnsignedLong GemObjDataClassGetVersion();
	void GemObjDataClassSetFlushable( bool Flushable );
	void GemObjDataClassSetVersion( GlmUnsignedLong Version );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemObjectDataClass* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

/*-----------------------------------------------------------------------------
	Gem objects and their data.
-----------------------------------------------------------------------------*/

//
// An object of a file (0x90 bytes): a model, a blueprint, frames of animation... Its data (RGemObjectData, the
// object's only child) is read from the file the first time it is asked for (GemObjGetData) and may be let go
// of again when it has not been used for a while (GemWorkspaceFlush). (Stock constructor 0x100ab520.)
//
class GLM_API RGemObject : public RGemTreeItem
{
public:
	// A link of a list of objects: the workspace's list of objects whose data can be let go of (0x10 bytes).
	class CFlushLink : public TDatListItem<CFlushLink>
	{
	public:
		RGemObject*		mObject;	// 0x08
		float			mTime;		// 0x0c: the workspace's time when the data was last asked for
		CFlushLink( RGemObject* Object = 0 );
		~CFlushLink();
	};

	CFlushLink			mRetailList38;		// 0x38: a list head (its object 0) (name?)
	CFlushLink			mHashLink;			// 0x48: in the objects' hash table, by "Type'Name'" (StaticFindObject)
	CFlushLink			mFlushLink;			// 0x58: in the workspace's flush list (its object this)
	IGemFixupTable*		mFixups;			// 0x68: the fixups of the data (from the file)
	IGemAttrTable*		mAttributes;		// 0x6c
	bool				mModified;			// 0x70
	bool				mLoading;			// 0x71: while the data reads itself (GemObjGetData then answers 0)
	bool				mNoModify;			// 0x72: the workspace is being closed (GemWorkspaceClosePreventModify)
	GlmUnsignedLong		mDataVersion;		// 0x74: of the data in the file
	GlmUnsignedLong		mDataSize;			// 0x78: in the file (0: no data there)
	GlmUnsignedLong		mDataOffset;		// 0x7c
	unsigned char		mDataHash[16];		// 0x80: MD5 of the data in the file (all 0: not checked)

	virtual CDatString RefPtrOwnerGetName();					// 0
	virtual void RefPtrOwnerPtrModified();						// 1
	virtual ~RGemObject();										// 2
	virtual RClass* GetClass();									// 3
	virtual void GemItemSetName( const CGemRefString& Name );	// 6
	virtual bool GemItemGetModified();							// 8
	virtual GlmUnsignedLong GemItemGetImageListIndex( bool );		// 9
	virtual const char* GemObjGetTypeName();					// 10
	virtual const CGemRefString& GemObjGetTypeNameRef();		// 11
	virtual RGemObjectData* GemObjGetData( bool IfLoaded );		// 12: IfLoaded: only data already read
	virtual RGemObject* GemObjDuplicate();						// 13
	virtual void GemObjInitAttributes();						// 14
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );		// 15
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );		// 16
	virtual bool GemObjSetModified();							// 17
	virtual bool GemObjRequestModify();							// 18
	virtual GlmUnsignedLong GemObjGetEditDialogClassCount();		// 19
	virtual WDialogClass* GemObjGetEditDialogClass( GlmUnsignedLong Index );	// 20
	virtual const char* GemObjGetEditDialogName( GlmUnsignedLong Index );	// 21

	RGemObject();
	RGemObject( const RGemObject& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemObject& operator=( const RGemObject& );
	IGemAttrTable* GemObjCreatePrivateAttributes( IGemAttrTable* Base );
	IGemAttrTable* GemObjGetAttributes();
	RGemFile* GemObjGetFile();
	static void StaticClassInit();
	static RGemObject* StaticFindObject( CGemRefString& TypeName, CGemRefString& Name );
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemObject* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// The objects by "Type'Name'" (STR_Hashi & 0xfff): heads of lists of RGemObject::mHashLink. (A static of the stock
// DLL at 0x1029e200.)
enum { GEM_OBJECT_HASH = 0x1000 };
GLM_VAR( RGemObject::CFlushLink[GEM_OBJECT_HASH], GGemObjectHash, 0x1029e200 )

//
// The data of an object (0x38 bytes here; each data class adds its own). It is the object's child in the tree.
//
class GLM_API RGemObjectData : public RGemTreeItem
{
public:
	virtual CDatString RefPtrOwnerGetName();								// 0
	virtual ~RGemObjectData();												// 2
	virtual RClass* GetClass();												// 3
	virtual GlmUnsignedLong GemObjDataGetVersion();							// 10: the class's
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version ) = 0;	// 11
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups ) = 0;	// 12
	virtual bool GemObjDataGetFlushable();									// 13: the class's

	RGemObjectData();
	RGemObjectData( const RGemObjectData& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemObjectData& operator=( const RGemObjectData& );
	RGemObject* GemObjDataGetObject();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemObjectData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

//
// An object of a class the library does not know (0x94 bytes): it keeps its type name. Not exported; registered
// as "RGemObjectUnknown" (stock 0x100ac290, StaticNew 0x100abc60, table 0x10220060).
//
class RGemObjectUnknown : public RGemObject
{
public:
	CGemRefString	mTypeName;		// 0x90

	virtual ~RGemObjectUnknown();								// 2 (stock 0x100abd30)
	virtual RClass* GetClass();									// 3 (stock 0x100ac310)
	virtual const char* GemObjGetTypeName();					// 10 (stock 0x100ab990)
	virtual const CGemRefString& GemObjGetTypeNameRef();		// 11 (stock 0x100ab980)
	static RGemObjectClass* StaticGetClass();					// (stock 0x100ac290)
	static RObject* StaticNew();								// (stock 0x100abc60)
};

//
// The data of an object of an unknown class (0x4c bytes): its bytes as the file has them, kept for saving. Not
// exported; registered as "RGemObjectDataUnknown" (stock 0x100abb90, StaticNew 0x100abb30, table 0x10220028).
// (Written for the standalone build, GlmStandalone.cpp.)
//
class RGemObjectDataUnknown : public RGemObjectData
{
public:
	TDatArray<unsigned char>	mBytes;		// 0x38 (element size 1 at 0x44)
	GlmUnsignedLong				mVersion;	// 0x48: of the data in the file

	RGemObjectDataUnknown();													// (stock 0x100ab870)
	virtual ~RGemObjectDataUnknown();											// 2 (stock 0x100abc10)
	virtual RClass* GetClass();													// 3 (stock 0x100ac280)
	virtual GlmUnsignedLong GemObjDataGetVersion();								// 10 (stock 0x100ab8c0)
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );		// 11 (stock 0x100ab8d0)
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );	// 12 (stock 0x100ab930)
	static RGemObjectDataClass* StaticGetClass();								// (stock 0x100abb90)
	static RObject* StaticNew();												// (stock 0x100abb30)
};

/*-----------------------------------------------------------------------------
	The implementations of the tables (not exported; names mine).
-----------------------------------------------------------------------------*/

//
// An object's attributes (0x1c bytes; table 0x1021fd30). An entry is 0x20 bytes: the record as the file has it
// (name, value, type, index: GEM-FORMAT.md) and the same live (the name as a reference string, a string value,
// an object value as a reference pointer).
//
class CGemAttrTable : public IGemAttrTable
{
public:
	struct SAttr
	{
		GlmUnsignedLong	mFileName;		// 0x00: as in the file (after the load's fixup: a reference string's index)
		GlmUnsignedLong	mFileValue;		// 0x04: int, float bits, a name or an object (after the fixups: the object)
		unsigned short	mType;			// 0x08: EAttrType; ATTR_None: a free entry
		unsigned short	mIndex;			// 0x0a
		GlmUnsignedLong	mRetailUnknown0c;	// 0x0c
		CGemRefString	mName;			// 0x10
		CGemRefString	mString;		// 0x14
		CRefPtr			mObject;		// 0x18
		GlmUnsignedLong	mUser;			// 0x1c (name?) 4: GemObjAttributeGet before reading
		SAttr();						// (stock 0x100a66d0)
		SAttr( const SAttr& Other );	// (stock 0x100a8380)
		~SAttr();						// (stock 0x100a68e0)
		SAttr& operator=( const SAttr& Other );	// (stock 0x100a80e0)
	};

	RGemObject*			mOwner;			// 0x04
	TDatArray<SAttr>	mAttrs;			// 0x08
	bool				mNotifyModify;	// 0x18: the owner's GemObjRequestModify before a change, GemObjSetModified after
	bool				mNotifySet;		// 0x19: the owner's GemObjAttributeSet after a change (also per attribute: user flag 2)
	bool				mNotifyGet;		// 0x1a: the owner's GemObjAttributeGet before reading (also per attribute: user flag 4)
	bool				mNoNotify;		// 0x1b: neither (the private tables of GemObjCreatePrivateAttributes)

	CGemAttrTable( RGemObject* Owner, bool NoNotify );
	~CGemAttrTable();
	void AttrRelease();
	void AttrSetNotifyModify( bool Notify );
	void AttrSetNotifyAccess( bool Set, bool Get );
	GlmUnsignedLong AttrGetCount();
	GlmUnsignedLong AttrFind( const char* Name, GlmUnsignedLong Index );
	GlmUnsignedLong AttrAdd( const char* Name, GlmUnsignedLong Index );
	bool AttrRemove( GlmUnsignedLong Attr );
	GlmUnsignedLong AttrGetNextIndex( const char* Name );
	const char* AttrGetName( GlmUnsignedLong Attr );
	bool AttrSetName( GlmUnsignedLong Attr, const char* Name );
	unsigned short AttrGetIndex( GlmUnsignedLong Attr );
	bool AttrSetIndex( GlmUnsignedLong Attr, unsigned short Index );
	GlmUnsignedLong AttrGetUser( GlmUnsignedLong Attr );
	bool AttrSetUser( GlmUnsignedLong Attr, GlmUnsignedLong Value );
	unsigned short AttrGetType( GlmUnsignedLong Attr );
	bool AttrSetInt( GlmUnsignedLong Attr, GlmLong Value );
	GlmLong AttrGetInt( GlmUnsignedLong Attr, GlmLong Default );
	bool AttrSetFloat( GlmUnsignedLong Attr, float Value );
	float AttrGetFloat( GlmUnsignedLong Attr, float Default );
	bool AttrSetString( GlmUnsignedLong Attr, const char* Value );
	const char* AttrGetString( GlmUnsignedLong Attr, const char* Default );
	bool AttrSetObject( GlmUnsignedLong Attr, RObject* Value );
	RGemObject* AttrGetObject( GlmUnsignedLong Attr, RGemObject* Default );
	bool AttrAppend( IGemAttrTable* Other, unsigned short IndexOffset );
	void AttrPostLoad();									// (stock 0x100a67a0) the file's records made live
	void AttrSyncRecords();									// (stock 0x100a50b0) the live values back into the records
	bool AttrCopyTo( CGemAttrTable* Other );				// (stock 0x100a74e0) Other's attributes become these
	bool AttrCommit( GlmUnsignedLong Attr, SAttr& Entry, SAttr& Saved );	// (stock 0x100a82f0) a change asked for, or undone
	void AttrBeforeGet( GlmUnsignedLong Attr, SAttr& Entry );	// (inline in the Get slots)
	bool AttrCanModify();									// (stock 0x100a78a0)
	void AttrModified( bool Set, GlmUnsignedLong Attr );		// (stock 0x100a78c0)
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
};

// The fixups of an object's data (0x18 bytes; table 0x1021fca0).
class CGemFixupTable : public IGemFixupTable
{
public:
	TDatArray<GlmUnsignedLong>	mCommands;	// 0x04
	GlmUnsignedLong				mLast;		// 0x14: 0; ~0 once ended (its upper half is compared with an offset's)

	CGemFixupTable();												// (stock 0x100a6030)
	~CGemFixupTable();												// (stock 0x100a6790)
	void FixupRelease();
	bool FixupClear();
	GlmUnsignedLong FixupGetCount();
	GlmUnsignedLong* FixupGetData();
	bool FixupAddNames( GlmUnsignedLong Offset, GlmUnsignedLong Count );
	bool FixupAddObjects( GlmUnsignedLong Offset, GlmUnsignedLong Count );
	bool FixupEnd();
	CDatString FixupGetName();
	bool FixupAddRun( GlmUnsignedLong Kind, GlmUnsignedLong Offset, GlmUnsignedLong Count );	// (stock 0x100a60f0)
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
};

/*-----------------------------------------------------------------------------
	Files and the workspace.
-----------------------------------------------------------------------------*/

//
// A .gem file of the workspace (0x70 bytes): its objects are its children. (Stock constructor 0x100ab750.)
//
class GLM_API RGemFile : public RGemTreeItem
{
public:
	enum
	{
		GEMFILE_Modified		= 1,
		GEMFILE_BrokenLinks		= 2,	// a link was not found (GemFilePostLoad)
		GEMFILE_InMemoryOnly	= 4,	// not read from disk (until GemFileLoad)
	};
	// An object of another file that this file's objects refer to (0x1c bytes).
	struct SLink
	{
		CGemRefString				mTypeName;	// 0x00
		CGemRefString				mName;		// 0x04
		CRefPtr						mObject;	// 0x08: its owner is the file
		TDatArray<GlmUnsignedLong*>	mPlaces;	// 0x0c: where the object goes once it is found (GemFilePostLoad)
		SLink();								// (stock 0x100a6d80)
	};

	GlmUnsignedLong			mFlags;		// 0x38
	TDatArray<CGemRefString> mNames;	// 0x3c: the file's names, by number
	TDatArray<CRefPtr>		mObjects;	// 0x4c: the file's objects, by number less one (owners: the file)
	TDatArray<SLink>		mLinks;		// 0x5c
	RGemFile*				mReloaded;	// 0x6c (name?) a second copy, loaded when the file was loaded already

	virtual CDatString RefPtrOwnerGetName();					// 0
	virtual void RefPtrOwnerPtrModified();						// 1
	virtual ~RGemFile();										// 2
	virtual RClass* GetClass();									// 3
	virtual bool GemItemGetModified();							// 8
	virtual GlmUnsignedLong GemItemGetImageListIndex( bool );		// 9

	RGemFile();
	RGemFile( const RGemFile& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemFile& operator=( const RGemFile& );
private:
	bool GemFileApplyFixupTable( IGemFixupTable* Table, void* Data, bool Defer, bool Save );
	bool GemFileApplyObjectFixup( GlmUnsignedLong* Place, bool Defer, bool Save );
	bool GemFileApplyStringFixup( GlmUnsignedLong* Place, bool Save );
	bool GemFileClose();
public:
	RVssFile* GemFileCreateVssFile();
	RGemFolder* GemFileGetFolder();
	bool GemFileHasBrokenLinks();
	bool GemFileIsInMemoryOnly();
	bool GemFileLoad();
	bool GemFilePostLoad();
	bool GemFileRequestModify();
	bool GemFileSave();
	bool GemFileSetModified();
	static void StaticClassInit();
	static RGemFile* StaticFindFile( RGemFolder* Folder, const char* Name );
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemFile* StaticNew();
private:
	GLM_DATA static RClass* sClass;
	friend class RGemObject;
};

//
// The workspace (0xd4 bytes): the root folder of the tree of files, read from a .gws file (the game's
// System/U2.gws); its clock decides which objects' data is let go of. (Stock constructor 0x100a69f0.)
//
class GLM_API RGemWorkspaceFolder : public RGemFolder
{
public:
	// Told about changes in the tree (one slot; the editor's tree view has one).
	class IGemItemEventSpy
	{
	public:
		virtual void GemItemEventSpyEvent( RGemTreeItem* Item, EGemTreeItemEvent Event ) = 0;	// 0 (name?)
	};

	CDatString					mFileName;			// 0x38: the .gws file, full path
	CDatString					mRetailUnknown48;	// 0x48
	CDatString					mRoot;				// 0x58: the folder the files are under, full path
	CDatString					mRetailUnknown68;	// 0x68
	CDatString					mTexturesRoot;		// 0x78
	TDatArray<IGemItemEventSpy*> mEventSpies;		// 0x88: 32 places, 0 free
	bool						mReadOnly;			// 0x98
	RVssDatabase*				mVssDatabase;		// 0x9c
	CDatString					mVssProjectRoot;	// 0xa0
	TDatArray<RGemFile*>		mLoadedFiles;		// 0xb0: files loaded since GemWorkspaceBeginFileLoading
	RGemObject::CFlushLink		mFlushList;			// 0xc0: head of the list of objects whose data can be let go of, oldest use first
	float						mTime;				// 0xd0: the workspace's clock (the engine adds each frame's time)

	virtual CDatString RefPtrOwnerGetName();					// 0
	virtual ~RGemWorkspaceFolder();								// 2
	virtual RClass* GetClass();									// 3
	virtual CDatString GemItemGetFullName( bool Disk );			// 7
	virtual GlmUnsignedLong GemItemGetImageListIndex( bool );		// 9

	RGemWorkspaceFolder();
	RGemWorkspaceFolder( const RGemWorkspaceFolder& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemWorkspaceFolder& operator=( const RGemWorkspaceFolder& );
	GlmUnsignedLong GemWorkspaceAddEventSpy( IGemItemEventSpy* Spy );
	bool GemWorkspaceBeginFileLoading();
private:
	bool GemWorkspaceClose();
	bool GemWorkspaceClosePreventModify( RGemTreeItem* Item );
public:
	bool GemWorkspaceEndFileLoading( bool Progress );
	void GemWorkspaceEventSpyEvent( RGemTreeItem* Item, EGemTreeItemEvent Event );
	GlmUnsignedLong GemWorkspaceFlush( float Seconds );
	float GemWorkspaceGetCurrentTime();
	const char* GemWorkspaceGetFileName();
	const char* GemWorkspaceGetRoot();
	const char* GemWorkspaceGetTexturesRoot();
	RVssDatabase* GemWorkspaceGetVssDatabase();
	const char* GemWorkspaceGetVssProjectRoot();
	bool GemWorkspaceIsReadOnly();
	bool GemWorkspaceLoad( const char* FileName );
	void GemWorkspaceRemoveEventSpy( GlmUnsignedLong Spy );
	bool GemWorkspaceSave( const char* FileName );
	void GemWorkspaceSetCurrentTime( float Time );
	void GemWorkspaceSetRoot( const char* Root );
	void GemWorkspaceSetTexturesRoot( const char* Root );
	void GemWorkspaceTick( float Seconds );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemWorkspaceFolder* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

GLM_API void GEM_Init();
GLM_API void GEM_Shutdown();

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

GLM_LAYOUT( sizeof(RGemTreeItem)==0x38 && __builtin_offsetof(RGemTreeItem,mName)==0x34 );
GLM_LAYOUT( sizeof(RGemFolder)==0x38 );
GLM_LAYOUT( sizeof(RGemObjectClass::SStdAttr)==0x14 && sizeof(RGemObjectClass)==0x94 );
GLM_LAYOUT( __builtin_offsetof(RGemObjectClass,mTypeName)==0x54 && __builtin_offsetof(RGemObjectClass,mDataClass)==0x78 );
GLM_LAYOUT( __builtin_offsetof(RGemObjectClass,mImage)==0x7c && __builtin_offsetof(RGemObjectClass,mStdAttrs)==0x84 );
GLM_LAYOUT( sizeof(RGemObjectDataClass)==0x5c && __builtin_offsetof(RGemObjectDataClass,mFlushable)==0x58 );
GLM_LAYOUT( sizeof(RGemObject::CFlushLink)==0x10 && sizeof(RGemObject)==0x90 );
GLM_LAYOUT( __builtin_offsetof(RGemObject,mFlushLink)==0x58 && __builtin_offsetof(RGemObject,mFixups)==0x68 );
GLM_LAYOUT( __builtin_offsetof(RGemObject,mModified)==0x70 && __builtin_offsetof(RGemObject,mDataVersion)==0x74 );
GLM_LAYOUT( __builtin_offsetof(RGemObject,mDataHash)==0x80 );
GLM_LAYOUT( sizeof(RGemObjectData)==0x38 );
GLM_LAYOUT( sizeof(RGemObjectUnknown)==0x94 );
GLM_LAYOUT( sizeof(CGemAttrTable::SAttr)==0x20 && sizeof(CGemAttrTable)==0x1c );
GLM_LAYOUT( __builtin_offsetof(CGemAttrTable,mAttrs)==8 && __builtin_offsetof(CGemAttrTable,mNotifyModify)==0x18 );
GLM_LAYOUT( sizeof(CGemFixupTable)==0x18 && __builtin_offsetof(CGemFixupTable,mLast)==0x14 );
GLM_LAYOUT( sizeof(RGemFile::SLink)==0x1c && sizeof(RGemFile)==0x70 );
GLM_LAYOUT( __builtin_offsetof(RGemFile,mNames)==0x3c && __builtin_offsetof(RGemFile,mLinks)==0x5c );
GLM_LAYOUT( sizeof(RGemWorkspaceFolder)==0xd4 && __builtin_offsetof(RGemWorkspaceFolder,mRoot)==0x58 );
GLM_LAYOUT( __builtin_offsetof(RGemWorkspaceFolder,mEventSpies)==0x88 && __builtin_offsetof(RGemWorkspaceFolder,mReadOnly)==0x98 );
GLM_LAYOUT( __builtin_offsetof(RGemWorkspaceFolder,mLoadedFiles)==0xb0 && __builtin_offsetof(RGemWorkspaceFolder,mTime)==0xd0 );

} // namespace GLM

#endif
