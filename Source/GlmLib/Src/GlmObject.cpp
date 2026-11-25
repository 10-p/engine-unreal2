/*=============================================================================
	GlmObject.cpp: Golem's objects, classes and reference pointers (part 1 of
	the rewrite). Written from the stock GlmLib.dll; each function names the
	stock function it is.

	Not written yet, and so the stock DLL's in the hybrid build: RObject's
	ExecuteCommand* (nothing the game runs calls them), and RClass's copy
	constructor and assignment.

	Every class object of the stock DLL is made by its static initialisers
	when it loads, before the hooks are put in: those keep the stock table.
=============================================================================*/

#include "GlmLib.h"
#include <string.h>
#include "feast.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	CRefPtr.
-----------------------------------------------------------------------------*/

// A link to nothing, in a list of its own. (Stock 0x10070090.)
CRefPtrLink::CRefPtrLink()
:	mObject( 0 ), mOwner( 0 )
{
}
GLM_HOOK_SYM( 0x10070090, "??0CRefPtrLink@GLM@@QAE@XZ" )

//
// A link for a new reference pointer: a used one from the free list, or a new one. (Stock 0x100705b0. The
// allocator's option 1 is switched off around the allocation and put back.)
//
CRefPtrLink* CRefPtr::StaticPoolAlloc()
{
	CRefPtrLink* Link = sFreeList.mPrev;
	if( Link==&sFreeList )
	{
		GlmUnsignedLong Saved = MEM_GetAlloc()->MemGetOption( 1 );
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
		GlmUnsignedLong Offset = GlmAddressBits( Class );	// (the stock function uses its parameter's place for the result)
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
bool RClass::IsDerivedFrom( RClass* Class, GlmUnsignedLong* Offset )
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
		for( GlmUnsignedLong i=0; i<Test->mInterfaces.mCount; i++ )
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
void RClass::AddInterface( RClass* Class, GlmUnsignedLong Offset )
{
	GlmUnsignedLong i = mInterfaces.AddUninitialized( 1 );
	mInterfaces.mData[i].mClass = Class;
	mInterfaces.mData[i].mOffset = Offset;
}
GLM_HOOK( 0x10075010, RClass::AddInterface )

// (Stock 0x100756d0.)
RClass* RClass::StaticGetClassNamed( const char* Name )
{
	if( !Name )
		return 0;
	GlmUnsignedLong Hash = STR_Hashi( Name );
	for( GlmUnsignedLong i=0; i<StaticGetClassList()->mCount; i++ )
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
void RClass::ClassInit( const char* Name, RClass* Super, GlmUnsignedLong Flags, RObject* (*InStaticNew)() )
{
	mName = Name;
	mNameHash = STR_Hashi( Name );
	mSuper = Super;
	mFlags = Flags;
	mStaticNew = InStaticNew;
	TDatArray<RClass*>* List = StaticGetClassList();
	GlmUnsignedLong i = List->AddUninitialized( 1 );
	List->mData[i] = this;
}
GLM_HOOK_SYM( 0x10075750, "?ClassInit@RClass@GLM@@UAEXPBDPAV12@KP6APAVRObject@2@XZ@Z" )

//
// An empty class: no name, no commands, no interfaces. (Stock 0x10072590. Name hash, parent, flags and
// StaticNew are left as they are: StaticNew clears the memory, ClassInit sets them.)
//
RClass::RClass()
{
}
GLM_HOOK_SYM( 0x10072590, "??0RClass@GLM@@QAE@XZ" )

// (Stock 0x10072610: the members, then RObject's.)
RClass::~RClass()
{
}
GLM_HOOK_SYM( 0x10072610, "??1RClass@GLM@@UAE@XZ" )
// (Its deleting destructor, stock 0x10072760, frees through MEM_GetAlloc() as RClass's operator delete does.)
GLM_HOOK_SYM( 0x10072760, "??_GRClass@GLM@@UAEPAXI@Z" )

// (Stock 0x100704d0, 0x100704f0: in the allocator's memory, cleared.)
void* RClass::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RClass) );
	memset( Memory, 0, sizeof(RClass) );
	return Memory;
}
void RClass::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}

//
// Every class there is, in the order they were made. (Stock 0x10072080.) In the hybrid build it is the stock
// DLL's list, which its classes fill when it loads, before anything here runs; the destructor at exit is the
// one the stock DLL registered with its C runtime.
//
#if GLM_HYBRID
GLM_VAR( unsigned char,			GClassListGuard,	0x1029a4fc )
GLM_VAR( TDatArray<RClass*>,	GClassList,			0x1029a4ec )
#endif
TDatArray<RClass*>* RClass::StaticGetClassList()
{
#if GLM_HYBRID
	if( !(GClassListGuard() & 1) )
	{
		GClassListGuard() |= 1;
		GlmConstruct< TDatArray<RClass*> >( &GClassList() );
		typedef void (__cdecl* FExit)();
		((int (__cdecl*)( FExit ))GlmStock( 0x1017de9e ))( (FExit)GlmStock( 0x102193c0 ) );	// (the stock's atexit)
	}
	return &GClassList();
#else
	static TDatArray<RClass*> List;
	return &List;
#endif
}
GLM_HOOK_SYM( 0x10072080, "?StaticGetClassList@RClass@GLM@@KAPAV?$TDatArray@PAVRClass@GLM@@@2@XZ" )

// (Stock 0x10074ac0.)
GlmUnsignedLong RClass::GetCommandCount()
{
	return mCommands.mCount;
}
GLM_HOOK( 0x10074ac0, RClass::GetCommandCount )

// (Stock 0x10074ad0.)
RClass::SRefCmd* RClass::GetCommandIndexed( GlmUnsignedLong Index )
{
	if( Index >= mCommands.mCount )
		return 0;
	return &mCommands.mData[Index];
}
GLM_HOOK( 0x10074ad0, RClass::GetCommandIndexed )

// The command of a name, whatever its case. (Stock 0x10074af0.)
RClass::SRefCmd* RClass::GetCommandNamed( const char* Name )
{
	if( !Name )
		return 0;
	GlmUnsignedLong Hash = STR_Hashi( Name );
	for( GlmUnsignedLong i=0; i<mCommands.mCount; i++ )
	{
		SRefCmd* Cmd = &mCommands.mData[i];
		if( Cmd->mNameHash==Hash && _stricmp( *Cmd->mName, Name )==0 )
			return Cmd;
	}
	return 0;
}
GLM_HOOK( 0x10074af0, RClass::GetCommandNamed )

// (Stock 0x10071ef0.)
RClass::SRefCmd::~SRefCmd()
{
}
GLM_HOOK_SYM( 0x10071ef0, "??1SRefCmd@RClass@GLM@@QAE@XZ" )

/*-----------------------------------------------------------------------------
	Commands: a function of an object that is run by name, its return type
	and parameters given as C text ("int", "(char* Name, float Scale)") and
	read with a FEAST lexer.
-----------------------------------------------------------------------------*/

// FEAST, the lexer and parser library linked into the DLL. In the hybrid build its copy in the stock DLL (it keeps
// its client in a variable of its own); otherwise the library's.
#if GLM_HYBRID
static FEAST::ILibClient* FeastSetClient( FEAST::ILibClient* Client )
{
	return ((FEAST::ILibClient* (__cdecl*)( FEAST::ILibClient* ))GlmStock( 0x101c6510 ))( Client );
}
static FEAST::ILexLexer* FeastLexCreate()
{
	return ((FEAST::ILexLexer* (__cdecl*)())GlmStock( 0x101c2eb0 ))();
}
#else
static FEAST::ILibClient* FeastSetClient( FEAST::ILibClient* Client )	{ return FEAST::LIB_SetClient( Client ); }
static FEAST::ILexLexer* FeastLexCreate()								{ return FEAST::ILexLexer::LexCreate(); }
#endif

// The client FEAST allocates through: none of Golem's, the library's default. (Stock 0x1008b490.)
GLM_API FEAST::ILibClient* SCR_FeastGetClient();
FEAST::ILibClient* SCR_FeastGetClient()
{
	return 0;
}
GLM_HOOK( 0x1008b490, SCR_FeastGetClient )

GLM_VAR( FEAST::ILexLexer*, GCommandLexer, 0x1029a95c )	// made at the first command

// The lexer's tags.
enum
{
	CMDTOK_None, CMDTOK_Identifier, CMDTOK_Unsigned, CMDTOK_Signed, CMDTOK_Void, CMDTOK_Char, CMDTOK_Long,
	CMDTOK_Int, CMDTOK_Float, CMDTOK_Star, CMDTOK_LeftParen, CMDTOK_RightParen, CMDTOK_Comma,
};

//
// Reads a command's return type ("void", "int", "char*", "RObject*") and parameter list ("(int a, float* b)")
// into the types RegisterCommand keeps: void, an integer, a float, a text or another pointer; char and names of
// types are taken only as pointers; "signed" and "unsigned" are passed over. (Stock 0x10075060.)
//
bool RClass::StaticParseCommandVarTypes( const char* ReturnType, const char* Parms, SRefCmdVarType& Return, TDatArray<SRefCmdVarType>& ParmTypes )
{
	if( !GCommandLexer() )
	{
		FEAST::ILibClient* OldClient = FeastSetClient( SCR_FeastGetClient() );
		FEAST::ILexLexer* Lexer = GCommandLexer() = FeastLexCreate();
		Lexer->LexCaseSensitivity( true );
		Lexer->LexTokenPriority( 0 );
		Lexer->LexRegisterToken( CMDTOK_None, "." );
		Lexer->LexTokenPriority( 1 );
		Lexer->LexRegisterToken( CMDTOK_None, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Whitespace ) );
		Lexer->LexRegisterToken( CMDTOK_Identifier, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Identifier ) );
		Lexer->LexTokenPriority( 2 );
		Lexer->LexRegisterToken( CMDTOK_Unsigned, "unsigned" );
		Lexer->LexRegisterToken( CMDTOK_Signed, "signed" );
		Lexer->LexRegisterToken( CMDTOK_Void, "void" );
		Lexer->LexRegisterToken( CMDTOK_Char, "char" );
		Lexer->LexRegisterToken( CMDTOK_Long, "long" );
		Lexer->LexRegisterToken( CMDTOK_Int, "int" );
		Lexer->LexRegisterToken( CMDTOK_Float, "float" );
		Lexer->LexRegisterToken( CMDTOK_Star, "\\*" );
		Lexer->LexRegisterToken( CMDTOK_LeftParen, "\\(" );
		Lexer->LexRegisterToken( CMDTOK_RightParen, "\\)" );
		Lexer->LexRegisterToken( CMDTOK_Comma, "\\," );
		Lexer->LexFinalize();
		FeastSetClient( OldClient );
	}
	if( !ReturnType || !Parms )
	{
		LOG_Logf( (char*)"REF_ParseCommandVarTypes: Missing return type or parameter string" );
		return false;
	}
	FEAST::ILexLexer* Lexer = GCommandLexer();
	FEAST::SLexToken Token;
	Return.mType = 0;
	Return.mSize = 0;
	ParmTypes.Remove( 0, ParmTypes.mCount );
	ParmTypes.Shrink();

	// The return type.
	Lexer->LexSetText( ReturnType, 0, 0, 4 );
	if( !Lexer->LexGetToken( &Token, true ) )
	{
		LOG_Logf( (char*)"Expecting token during return type" );
		return false;
	}
	while( Token.mTag==CMDTOK_Unsigned || Token.mTag==CMDTOK_Signed )
		if( !Lexer->LexGetToken( &Token, true ) )
		{
			LOG_Logf( (char*)"Expecting token during return type" );
			return false;
		}
	bool NeedsPointer = false;
	switch( Token.mTag )
	{
		case CMDTOK_Void:		Return.mType = 0; Return.mSize = 0;	break;
		case CMDTOK_Char:		Return.mType = 1; Return.mSize = 1; NeedsPointer = true;	break;
		case CMDTOK_Long:
		case CMDTOK_Int:		Return.mType = 1; Return.mSize = 4;	break;
		case CMDTOK_Float:		Return.mType = 2; Return.mSize = 4;	break;
		case CMDTOK_Identifier:	Return.mType = 0; Return.mSize = 0; NeedsPointer = true;	break;
	}
	if( Lexer->LexGetToken( &Token, false )==CMDTOK_Star )
	{
		do
		{
			Lexer->LexGetToken( &Token, true );
			Return.mType = (Return.mType==1 && NeedsPointer) ? 3 : 4;
			Return.mSize = 4;
			NeedsPointer = false;
		}
		while( Lexer->LexGetToken( &Token, false )==CMDTOK_Star );
	}
	else if( NeedsPointer )
	{
		LOG_Logf( (char*)"Return type must be a pointer; expecting '*'" );
		return false;
	}

	// The parameters.
	Lexer->LexSetText( Parms, 0, 0, 4 );
	if( Lexer->LexGetToken( &Token, true )!=CMDTOK_LeftParen )
	{
		LOG_Logf( (char*)"Expecting '('" );
		return false;
	}
	if( Lexer->LexGetToken( &Token, false )==CMDTOK_RightParen )
		return true;
	GlmUnsignedLong ParmIndex = ParmTypes.Add( 1 );	// (first: the array may move)
	SRefCmdVarType* Parm = &ParmTypes.mData[ParmIndex];
	if( !Lexer->LexGetToken( &Token, true ) )
	{
		LOG_Logf( (char*)"Expecting token during parameter type" );
		return false;
	}
	for( ;; )
	{
		if( Token.mTag!=CMDTOK_Unsigned && Token.mTag!=CMDTOK_Signed )
		{
			NeedsPointer = false;
			switch( Token.mTag )
			{
				case CMDTOK_Void:		Parm->mType = 0; Parm->mSize = 0; NeedsPointer = true;	break;
				case CMDTOK_Char:		Parm->mType = 1; Parm->mSize = 1; NeedsPointer = true;	break;
				case CMDTOK_Long:
				case CMDTOK_Int:		Parm->mType = 1; Parm->mSize = 4;	break;
				case CMDTOK_Float:		Parm->mType = 2; Parm->mSize = 4;	break;
				case CMDTOK_Identifier:	Parm->mType = 0; Parm->mSize = 0; NeedsPointer = true;	break;
			}
			if( Lexer->LexGetToken( &Token, false )==CMDTOK_Star )
			{
				do
				{
					Lexer->LexGetToken( &Token, true );
					Parm->mType = (Parm->mType==1 && NeedsPointer) ? 3 : 4;
					Parm->mSize = 4;
					NeedsPointer = false;
				}
				while( Lexer->LexGetToken( &Token, false )==CMDTOK_Star );
			}
			else if( NeedsPointer )
			{
				LOG_Logf( (char*)"Parameter type must be a pointer; expecting '*'" );
				return false;
			}
			// (The parameter's name, if it has one.)
			if( Lexer->LexGetToken( &Token, false )==CMDTOK_Identifier )
				Lexer->LexGetToken( &Token, true );
			Lexer->LexGetToken( &Token, true );
			if( Token.mTag==CMDTOK_RightParen )
				return true;
			if( Token.mTag!=CMDTOK_Comma )
			{
				LOG_Logf( (char*)"Expecting ',' or ')'" );
				return false;
			}
			GlmUnsignedLong ParmIndex2 = ParmTypes.Add( 1 );	// (first: the array may move)
			Parm = &ParmTypes.mData[ParmIndex2];
		}
		if( !Lexer->LexGetToken( &Token, true ) )
		{
			LOG_Logf( (char*)"Expecting token during parameter type" );
			return false;
		}
	}
}
GLM_HOOK_SYM( 0x10075060, "?StaticParseCommandVarTypes@RClass@GLM@@KA_NPBD0AAUSRefCmdVarType@12@AAV?$TDatArray@USRefCmdVarType@RClass@GLM@@@2@@Z" )

//
// Makes Function a command of the class's objects, called Name, with the return type and parameters as C text.
// Every parameter has to be of four bytes, the return value too or none. (Stock 0x10075820. The log is opened
// first: classes register their commands while the DLL loads.)
//
bool RClass::RegisterCommand( void* Function, const char* ReturnType, const char* Name, const char* Parms )
{
	LOG_Init( LOGLEVEL_Log, LOGFLAG_Alert );
	SRefCmdVarType Return;
	TDatArray<SRefCmdVarType> ParmTypes;
	if( !StaticParseCommandVarTypes( ReturnType, Parms, Return, ParmTypes ) )
	{
		LOG_Logf( (char*)"Unable to register command %s %s%s: Cannot decipher return type and/or parameters", ReturnType, Name, Parms );
		return false;
	}
	if( Return.mSize!=0 && Return.mSize!=4 )
	{
		LOG_Logf( (char*)"Unable to register command %s %s%s: Return type is an invalid size", ReturnType, Name, Parms );
		return false;
	}
	for( GlmUnsignedLong i=0; i<ParmTypes.mCount; i++ )
		if( ParmTypes.mData[i].mSize!=4 )
		{
			LOG_Logf( (char*)"Unable to register command %s %s%s: Parameter %d type is an invalid size", ReturnType, Name, Parms, i );
			return false;
		}
	GlmUnsignedLong CmdIndex = mCommands.Add( 1 );	// (first: the array may move)
	SRefCmd* Cmd = &mCommands.mData[CmdIndex];
	Cmd->mName = Name;
	Cmd->mNameHash = STR_Hashi( Name );
	Cmd->mFunction = Function;
	Cmd->mReturn = Return;
	Cmd->mParms = ParmTypes;
	return true;
}
GLM_HOOK( 0x10075820, RClass::RegisterCommand )

/*-----------------------------------------------------------------------------
	The out-of-line array functions of the stock code for the arrays above
	(the template's own, GlmCore.h: here only made and put in place).
-----------------------------------------------------------------------------*/

template TDatArray<RClass::SRefCmd>::TDatArray( GlmUnsignedLong );
template TDatArray<RClass::SRefCmd>::~TDatArray();
template TDatArray<RClass::SInterface>::~TDatArray();
template TDatArray<RClass::SRefCmdVarType>::~TDatArray();
template TDatArray<RClass*>::~TDatArray();
GLM_HOOK_SYM( 0x10072110, "??0?$TDatArray@USRefCmd@RClass@GLM@@@GLM@@QAE@K@Z" )
GLM_HOOK_SYM( 0x10072520, "??1?$TDatArray@USRefCmd@RClass@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x10071ac0, "??1?$TDatArray@USInterface@RClass@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x10071cc0, "??1?$TDatArray@USRefCmdVarType@RClass@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x10071b50, "??1?$TDatArray@PAVRClass@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10072370, TDatArray<RClass::SRefCmd>::Remove )
GLM_HOOK( 0x1006ff00, TDatArray<RClass::SRefCmd>::Shrink )
GLM_HOOK( 0x100757a0, TDatArray<RClass::SRefCmd>::Add )
GLM_HOOK( 0x1006fbd0, TDatArray<RClass::SRefCmd>::AddUninitialized )
GLM_HOOK( 0x1006ff70, TDatArray<RClass::SInterface>::Shrink )
GLM_HOOK( 0x10074b70, TDatArray<RClass::SRefCmdVarType>::operator= )
GLM_HOOK( 0x10074c30, TDatArray<RClass::SRefCmdVarType>::Add )
GLM_HOOK( 0x10070240, TDatArray<RClass::SRefCmdVarType>::Shrink )
GLM_HOOK( 0x1006fe70, TDatArray<RClass::SRefCmdVarType>::AddUninitialized )
GLM_HOOK( 0x10070020, TDatArray<RClass*>::Shrink )
GLM_HOOK( 0x10074980, TDatArray<RClass*>::AddUninitialized )
GLM_HOOK( 0x1006fc70, TDatArray<RClass::SInterface>::AddUninitialized )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
