/*=============================================================================
	GlmCore.h: Golem's library core, written by hand from the stock GlmLib.dll
	(part 1 of the rewrite, <work folder>/analysis/glmlib/MAP.md): the types
	every other part of Golem is built from. Layouts are the stock DLL's, each
	checked below with a static_assert; where a layout was read is said with
	the stock address of the code that shows it.

	Memory: everything Golem allocates goes through the allocator object
	MEM_GetAlloc() hands out. Nothing here may use the C runtime's malloc or
	operator new for memory the stock code might free (hybrid build), or the
	other way round.
=============================================================================*/

#ifndef _INC_GLMCORE
#define _INC_GLMCORE

namespace GLM
{

// Constructing an object in memory that is there already (the allocator's): GlmConstruct<T>( Memory ).
enum EGlmPlacement { GlmPlacement };
} // namespace GLM
inline void* operator new( unsigned int, void* Memory, GLM::EGlmPlacement ) { return Memory; }
inline void operator delete( void*, void*, GLM::EGlmPlacement ) {}
namespace GLM
{
template<class T> inline T* GlmConstruct( void* Memory ) { return ::new( Memory, GlmPlacement ) T; }

// A variable of the library. In the hybrid build there is one copy of every variable, the stock DLL's, at its
// stock address; in the final build it is ours. Used as a function: GApp().
template<class T> using TGlmRef = T&;
#if GLM_HYBRID
	#define GLM_VAR(type,name,address) inline GLM::TGlmRef<type> name() { return GLM::GlmStockData<type>( address ); }
#else
	#define GLM_VAR(type,name,address) inline GLM::TGlmRef<type> name() { static type Value; return Value; }
#endif

class RObject;
class RClass;
class CRefPtr;
class CRefPtrLink;
class CDatString;
class CGemRefStringTable;
class IFileRead;
class IFileWrite;
class IFileReadWrite;
class ILogTarget;
class ILibProgressSpy;
template<class T> class TDatArray;

/*-----------------------------------------------------------------------------
	Interfaces of the library core.
-----------------------------------------------------------------------------*/

// The allocator (MEM_SetAlloc, MEM_GetAlloc). The stock default is "CMemStdAlloc" (its table: stock 0x1021a580;
// the names of the first two functions are in its error texts, the others are mine).
class IMemAlloc
{
public:
	virtual void* MemMalloc( unsigned long Size ) = 0;					// 0 (stock default 0x100022f0)
	virtual void* MemRealloc( void* Memory, unsigned long Size ) = 0;	// 1 (0x10002340)
	virtual void MemFree( void* Memory ) = 0;							// 2 (0x100023a0)
	virtual unsigned long MemSize( void* Memory ) = 0;					// 3 (0x100023e0)
	virtual unsigned long MemGetBytes() = 0;							// 4 (0x10002400): bytes allocated now
	virtual unsigned long MemGetCount() = 0;							// 5 (0x10002410): blocks allocated now
	virtual bool MemSetOption( unsigned long Option, unsigned long Value ) = 0;	// 6 (0x10002420: the default has none, false)
	virtual unsigned long MemGetOption( unsigned long Option ) = 0;		// 7 (0x10002430: 0)
};

// The application Golem runs in (LIB_SetApp). The engine gives its own; the stock default (table 0x1021a4b0)
// answers "Unknown" and exits on an error. Names of the functions are mine but for what LIB_ calls them for.
class ILibApp
{
public:
	virtual char* AppGetName( bool Long ) = 0;			// 0: LIB_GetAppName
	virtual float AppGetVersion() = 0;					// 1: LIB_GetAppVersion
	virtual void AppQuit() = 0;							// 2: LIB_Quit
	virtual void AppError( char* Text ) = 0;			// 3: LIB_Errorf
	virtual unsigned long AppArgc() = 0;				// 4: LIB_Argc
	virtual char* AppArgv( unsigned long Index ) = 0;	// 5: LIB_Argv
};

// Told about progress (LIB_SetProgress; LIB_AddProgressSpy registers up to 16).
class ILibProgressSpy
{
public:
	virtual void ProgressSet( unsigned long Percent, const char* Title, const char* Text ) = 0;	// 0
};

// The owner of a reference pointer: told when the pointer is redirected (RObject::SetReferences).
class IRefPtrOwner
{
public:
	virtual CDatString RefPtrOwnerGetName() = 0;		// 0
	virtual void RefPtrOwnerPtrModified() = 0;			// 1
};

/*-----------------------------------------------------------------------------
	Library functions (the stock DLL's exports of the same names).
-----------------------------------------------------------------------------*/

GLM_API void* LIB_GetApplicationHandle();
GLM_API void* LIB_GetLibraryHandle();
GLM_API void LIB_SetApp( ILibApp* App );
GLM_API char* LIB_GetAppName( bool Long );
GLM_API void LIB_Errorf( char* Fmt, ... );
GLM_API unsigned long LIB_Argc();
GLM_API char* LIB_Argv( unsigned long Index );
GLM_API unsigned long LIB_ArgOption( const char* Name, unsigned long Reserve );
GLM_API void LIB_SetProgress( unsigned long Percent, const char* Title, const char* Text );

GLM_API void MEM_SetAlloc( IMemAlloc* Alloc );
GLM_API IMemAlloc* MEM_GetAlloc();
GLM_API IFileReadWrite* MEM_CreateMemoryFile( void* Memory, unsigned long Size );

GLM_API char* STR_Va( char*& Fmt, char* Buffer );
GLM_API char* STR_TrimWhitespace( const char* Text );
GLM_API unsigned long STR_Hashi( const char* Text );
GLM_API char* STR_FilePath( const char* Name, bool );
GLM_API char* STR_FileRoot( const char* Name, bool );
GLM_API char* STR_FileExt( const char* Name );
GLM_API bool STR_FileWild( const char* Name, const char* Pattern );

GLM_API void LOG_Logf( char* Fmt, ... );
GLM_API void LOG_Warnf( char* Fmt, ... );

/*-----------------------------------------------------------------------------
	Containers.
-----------------------------------------------------------------------------*/

//
// A growing array: 16 bytes. The fourth member is the size of an element, which the stock code keeps in the
// array (its out-of-line helpers work on any array: 0x10001580 for bytes, 0x1006fc70 for 8-byte elements).
//
template<class T> class TDatArray
{
public:
	T*				mData;
	unsigned long	mCount;
	unsigned long	mAlloc;
	unsigned long	mElemSize;

	TDatArray()
	:	mData( 0 ), mCount( 0 ), mAlloc( 0 ), mElemSize( sizeof(T) )
	{}
	~TDatArray()
	{
		for( unsigned long i=0; i<mCount; i++ )
			mData[i].~T();
		if( mData )
			MEM_GetAlloc()->MemFree( mData );
	}
	unsigned long Count() const { return mCount; }
	T& operator[]( unsigned long i ) { return mData[i]; }
	const T& operator[]( unsigned long i ) const { return mData[i]; }

	// The memory for mAlloc elements (the stock helpers' tail: allocate, reallocate or free).
	void Reallocate()
	{
		if( !mData )
		{
			if( mAlloc )
				mData = (T*)MEM_GetAlloc()->MemMalloc( mElemSize * mAlloc );
		}
		else if( mAlloc )
			mData = (T*)MEM_GetAlloc()->MemRealloc( mData, mElemSize * mAlloc );
		else
		{
			MEM_GetAlloc()->MemFree( mData );
			mData = 0;
		}
	}
	// Room for Num more elements, not constructed; the index of the first. Grows by a quarter and 32
	// (stock 0x1006fc70, 0x10074980).
	unsigned long AddUninitialized( unsigned long Num )
	{
		unsigned long Index = mCount;
		mCount += Num;
		if( mCount > mAlloc )
		{
			mAlloc = (mCount >> 2) + 0x20 + mCount;
			mElemSize = sizeof(T);
			Reallocate();
		}
		return Index;
	}
	// Exactly Num elements allocated and counted, not constructed (stock 0x10001580).
	void SetCountExact( unsigned long Num )
	{
		if( mCount!=Num || mAlloc!=Num )
		{
			mAlloc = Num;
			mCount = Num;
			mElemSize = sizeof(T);
			Reallocate();
		}
	}
private:
	TDatArray( const TDatArray& );
	TDatArray& operator=( const TDatArray& );
};

//
// A string: an array of characters with its terminator counted (16 bytes; an empty string has no memory).
// All of it is inline in the stock DLL (no exports); the out-of-line pieces are named by address.
//
class CDatString
{
public:
	char*			mData;
	unsigned long	mCount;		// characters and the terminator; 0 when empty
	unsigned long	mAlloc;
	unsigned long	mElemSize;	// 1

	CDatString()
	:	mData( 0 ), mCount( 0 ), mAlloc( 0 ), mElemSize( 1 )
	{}
	CDatString( const char* Text )
	:	mData( 0 ), mCount( 0 ), mAlloc( 0 ), mElemSize( 1 )
	{
		*this = Text;
	}
	CDatString( const CDatString& Other )
	:	mData( 0 ), mCount( 0 ), mAlloc( 0 ), mElemSize( 1 )
	{
		*this = Other.mData;
	}
	~CDatString()
	{
		if( mData )
			MEM_GetAlloc()->MemFree( mData );
	}
	// (Stock 0x10001650.)
	CDatString& operator=( const char* Text )
	{
		if( Text && *Text )
		{
			unsigned long Len = 0;
			while( Text[Len] )
				Len++;
			SetCountExact( Len+1 );
			char* Dest = mData;
			do { *Dest++ = *Text; } while( *Text++ );
		}
		else if( mCount || mAlloc )
		{
			mAlloc = 0;
			mCount = 0;
			mElemSize = 1;
			if( mData )
				MEM_GetAlloc()->MemFree( mData );
			mData = 0;
		}
		return *this;
	}
	CDatString& operator=( const CDatString& Other )
	{
		return *this = Other.mData;
	}
	// The text, never null.
	const char* operator*() const { return mData ? mData : ""; }
	// (Stock 0x10001580.)
	void SetCountExact( unsigned long Num )
	{
		if( mCount!=Num || mAlloc!=Num )
		{
			mAlloc = Num;
			mCount = Num;
			mElemSize = 1;
			if( !mData )
			{
				if( Num )
					mData = (char*)MEM_GetAlloc()->MemMalloc( mElemSize * mAlloc );
			}
			else if( Num )
				mData = (char*)MEM_GetAlloc()->MemRealloc( mData, mElemSize * mAlloc );
			else
			{
				MEM_GetAlloc()->MemFree( mData );
				mData = 0;
			}
		}
	}
};

//
// A link of a circular double-linked list; a list's head is a link too. T is the class that derives from it.
// (Stock: TDatListItem<CRefPtrLink>'s constructor 0x10070090, TDatListItem<CFlushLink>::ListLinkAfter 0x10087670.)
//
template<class T> class TDatListItem
{
public:
	T*	mNext;
	T*	mPrev;

	TDatListItem()
	{
		mPrev = (T*)this;
		mNext = (T*)this;
	}
	void ListUnlink()
	{
		((TDatListItem*)mNext)->mPrev = mPrev;
		((TDatListItem*)mPrev)->mNext = mNext;
		mPrev = (T*)this;
		mNext = (T*)this;
	}
	// Into Other's list, in front of Other as the list is walked by mPrev (the stock function's name).
	void ListLinkAfter( T* Other )
	{
		ListUnlink();
		mNext = Other;
		mPrev = ((TDatListItem*)Other)->mPrev;
		((TDatListItem*)mPrev)->mNext = (T*)this;
		((TDatListItem*)mNext)->mPrev = (T*)this;
	}
	// The other way round: behind Other (inline in the stock code, e.g. TDatTreeItem's constructor).
	void ListLinkBefore( T* Other )
	{
		ListUnlink();
		mNext = ((TDatListItem*)Other)->mNext;
		mPrev = Other;
		((TDatListItem*)Other)->mNext = (T*)this;
		((TDatListItem*)mNext)->mPrev = (T*)this;
	}
	bool ListIsEmpty() const { return mNext==(const T*)this; }
};

/*-----------------------------------------------------------------------------
	Objects, classes and reference pointers.
-----------------------------------------------------------------------------*/

//
// One reference to an object: a link in the object's list of references (16 bytes). A CRefPtr owns one, taken
// from a pool; an RObject has one as the head of its list.
//
class GLM_API CRefPtrLink : public TDatListItem<CRefPtrLink>
{
public:
	RObject*		mObject;
	IRefPtrOwner*	mOwner;

	CRefPtrLink()			// (stock 0x10070090)
	:	mObject( 0 ), mOwner( 0 )
	{}
};

//
// A pointer to an object that the object knows of: RObject::SetReferences redirects every pointer to an object
// (to nothing, when the object is destroyed).
//
class GLM_API CRefPtr
{
public:
	CRefPtrLink*	mLink;

	CRefPtr( RObject* Object );
	CRefPtr( const CRefPtr& Other );
	~CRefPtr();
	CRefPtrLink* GetLink();
	RObject* GetObject();
	RObject* GetObjectA();
	IRefPtrOwner* GetOwner();
	void Set( const CRefPtr& Other );
	void Set( RObject* Object );
	void SetOwner( IRefPtrOwner* Owner );
private:
	static CRefPtrLink* StaticPoolAlloc();
	static void StaticPoolFree( CRefPtrLink* Link );
	GLM_DATA static CRefPtrLink sFreeList;
};

//
// The base of Golem's objects (20 bytes): the table, and the head of the list of reference pointers to the
// object (a link whose object is the object itself).
//
class GLM_API RObject : public IRefPtrOwner
{
public:
	CRefPtrLink		mRefs;

	// IRefPtrOwner.
	virtual CDatString RefPtrOwnerGetName();		// 0 (stock 0x10071d50: an empty string)
	virtual void RefPtrOwnerPtrModified();			// 1 (stock 0x100701f0: nothing)
protected:
	virtual ~RObject();								// 2
public:
	virtual RClass* GetClass();						// 3

	void* Cast( RClass* Class );
	bool ExecuteCommand( CDatString& Result, const char* Command );
	bool ExecuteCommandf( CDatString& Result, char* Fmt, ... );
	bool ExecuteCommandf( char* Fmt, ... );
	CRefPtrLink* GetRefPtrLink();
	unsigned long GetReferenceCount();
	CDatString GetReferenceName( unsigned long Index );
	bool IsA( RClass* Class );
	bool SetReferences( RObject* Object, bool Notify );
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RObject* StaticNew();
protected:
	RObject();
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }	// (as the stock deleting destructors free)
private:
	GLM_DATA static RClass* sClass;
};

//
// The class of an object (84 bytes): name, parent, the function that makes an object, the commands objects of
// the class take by name, and the interfaces (base classes at an offset) objects can be cast to. Every class
// registers itself in a list at load (ClassInit).
//
class GLM_API RClass : public RObject
{
public:
	// A command objects of the class take by name (RegisterCommand; 48 bytes, as the array's constructor
	// 0x10072110 lays an element out). The members between the name and the variables are not read yet.
	struct SRefCmdVarType
	{
		unsigned long	mRetailUnknown0, mRetailUnknown4;
	};
	struct SRefCmd
	{
		CDatString					mName;				// 0x00
		unsigned long				mRetailUnknown10;	// 0x10
		unsigned long				mRetailUnknown14;	// 0x14
		unsigned long				mRetailUnknown18;	// 0x18: 0
		unsigned long				mRetailUnknown1c;	// 0x1c: 0
		TDatArray<SRefCmdVarType>	mVars;				// 0x20
	};
	struct SInterface
	{
		RClass*			mClass;
		unsigned long	mOffset;
	};

	CDatString				mName;			// 0x14
	unsigned long			mNameHash;		// 0x24: STR_Hashi of the name
	RClass*					mSuper;			// 0x28
	unsigned long			mFlags;			// 0x2c
	RObject*				(*mStaticNew)();	// 0x30
	TDatArray<SRefCmd>		mCommands;		// 0x34
	TDatArray<SInterface>	mInterfaces;	// 0x44

	RClass( const RClass& );
	RClass();
	virtual ~RClass();						// 2
	virtual RClass* GetClass();				// 3
	virtual void ClassInit( const char* Name, RClass* Super, unsigned long Flags, RObject* (*InStaticNew)() );	// 4
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RClass& operator=( const RClass& );
	void AddInterface( RClass* Class, unsigned long Offset );
	unsigned long GetCommandCount();
	SRefCmd* GetCommandIndexed( unsigned long Index );
	SRefCmd* GetCommandNamed( const char* Name );
	unsigned long GetFlags();
	RClass* GetInterfaceClass( unsigned long Index );
	unsigned long GetInterfaceCount();
	unsigned long GetInterfaceOffset( unsigned long Index );
	char* GetName();
	unsigned long GetNameHash();
	RClass* GetSuper();
	bool IsDerivedFrom( RClass* Class, unsigned long* Offset );
	RObject* New();
	bool RegisterCommand( void* Function, const char* Name, const char* Parms, const char* Help );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassCount();
	static unsigned long StaticGetClassFlags();
	static RClass* StaticGetClassIndexed( unsigned long Index );
protected:
	static TDatArray<RClass*>* StaticGetClassList();
public:
	static RClass* StaticGetClassNamed( const char* Name );
	static RClass* StaticNew();
protected:
	static bool StaticParseCommandVarTypes( const char* Parms, const char* Name, SRefCmdVarType& Result, TDatArray<SRefCmdVarType>& Vars );
private:
	GLM_DATA static RClass* sClass;
};

/*-----------------------------------------------------------------------------
	Reference strings: names kept once, in a table, and passed around as the
	index of their entry (plus one; 0 is the empty name).
-----------------------------------------------------------------------------*/

class GLM_API CGemRefStringTable
{
public:
	// One name (32 bytes): a link of its hash chain (or of the list of entries to use again), its index in the
	// table, the text, and the count of CGemRefStrings that hold it. (Its constructor: stock 0x10088ba0.)
	class CStringEntry : public TDatListItem<CStringEntry>
	{
	public:
		unsigned long	mIndex;
		CDatString		mText;
		unsigned long	mReferences;
	};

	TDatArray<CStringEntry*>	mEntries;		// 0: every entry ever made, by index
	CStringEntry				mHash[1024];	// 0x10: the heads of the chains, by STR_Hashi of the name
	CStringEntry				mFree;			// 0x8010: the head of the list of entries whose name went away

	CGemRefStringTable();
	~CGemRefStringTable();
	unsigned long TableAddReference( unsigned long Index );
	unsigned long TableGetCount();
	unsigned long TableIndexForString( const char* Text );
	unsigned long TableRemoveReference( unsigned long Index );
	const char* TableStringForIndex( unsigned long Index );
	CStringEntry* HashHead( unsigned long Hash ) { return &mHash[Hash & 0x3ff]; }
private:
	friend class CGemRefString;
	CStringEntry* AddEntry( const char* Text );
	CStringEntry* FindEntry( const char* Text );
	void RemoveEntry( CStringEntry* Entry );
};

class GLM_API CGemRefString
{
public:
	unsigned long	mIndex;		// the entry's index plus one; 0: no name

	CGemRefString();
	CGemRefString( unsigned long Index );
	CGemRefString( const CGemRefString& Other );
	CGemRefString( const char* Text );
	~CGemRefString();
	const char* operator*() const;
	CGemRefString& operator=( unsigned long Index );
	CGemRefString& operator=( const CGemRefString& Other );
	CGemRefString& operator=( const char* Text );
	static CGemRefStringTable* StaticGetGlobalTable();
	static unsigned long StaticIndexForString( const char* Text );
private:
	unsigned long AddReference() const;
	unsigned long RemoveReference() const;
	const char* StringForIndex() const;
};

/*-----------------------------------------------------------------------------
	A node of a tree of objects, as a base class of the object (32 bytes).
	T derives from it; in the stock classes that have one (RGemTreeItem,
	WWindow, REntNode, IMnuItem) it follows RObject, at 0x14.
	(Stock: TDatTreeItem<WWindow>'s constructor 0x100717f0 and destructor
	0x10071850, TDatTreeItem<RGemTreeItem>::TreeSetParent 0x10088050.)
-----------------------------------------------------------------------------*/

template<class T> class TDatTreeItem
{
public:
	// Among the children of the parent.
	TDatTreeItem*	mNext;				// 0x00
	TDatTreeItem*	mPrev;				// 0x04
	T*				mObject;			// 0x08: the object this is the node of
	T*				mParent;			// 0x0c
	// The head of the list of children (their mNext/mPrev).
	TDatTreeItem*	mChildNext;			// 0x10
	TDatTreeItem*	mChildPrev;			// 0x14
	unsigned long	mRetailUnknown18;	// 0x18: 0
	T*				mObject2;			// 0x1c: the object again (what a child reads its parent from)

	TDatTreeItem* ChildHead() { return (TDatTreeItem*)&mChildNext; }
	void Unlink()
	{
		mNext->mPrev = mPrev;
		mPrev->mNext = mNext;
		mPrev = this;
		mNext = this;
	}
	TDatTreeItem( T* Parent )
	{
		mPrev = this;
		mNext = this;
		mParent = 0;
		mChildPrev = ChildHead();
		mChildNext = ChildHead();
		mObject2 = 0;
		mRetailUnknown18 = 0;
		mObject = static_cast<T*>( this );
		mObject2 = static_cast<T*>( this );
		if( Parent )
		{
			TDatTreeItem* Up = static_cast<TDatTreeItem*>( Parent );
			mParent = Up->mObject2;
			Unlink();
			// First among the parent's children.
			TDatTreeItem* Head = Up->ChildHead();
			mNext = Head->mNext;
			mPrev = Head;
			Head->mNext = this;
			mNext->mPrev = this;
		}
	}
	~TDatTreeItem()
	{
		Unlink();
		mParent = 0;
		// (The children are left in a list of their own.)
		TDatTreeItem* Head = ChildHead();
		Head->mNext->mPrev = Head->mPrev;
		Head->mPrev->mNext = Head->mNext;
		Head->mPrev = Head;
		Head->mNext = Head;
		Unlink();
	}
	// Last child of Parent when AtEnd, else first.
	void TreeSetParent( T* Parent, bool AtEnd )
	{
		Unlink();
		mParent = 0;
		if( Parent )
		{
			TDatTreeItem* Up = static_cast<TDatTreeItem*>( Parent );
			mParent = Up->mObject2;
			TDatTreeItem* Head = Up->ChildHead();
			if( AtEnd )
			{
				mNext = Head;
				mPrev = Head->mPrev;
				mPrev->mNext = this;
				mNext->mPrev = this;
			}
			else
			{
				mNext = Head->mNext;
				mPrev = Head;
				Head->mNext = this;
				mNext->mPrev = this;
			}
		}
	}
};

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

#define GLM_LAYOUT(x) static_assert( x, "the stock GlmLib layout: " #x )
GLM_LAYOUT( sizeof(TDatArray<int>)==16 );
GLM_LAYOUT( sizeof(CDatString)==16 );
GLM_LAYOUT( sizeof(CRefPtrLink)==16 && __builtin_offsetof(CRefPtrLink,mObject)==8 );
GLM_LAYOUT( sizeof(CRefPtr)==4 );
GLM_LAYOUT( sizeof(RObject)==0x14 && __builtin_offsetof(RObject,mRefs)==4 );
GLM_LAYOUT( sizeof(RClass)==0x54 && sizeof(RClass::SRefCmd)==0x30 );
GLM_LAYOUT( __builtin_offsetof(RClass,mName)==0x14 && __builtin_offsetof(RClass,mNameHash)==0x24 );
GLM_LAYOUT( __builtin_offsetof(RClass,mSuper)==0x28 && __builtin_offsetof(RClass,mStaticNew)==0x30 );
GLM_LAYOUT( __builtin_offsetof(RClass,mCommands)==0x34 && __builtin_offsetof(RClass,mInterfaces)==0x44 );
GLM_LAYOUT( sizeof(CGemRefStringTable::CStringEntry)==0x20 );
GLM_LAYOUT( __builtin_offsetof(CGemRefStringTable::CStringEntry,mText)==0xc && __builtin_offsetof(CGemRefStringTable::CStringEntry,mReferences)==0x1c );
GLM_LAYOUT( sizeof(CGemRefStringTable)==0x8030 && __builtin_offsetof(CGemRefStringTable,mFree)==0x8010 );
GLM_LAYOUT( sizeof(CGemRefString)==4 );
GLM_LAYOUT( sizeof(TDatTreeItem<RObject>)==0x20 );

} // namespace GLM

#endif
