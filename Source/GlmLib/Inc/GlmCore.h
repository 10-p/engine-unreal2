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
inline void* operator new( size_t, void* Memory, GLM::EGlmPlacement ) { return Memory; }
inline void operator delete( void*, void*, GLM::EGlmPlacement ) {}
namespace GLM
{
template<class T> inline T* GlmConstruct( void* Memory ) { return ::new( Memory, GlmPlacement ) T; }

// A variable of the library. In the hybrid build there is one copy of every variable, the stock DLL's, at its
// stock address; in the final build it is ours. Used as a function: GApp().
template<class T> using TGlmRef = T&;
template<class T> using TGlmType = T;	// (so that an array type can be declared as a variable: GLM_VAR( char[256], ... ))
#if GLM_HYBRID
	#define GLM_VAR(type,name,address) inline GLM::TGlmRef<type> name() { return GLM::GlmStockData<type>( address ); }
	#define GLM_VAR_INIT(type,name,address,init) GLM_VAR(type,name,address)
#else
	#define GLM_VAR(type,name,address) inline GLM::TGlmRef<type> name() { static GLM::TGlmType<type> Value; return Value; }
	// (A variable the stock image gives a value other than zero: ours starts with that value.)
	#define GLM_VAR_INIT(type,name,address,init) inline GLM::TGlmRef<type> name() { static GLM::TGlmType<type> Value = init; return Value; }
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
	virtual void* MemMalloc( GlmUnsignedLong Size ) = 0;					// 0 (stock default 0x100022f0)
	virtual void* MemRealloc( void* Memory, GlmUnsignedLong Size ) = 0;	// 1 (0x10002340)
	virtual void MemFree( void* Memory ) = 0;							// 2 (0x100023a0)
	virtual GlmUnsignedLong MemSize( void* Memory ) = 0;					// 3 (0x100023e0)
	virtual GlmUnsignedLong MemGetBytes() = 0;							// 4 (0x10002400): bytes allocated now
	virtual GlmUnsignedLong MemGetCount() = 0;							// 5 (0x10002410): blocks allocated now
	virtual bool MemSetOption( GlmUnsignedLong Option, GlmUnsignedLong Value ) = 0;	// 6 (0x10002420: the default has none, false)
	virtual GlmUnsignedLong MemGetOption( GlmUnsignedLong Option ) = 0;		// 7 (0x10002430: 0)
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
	virtual GlmUnsignedLong AppArgc() = 0;				// 4: LIB_Argc
	virtual char* AppArgv( GlmUnsignedLong Index ) = 0;	// 5: LIB_Argv
};

// Told about progress (LIB_SetProgress; LIB_AddProgressSpy registers up to 16).
class ILibProgressSpy
{
public:
	virtual void ProgressSet( GlmUnsignedLong Percent, const char* Title, const char* Text ) = 0;	// 0
};

// The owner of a reference pointer: told when the pointer is redirected (RObject::SetReferences).
class IRefPtrOwner
{
public:
	virtual CDatString RefPtrOwnerGetName() = 0;		// 0
	virtual void RefPtrOwnerPtrModified() = 0;			// 1
};

// The library's files (DISK_OpenFileRead, MEM_CreateMemoryFile): reading and writing are two interfaces over one
// virtual base (callers reach it through the table of offsets at +4). Slots from the memory file's tables (stock
// 0x1021a660 the base, 0x1021a684 reading, 0x1021a680 writing); the stock DLL has no names for them: mine (added
// by part 2 for the .gem reader; the same slots as the engine's view, Engine/Inc/Retail/GlmLib.h).
// (Part 1: IFile is not abstract in the stock DLL. Its own table, 0x1021a508, has functions that do nothing,
// 0x100021c0-0x10002230; the file classes, GlmFile.cpp, override every one.)
class IFile
{
public:
	virtual bool FileClose()								{ return false; }	// 0: closes, and deletes the file object
	virtual bool FileFlush()								{ return false; }	// 1 (the memory file's: nothing, true)
	virtual bool FileSeek( GlmUnsignedLong Position )			{ return false; }	// 2
	virtual bool FileSeekRelative( GlmLong Offset )			{ return false; }	// 3 (stock 0x10003b50: Seek( Tell()+Offset ))
	virtual bool FileSeekFromEnd( GlmUnsignedLong Offset )	{ return false; }	// 4 (stock 0x10003c20: Seek( Size()-Offset ))
	virtual GlmUnsignedLong FileTell()						{ return 0; }		// 5
	virtual GlmUnsignedLong FileGetSize()						{ return 0; }		// 6
	virtual void* FileGetData()								{ return 0; }		// 7: a memory file's bytes (0 when it is empty)
};
class IFileRead : public virtual IFile
{
public:
	virtual bool FileRead( void* Buffer, GlmUnsignedLong Size ) = 0;	// 0
};
class IFileWrite : public virtual IFile
{
public:
	virtual bool FileWrite( const void* Buffer, GlmUnsignedLong Size ) = 0;	// 0
};
class IFileReadWrite : public IFileRead, public IFileWrite
{
};

/*-----------------------------------------------------------------------------
	Library functions (the stock DLL's exports of the same names).
-----------------------------------------------------------------------------*/

GLM_API void* LIB_GetApplicationHandle();
GLM_API void* LIB_GetLibraryHandle();
GLM_API void LIB_SetApp( ILibApp* App );
GLM_API char* LIB_GetAppName( bool Long );
GLM_API void LIB_Errorf( char* Fmt, ... );
GLM_API GlmUnsignedLong LIB_Argc();
GLM_API char* LIB_Argv( GlmUnsignedLong Index );
GLM_API GlmUnsignedLong LIB_ArgOption( const char* Name, GlmUnsignedLong Reserve );
GLM_API void LIB_SetProgress( GlmUnsignedLong Percent, const char* Title, const char* Text );
#if !U2_STOCK_ABI
// The library's random numbers. The stock DLL and the stock engine drew from one generator, the C runtime's rand
// (MSVCR70.dll's, one state for both). Natively the engine hands Golem its generator (appRand) at start-up; until
// it does, Golem draws from its own copy of the Visual C++ runtime's (seed 1). 0 to 0x7fff, as rand there.
GLM_API void LIB_SetRandom( int (*Rand)() );
GLM_API int LIB_Random();
#endif

GLM_API void MEM_SetAlloc( IMemAlloc* Alloc );
GLM_API IMemAlloc* MEM_GetAlloc();
GLM_API IFileReadWrite* MEM_CreateMemoryFile( void* Memory, GlmUnsignedLong Size );
// (MEM_OneWayHash and its enum EMemOneWayHash: GlmFile.cpp; part 2 declares them in GlmGemPrivate.h.)

GLM_API IFileRead* DISK_OpenFileRead( const char* Name );
GLM_API IFileWrite* DISK_CreateFileWrite( const char* Name );
GLM_API const char* DISK_GetFullPath( const char* Name );
GLM_API const char* DISK_GetCurrentFolder();
GLM_API bool DISK_SetCurrentFolder( const char* Path );
GLM_API bool DISK_FindFiles( const char* Pattern, TDatArray<CDatString>& Files, bool Folders, bool Recursive );

GLM_API char* STR_Va( char*& Fmt, char* Buffer );
GLM_API char* STR_TrimWhitespace( const char* Text );
GLM_API GlmUnsignedLong STR_Hashi( const char* Text );
GLM_API char* STR_FilePath( const char* Name, bool );
GLM_API char* STR_FileRoot( const char* Name, bool );
GLM_API char* STR_FileExt( const char* Name );
GLM_API bool STR_FileWild( const char* Wild, const char* Name );

GLM_API void LOG_Logf( char* Fmt, ... );
GLM_API void LOG_Warnf( char* Fmt, ... );

// The log's levels and line flags (GlmLog.cpp).
enum ELogLevel : int
{
	LOGLEVEL_Error		= 0,
	LOGLEVEL_Warning	= 1,
	LOGLEVEL_Log		= 2,
	LOGLEVEL_Verbose	= 3,
	LOGLEVEL_Debug		= 4,
};
enum
{
	LOGFLAG_Alert		= 1,	// a message box as well, when the log's own flags allow it
	LOGFLAG_NoPrefix	= 2,	// no "[Log]" in front (errors and warnings keep theirs)
	LOGFLAG_Dev			= 4,	// a developer's line: only when the log's own flags have it
};
GLM_API void LOG_Init( ELogLevel Level, GlmUnsignedLong Flags );
GLM_API void LOG_SetLevel( ELogLevel Level, GlmUnsignedLong Flags );
GLM_API void LOG_Write( ELogLevel Level, GlmUnsignedLong Flags, const char* Text );
GLM_API void LOG_Shutdown();

// Where log lines go (LOG_AddTarget: up to 32; GlmLog.cpp). Names of the functions are mine.
class ILogTarget
{
public:
	virtual void LogOpen() = 0;						// 0: when the target is added
	virtual void LogClose() = 0;					// 1: at LOG_Shutdown
	virtual void LogWrite( const char* Line ) = 0;	// 2: a line, with its line end
};
GLM_API GlmUnsignedLong LOG_AddTarget( ILogTarget* Target );

// The clock (GlmLog.cpp): seconds since TIME_Init.
GLM_API void TIME_Init();
GLM_API void TIME_Shutdown();
GLM_API float TIME_GetTimeRaw();

// Plug-ins (GlmCore.cpp): DLLs named *.gpi below a folder (the editor's importers; none natively).
GLM_API bool PLG_Init( const char* Folder );
GLM_API bool PLG_Shutdown();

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
	GlmUnsignedLong	mCount;
	GlmUnsignedLong	mAlloc;
	GlmUnsignedLong	mElemSize;

	TDatArray()
	:	mData( 0 ), mCount( 0 ), mAlloc( 0 ), mElemSize( sizeof(T) )
	{}
	// Num elements, constructed (stock 0x10072110 for RClass's commands, 0x10001530 for bytes).
	explicit TDatArray( GlmUnsignedLong Num )
	:	mData( 0 ), mCount( Num ), mAlloc( Num ), mElemSize( sizeof(T) )
	{
		if( Num )
		{
			mData = (T*)MEM_GetAlloc()->MemMalloc( mAlloc * mElemSize );
			for( GlmUnsignedLong i=0; i<Num; i++ )
				GlmConstruct<T>( &mData[i] );
		}
	}
	// (Stock 0x10071ac0, 0x10072520 and one per element type: every element removed, then the memory.)
	~TDatArray()
	{
		Remove( 0, mCount );
		Shrink();
		if( mData )
			MEM_GetAlloc()->MemFree( mData );
	}
	// Num elements from Index on destroyed and taken out (stock 0x10072370).
	void Remove( GlmUnsignedLong Index, GlmUnsignedLong Num )
	{
		for( GlmUnsignedLong i=Index; i<Index+Num; i++ )
			mData[i].~T();
		if( Num )
		{
			__builtin_memmove( (char*)mData + Index*sizeof(T), (char*)mData + (Index+Num)*sizeof(T), (mCount-Index-Num)*sizeof(T) );
			mCount -= Num;
		}
	}
	// No more memory than the elements take (stock 0x1006ff00, 0x1006ff70 and one per element size).
	void Shrink()
	{
		if( mAlloc!=mCount )
		{
			mAlloc = mCount;
			mElemSize = sizeof(T);
			Reallocate();
		}
	}
	// Every element taken out, and the memory given back (stock 0x1006be80).
	void Empty()
	{
		Remove( 0, mCount );
		Shrink();
	}
	// Num elements more, constructed; the index of the first (stock 0x100757a0, 0x10074c30).
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		GlmUnsignedLong Index = AddUninitialized( Num );
		for( GlmUnsignedLong i=Index; i<Index+Num; i++ )
			GlmConstruct<T>( &mData[i] );
		return Index;
	}
	// One element more, a copy of Item (stock 0x1007c2c0).
	void AddItem( const T& Item )
	{
		// The new element is cleared before the assignment: for an element type with an operator= (a reference
		// string, a reference pointer) the assignment first releases what the slot holds, which must be nothing.
		// (The stock's add for TDatArray<CGemRefString>, 0x100a6c00 with 0x100a5260, clears the slot; an
		// uncleared one released a garbage name and crashed RGemBlueprint::EntityFactoryNew in the game.)
		GlmUnsignedLong Index = AddUninitialized( 1 );	// (first: the array may move; see GlmScripts.cpp)
		__builtin_memset( (void*)&mData[Index], 0, sizeof(T) );
		mData[Index] = Item;
	}
	// Num elements more, cleared to zero bytes; the index of the first (stock 0x1007c2e0).
	GlmUnsignedLong AddZeroed( GlmUnsignedLong Num )
	{
		GlmUnsignedLong Index = AddUninitialized( Num );
		__builtin_memset( (char*)mData + Index*sizeof(T), 0, Num*sizeof(T) );
		return Index;
	}
	// The memory for mAlloc elements of ElemSize bytes (stock 0x100010d0: none when either is 0).
	void ReallocateAs( GlmUnsignedLong ElemSize )
	{
		mElemSize = ElemSize;
		if( !ElemSize || !mAlloc )
		{
			if( mData )
				MEM_GetAlloc()->MemFree( mData );
			mData = 0;
		}
		else if( !mData )
			mData = (T*)MEM_GetAlloc()->MemMalloc( mAlloc * mElemSize );
		else
			mData = (T*)MEM_GetAlloc()->MemRealloc( mData, mAlloc * mElemSize );
	}
	// A copy of Other's elements, in memory for exactly that many (stock 0x10074b70, 0x10089dc0). As in the stock
	// code, the elements there were are not destroyed, only forgotten.
	TDatArray& operator=( const TDatArray& Other )
	{
		if( this!=&Other )
		{
			mCount = 0;
			mAlloc = Other.mCount;
			mElemSize = sizeof(T);
			Reallocate();
			for( GlmUnsignedLong i=0; i<Other.mCount; i++ )
			{
				GlmUnsignedLong Index = AddUninitialized( 1 );
				::new( &mData[Index], GlmPlacement ) T( Other.mData[i] );
			}
		}
		return *this;
	}
	GlmUnsignedLong Count() const { return mCount; }
	T& operator[]( GlmUnsignedLong i ) { return mData[i]; }
	const T& operator[]( GlmUnsignedLong i ) const { return mData[i]; }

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
	GlmUnsignedLong AddUninitialized( GlmUnsignedLong Num )
	{
		GlmUnsignedLong Index = mCount;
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
	void SetCountExact( GlmUnsignedLong Num )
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
};

//
// A string: an array of characters with its terminator counted (16 bytes; an empty string has no memory).
// No exports in the stock DLL; its out-of-line copies (stock addresses below) are written in GlmCore.cpp. (The
// stock class derives from TDatArray<char>: its destructor ends in that array's, 0x10001980.)
//
class CDatString
{
public:
	char*			mData;
	GlmUnsignedLong	mCount;		// characters and the terminator; 0 when empty
	GlmUnsignedLong	mAlloc;
	GlmUnsignedLong	mElemSize;	// 1

	CDatString();										// 0x10001a00
	CDatString( const char* Text );						// 0x10071be0
	CDatString( const CDatString& Other );				// 0x10001a20
	~CDatString();										// 0x10001a80
	CDatString& operator=( const char* Text );			// 0x10001650
	CDatString& operator=( const CDatString& Other );	// 0x10001760
	CDatString& operator+=( const char* Text );			// 0x1006e240: appends
	CDatString& Printf( char* Fmt, ... );				// 0x1006e2a0: the formatted text (in STR_Va's buffer first)
	CDatString& Appendf( char* Fmt, ... );				// 0x1006e2c0: appends the formatted text
	void SetCountExact( GlmUnsignedLong Num );			// 0x10001580: exactly Num characters' memory
	// The text, never null.
	const char* operator*() const { return mData ? mData : ""; }
};
CDatString operator+( const CDatString& A, const char* B );			// 0x10080480
CDatString operator+( const CDatString& A, const CDatString& B );	// 0x10088710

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

	CRefPtrLink();			// (stock 0x10070090; GlmObject.cpp)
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
	GlmUnsignedLong GetReferenceCount();
	CDatString GetReferenceName( GlmUnsignedLong Index );
	bool IsA( RClass* Class );
	bool SetReferences( RObject* Object, bool Notify );
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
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
	// 0x10072110 lays an element out). RegisterCommand 0x10075820 fills it: the name, STR_Hashi of the name
	// (+0x10, which GetCommandNamed 0x10074af0 compares), the function (+0x14), the return type (+0x18, +0x1c:
	// the two words StaticParseCommandVarTypes 0x10075060 writes) and the parameters' types (+0x20).
	struct SRefCmdVarType
	{
		GlmUnsignedLong	mType;		// 0 void, 1 integer (int, long), 2 float, 3 text (char*), 4 another pointer
		GlmUnsignedLong	mSize;		// 0 (void) or 4 bytes; RegisterCommand takes no other
		SRefCmdVarType() : mType( 0 ), mSize( 0 ) {}	// (both zeroed wherever the stock makes one: 0x10074c30)
	};
	struct SRefCmd
	{
		CDatString					mName;				// 0x00
		GlmUnsignedLong				mNameHash;			// 0x10
		void*						mFunction;			// 0x14
		SRefCmdVarType				mReturn;			// 0x18
		TDatArray<SRefCmdVarType>	mParms;				// 0x20
		~SRefCmd();										// (stock 0x10071ef0, out of line as there)
	};
	struct SInterface
	{
		RClass*			mClass;
		GlmUnsignedLong	mOffset;
	};

	CDatString				mName;			// 0x14
	GlmUnsignedLong			mNameHash;		// 0x24: STR_Hashi of the name
	RClass*					mSuper;			// 0x28
	GlmUnsignedLong			mFlags;			// 0x2c
	RObject*				(*mStaticNew)();	// 0x30
	TDatArray<SRefCmd>		mCommands;		// 0x34
	TDatArray<SInterface>	mInterfaces;	// 0x44

	RClass( const RClass& );
	RClass();
	virtual ~RClass();						// 2
	virtual RClass* GetClass();				// 3
	virtual void ClassInit( const char* Name, RClass* Super, GlmUnsignedLong Flags, RObject* (*InStaticNew)() );	// 4
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RClass& operator=( const RClass& );
	void AddInterface( RClass* Class, GlmUnsignedLong Offset );
	GlmUnsignedLong GetCommandCount();
	SRefCmd* GetCommandIndexed( GlmUnsignedLong Index );
	SRefCmd* GetCommandNamed( const char* Name );
	GlmUnsignedLong GetFlags();
	RClass* GetInterfaceClass( GlmUnsignedLong Index );
	GlmUnsignedLong GetInterfaceCount();
	GlmUnsignedLong GetInterfaceOffset( GlmUnsignedLong Index );
	char* GetName();
	GlmUnsignedLong GetNameHash();
	RClass* GetSuper();
	bool IsDerivedFrom( RClass* Class, GlmUnsignedLong* Offset );
	RObject* New();
	bool RegisterCommand( void* Function, const char* ReturnType, const char* Name, const char* Parms );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassCount();
	static GlmUnsignedLong StaticGetClassFlags();
	static RClass* StaticGetClassIndexed( GlmUnsignedLong Index );
protected:
	static TDatArray<RClass*>* StaticGetClassList();
public:
	static RClass* StaticGetClassNamed( const char* Name );
	static RClass* StaticNew();
protected:
	static bool StaticParseCommandVarTypes( const char* ReturnType, const char* Parms, SRefCmdVarType& Return, TDatArray<SRefCmdVarType>& ParmTypes );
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
		GlmUnsignedLong	mIndex;
		CDatString		mText;
		GlmUnsignedLong	mReferences;
		CStringEntry();		// (stock 0x10088ba0; GlmRefString.cpp)
		~CStringEntry();	// (stock 0x10088be0)
	};

	TDatArray<CStringEntry*>	mEntries;		// 0: every entry ever made, by index
	CStringEntry				mHash[1024];	// 0x10: the heads of the chains, by STR_Hashi of the name
	CStringEntry				mFree;			// 0x8010: the head of the list of entries whose name went away

	CGemRefStringTable();
	~CGemRefStringTable();
	GlmUnsignedLong TableAddReference( GlmUnsignedLong Index );
	GlmUnsignedLong TableGetCount();
	GlmUnsignedLong TableIndexForString( const char* Text );
	GlmUnsignedLong TableRemoveReference( GlmUnsignedLong Index );
	const char* TableStringForIndex( GlmUnsignedLong Index );
	CStringEntry* HashHead( GlmUnsignedLong Hash ) { return &mHash[Hash & 0x3ff]; }
private:
	friend class CGemRefString;
	CStringEntry* AddEntry( const char* Text );
	CStringEntry* FindEntry( const char* Text );
	void RemoveEntry( CStringEntry* Entry );
};

class GLM_API CGemRefString
{
public:
	GlmUnsignedLong	mIndex;		// the entry's index plus one; 0: no name

	CGemRefString();
	CGemRefString( GlmUnsignedLong Index );
	CGemRefString( const CGemRefString& Other );
	CGemRefString( const char* Text );
	~CGemRefString();
	const char* operator*() const;
	CGemRefString& operator=( GlmUnsignedLong Index );
	CGemRefString& operator=( const CGemRefString& Other );
	CGemRefString& operator=( const char* Text );
	static CGemRefStringTable* StaticGetGlobalTable();
	static GlmUnsignedLong StaticIndexForString( const char* Text );
private:
	GlmUnsignedLong AddReference() const;
	GlmUnsignedLong RemoveReference() const;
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
	GlmUnsignedLong	mRetailUnknown18;	// 0x18: 0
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
	// (Part 3: the getters the engine imports for nodes; stock 0x10095710, 0x10095720, 0x10095740, 0x10095760. The
	// children are walked from mChildPrev along mPrev, as the stock code does.)
	T* TreeGetParent()
	{
		return mParent;
	}
	bool TreeHasChildren()
	{
		return mChildPrev!=ChildHead();
	}
	GlmUnsignedLong TreeGetChildCount()
	{
		GlmUnsignedLong Count = 0;
		for( TDatTreeItem* Link = mChildPrev; Link!=ChildHead(); Link = Link->mPrev )
			Count++;
		return Count;
	}
	T* TreeGetChild( GlmUnsignedLong Index )
	{
		TDatTreeItem* Link = mChildPrev;
		for( ; Link!=ChildHead() && Index; Index-- )
			Link = Link->mPrev;
		return Link==ChildHead() ? 0 : Link->mObject;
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

// (Checked where the stock binary layout is the build's own: U2_STOCK_ABI, Core's UnBuild.h.)
#if U2_STOCK_ABI
#define GLM_LAYOUT(x) static_assert( x, "the stock GlmLib layout: " #x )
#else
#define GLM_LAYOUT(x)
#endif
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
