/*=============================================================================
	UnRetail.cpp: what the retail Unreal II's Core.dll exports and the XMP
	source this tree comes from does not have. Each part says how it was
	found; "decompiled" means read from the stock Core.dll with Ghidra
	(tools/re/decomp.sh Core.dll <name>).
=============================================================================*/

#include "CorePrivate.h"

/*-----------------------------------------------------------------------------
	Globals other DLLs and programs of the retail game import.
-----------------------------------------------------------------------------*/

// Script tracing (Legend's debugging aid: every script and native call is logged while it is on). The DLLs with
// native functions test GTraceFuncs after each of them and call FFrame::MaybeDumpTraceInfo when it is set.
CORE_API UBOOL GTraceFuncs = 0;

// Set by the Engine while a level loads.
CORE_API UBOOL GIsLoadingLevel = 0;

// The script debugger's interface, in the stock launcher and editor. None here.
class FDebugInfo;
CORE_API FDebugInfo* GDebugInfo = NULL;

// Processor features, as the stock launcher reads them (plain C names in the export table).
extern "C" CORE_API UBOOL GIsMMX        = 0;
extern "C" CORE_API UBOOL GIsPentiumPro = 0;

/*-----------------------------------------------------------------------------
	Native function table for the tracer.
-----------------------------------------------------------------------------*/

// The script function object of every numbered native function, for the tracer's messages. Decompiled: the
// Engine calls this once the script packages are loaded.
static UFunction* GNativeUFunctionPtrs[EX_Max];
CORE_API void InitGNativeUFunctionPtrs()
{
	guard(InitGNativeUFunctionPtrs);
	GLog->Logf( NAME_DevLoad, TEXT("") );
	GLog->Logf( NAME_DevLoad, TEXT("Initializing GNativeUFunctionPtrs:") );
	for( INT i=0; i<ARRAY_COUNT(GNativeUFunctionPtrs); i++ )
		GNativeUFunctionPtrs[i] = NULL;
	for( TObjectIterator<UFunction> It; It; ++It )
		if( (It->FunctionFlags & FUNC_Native) && It->iNative>=EX_FirstNative && It->iNative<EX_Max )
			GNativeUFunctionPtrs[It->iNative] = *It;
	// (The stock function then logs the table, operators first, under DevLoad.)
	for( INT Pass=0; Pass<2; Pass++ )
		for( INT i=0; i<ARRAY_COUNT(GNativeUFunctionPtrs); i++ )
			if( GNativeUFunctionPtrs[i] && ((GNativeUFunctionPtrs[i]->FunctionFlags & FUNC_Operator)!=0)==(Pass==0) )
				GLog->Logf( NAME_DevLoad, Pass==0 ? TEXT("%5d: %-50s (operator)") : TEXT("%5d: %-50s"), i, GNativeUFunctionPtrs[i]->GetPathName() );
	unguard;
}

/*-----------------------------------------------------------------------------
	Script tracing: not written.
-----------------------------------------------------------------------------*/

// The stock functions format and log a line per call when tracing is on (console commands switch it on; it is
// off in a normal run). Here tracing cannot be switched on, so both do nothing. To be written from the stock DLL
// if the tracer is ever wanted.
void FFrame::MaybeDumpTraceInfo( const UObject* Context, INT B ) const
{
}
CORE_API void VARARGS appTracef( EName Type, const UObject* Context, const TCHAR* Fmt, ... )
{
}

/*-----------------------------------------------------------------------------
	UObject.
-----------------------------------------------------------------------------*/

// Decompiled: the stock function works only in licensee mode ([Core.System] LicenseeMode above 0, which the
// shipped game does not set) and then serializes a list of objects that watch other objects' destruction.
// Outside licensee mode it does nothing, and that is all this one does.
void UObject::SerializeDestroyObservers( FArchive& Ar )
{
}

// Decompiled. Loads the localized text of this object's variables: for the given class (the object's own when
// none is given), and with Propagate for its parent classes first.
void UObject::LoadLocalized( UBOOL Propagate, UClass* Class )
{
	guard(UObject::LoadLocalized);
	if( !Class )
		Class = GetClass();
	if( (Class->ClassFlags & CLASS_Localized) && !GIsEditor )
	{
		if( Propagate && Class->GetSuperClass() )
			LoadLocalized( Propagate, Class->GetSuperClass() );
		const TCHAR* IntName     = GetIndex()==INDEX_NONE ? Class->GetOuter()->GetName() : GetOuter()->GetName();
		const TCHAR* SectionName = GetIndex()==INDEX_NONE ? Class->GetName()             : GetName();
		for( TFieldIterator<UProperty> It(Class); It; ++It )
		{
			if( It->PropertyFlags & CPF_Localized )
			{
				for( INT i=0; i<It->ArrayDim; i++ )
				{
					const TCHAR* Key = It->GetName();
					TCHAR Temp[256];
					if( It->ArrayDim!=1 )
					{
						appSprintf( Temp, TEXT("%s[%i]"), It->GetName(), i );
						Key = Temp;
					}
					const TCHAR* Str = Localize( SectionName, Key, IntName, NULL, 1 );
					if( *Str )
						It->ImportText( Str, (BYTE*)this + It->Offset + i*It->ElementSize, 0, NULL );
				}
			}
		}
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	Script: goto and state changes, with the NotifyStateChange event.
-----------------------------------------------------------------------------*/

// All of this section is decompiled from the stock Core.dll; the declarations and their comments are in the
// retail Object.uc. (The stock functions also write a trace line when goto tracing is on; see the tracer above.)

void UObject::eventNotifyStateChange( FName OldState, FName NewState, FName Label, UBOOL bGoto, FString ContextNameStr, INT ContextLineNum )
{
	struct
	{
		FName   OldState;
		FName   NewState;
		FName   Label;
		BITFIELD bGoto:1;
		FString ContextNameStr;
		INT     ContextLineNum;
	} Parms;
	Parms.OldState       = OldState;
	Parms.NewState       = NewState;
	Parms.Label          = Label;
	Parms.bGoto          = bGoto ? FIRST_BITFIELD : 0;
	Parms.ContextNameStr = ContextNameStr;
	Parms.ContextLineNum = ContextLineNum;
	ProcessEvent( FindFunctionChecked(NAME_NotifyStateChange), &Parms );
}

// GotoState and GotoLabel. With bCurrentState the state stays and only the label is gone to.
void UObject::ProcessGotoState( FFrame& Stack, FName S, FName L, UBOOL bCurrentState )
{
	FName OldState = (StateFrame && StateFrame->StateNode!=GetClass()) ? StateFrame->StateNode->GetFName() : FName(NAME_None);
	FName NewState = bCurrentState ? OldState : S;
	if( GetFlags() & RF_NotifyStateChange )
		eventNotifyStateChange( OldState, NewState, L, 0, FString(Stack.Node->GetFullName()), Stack.LineNum );
	EGotoState Result = GOTOSTATE_Success;
	if( NewState==OldState || (Result=GotoState(NewState))==GOTOSTATE_Success )
	{
		if( !GotoLabel( L==NAME_None ? FName(NAME_Begin) : L ) && L!=NAME_None )
			Stack.Logf( NAME_Warning, TEXT("GotoState (%s %s): Label not found (line %d)"), *NewState, *L, Stack.LineNum );
	}
	else if( Result==GOTOSTATE_NotFound && NewState!=NAME_None && NewState!=NAME_Auto )
		Stack.Logf( NAME_Warning, TEXT("GotoState (%s %s): State not found (line %d)"), *NewState, *L, Stack.LineNum );
}

// The byte code's goto.
void UObject::execGoto( FFrame& Stack, RESULT_DECL )
{
	guardSlow(UObject::execGoto);
	P_GET_NAME(N);
	if( GetFlags() & RF_NotifyStateChange )
	{
		FName Current = (StateFrame && StateFrame->StateNode!=GetClass()) ? StateFrame->StateNode->GetFName() : FName(NAME_None);
		eventNotifyStateChange( Current, Current, N, 1, FString(Stack.Node->GetFullName()), Stack.LineNum );
	}
	if( !GotoLabel( N ) )
		Stack.Logf( TEXT("Goto (%s): Label not found (line %d)"), *N, Stack.LineNum );
	unguardexecSlow;
}
IMPLEMENT_FUNCTION( UObject, EX_GotoLabel, execGoto );

void UObject::execGotoLabel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(UObject::execGotoLabel);
	P_GET_NAME(L);
	P_FINISH;
	ProcessGotoState( Stack, NAME_None, L, 1 );
	unguardexecSlow;
}
IMPLEMENT_FUNCTION( UObject, 992, execGotoLabel );

/*-----------------------------------------------------------------------------
	Script: the retail Object's native functions XMP's Object does not have.
-----------------------------------------------------------------------------*/

// Decompiled from the stock Core.dll, with the retail Object.uc's declarations.

// native final function AddFlagSafe( int Flag ) / RemoveFlagSafe: the one flag script may set.
void UObject::execAddFlagSafe( FFrame& Stack, RESULT_DECL )
{
	P_GET_INT(Flag);
	P_FINISH;
	if( Flag==RF_NotifyStateChange )
		SetFlags( RF_NotifyStateChange );
	else
		Stack.Logf( NAME_ScriptWarning, TEXT("AddFlagSafe: invalid flag given") );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execAddFlagSafe );

void UObject::execRemoveFlagSafe( FFrame& Stack, RESULT_DECL )
{
	P_GET_INT(Flag);
	P_FINISH;
	if( Flag==RF_NotifyStateChange )
		ClearFlags( RF_NotifyStateChange );
	else
		Stack.Logf( NAME_ScriptWarning, TEXT("RemoveFlagSafe: invalid flag given") );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execRemoveFlagSafe );

// native static final function float Atan2( float Y, float X )
void UObject::execAtan2( FFrame& Stack, RESULT_DECL )
{
	P_GET_FLOAT(Y);
	P_GET_FLOAT(X);
	P_FINISH;
	*(FLOAT*)Result = appAtan2( Y, X );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execAtan2 );

// native final function bool IsProbing( name ProbeFunc ): false only for a probe the current state has switched off.
void UObject::execIsProbing( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(ProbeFunc);
	P_FINISH;
	INT Index = ProbeFunc.GetIndex();
	if( Index>=NAME_PROBEMIN && Index<NAME_PROBEMAX && StateFrame && !(StateFrame->ProbeMask & ((QWORD)1 << (Index-NAME_PROBEMIN))) )
		*(UBOOL*)Result = 0;
	else
		*(UBOOL*)Result = 1;
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execIsProbing );

// The state of one probe, and of all of them, to the log.
void UObject::DumpProbe( FName Probe ) const
{
	INT Index = Probe.GetIndex();
	if( Index<NAME_PROBEMIN )
		GLog->Logf( NAME_Log, TEXT("%-32s (%3d): 1 (< Min!?)"), *Probe, Index );
	else if( Index>=NAME_PROBEMAX )
		GLog->Logf( NAME_Log, TEXT("%-32s (%3d): 1 (>= Max!?)"), *Probe, Index );
	else if( !StateFrame )
		GLog->Logf( NAME_Log, TEXT("%-32s (%3d): 1 (no StateFrame!?)"), *Probe, Index );
	else if( StateFrame->ProbeMask & ((QWORD)1 << (Index-NAME_PROBEMIN)) )
		GLog->Logf( TEXT("%-32s (%3d): 1"), *Probe, Index );
	else
		GLog->Logf( TEXT("%-32s (%3d): 0"), *Probe, Index );
}
void UObject::DumpProbes() const
{
	GLog->Logf( NAME_Log, TEXT(" DumpProbes (%s) -- begin"), GetName() );
	for( INT i=NAME_PROBEMIN; i<NAME_PROBEMAX; i++ )
		DumpProbe( FName((EName)i) );
	GLog->Logf( NAME_Log, TEXT(" DumpProbes (%s) -- end"), GetName() );
}
// native final function name DumpProbes(). (As in the stock DLL, it does not step over the end of its parameters.)
void UObject::execDumpProbes( FFrame& Stack, RESULT_DECL )
{
	DumpProbes();
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execDumpProbes );

// native static function string GetLanguage()
void UObject::execGetLanguage( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	*(FString*)Result = GetLanguage();
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execGetLanguage );

// Where script is: the function and line, with more of the object the higher the level.
FString UObject::GetContext( FFrame& Stack, BYTE Level )
{
	FString Context = TEXT("NA");
	if( Stack.Node )
	{
		TCHAR Temp[256] = TEXT("");
		if( Level==0 )
			appSprintf( Temp, TEXT("%s (line %d)"), Stack.Node->GetFullName(), Stack.LineNum );
		else if( Level==1 )
		{
			FString Me = GetFullName();		// (GetFullName answers in shared static strings)
			appSprintf( Temp, TEXT("%s %s (line %d)"), *Me, Stack.Node->GetFullName(), Stack.LineNum );
		}
		else
		{
			FString Me = GetFullName();
			appSprintf( Temp, TEXT("%s (%s) %s (line %d)"), *Me, (StateFrame && StateFrame->StateNode) ? StateFrame->StateNode->GetName() : TEXT("NA"), Stack.Node->GetFullName(), Stack.LineNum );
		}
		Context = Temp;
	}
	return Context;
}
// native final static function string GetContext( optional byte Level )
void UObject::execGetContext( FFrame& Stack, RESULT_DECL )
{
	P_GET_BYTE_OPTX(Level,0);
	P_FINISH;
	*(FString*)Result = GetContext( Stack, Level );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execGetContext );

// native simulated final function TraceMessage( name TraceName, Object ContextObject, coerce string Msg )
void UObject::execTraceMessage( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(TraceName);
	P_GET_OBJECT(UObject,ContextObject);
	P_GET_STR(Msg);
	P_FINISH;
	appTracef( (EName)TraceName.GetIndex(), ContextObject, TEXT("%s"), *Msg );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execTraceMessage );

// native static final function ResetLoaders( object Pkg, bool DynamicOnly, bool ForceLazyLoad )
void UObject::execResetLoaders( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(UObject,Pkg);
	P_GET_UBOOL(DynamicOnly);
	P_GET_UBOOL(ForceLazyLoad);
	P_FINISH;
	ResetLoaders( Pkg, DynamicOnly, ForceLazyLoad );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execResetLoaders );

// native static function ObjListMemStats( bool bClear ): the stock function logs how the memory of the loaded
// objects changed since the last call with bClear, per object and per class (1.2 KB of code). Not written: it takes
// its parameter and logs nothing.
void UObject::execObjListMemStats( FFrame& Stack, RESULT_DECL )
{
	P_GET_UBOOL(bClear);
	P_FINISH;
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execObjListMemStats );

// native simulated final function bool DefinesFunction( name FuncName ), and its variants: with the name as a
// string, and static with the object as the first parameter.
void UObject::execDefinesFunction( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(FuncName);
	P_FINISH;
	*(UBOOL*)Result = FindFunction( FuncName, 0 )!=NULL;
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execDefinesFunction );

void UObject::execDefinesFunctionS( FFrame& Stack, RESULT_DECL )
{
	P_GET_STR(FuncName);
	P_FINISH;
	*(UBOOL*)Result = FindFunction( FName(*FuncName,FNAME_Intrinsic), 0 )!=NULL;
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execDefinesFunctionS );

void UObject::execStaticDefinesFunction( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(UObject,Obj);
	P_GET_NAME(FuncName);
	P_FINISH;
	*(UBOOL*)Result = Obj && Obj->FindFunction( FuncName, 0 )!=NULL;
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execStaticDefinesFunction );

void UObject::execStaticDefinesFunctionS( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(UObject,Obj);
	P_GET_STR(FuncName);
	P_FINISH;
	*(UBOOL*)Result = Obj && Obj->FindFunction( FName(*FuncName,FNAME_Intrinsic), 0 )!=NULL;
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execStaticDefinesFunctionS );

// native simulated final function bool CallFunction( name FuncName, optional Object ReturnObj, optional name
// ReturnVarName, optional int Index ), and its variants. Calls a function of no parameters by name; what it
// returns (four bytes, as in the stock DLL) goes to the named variable of ReturnObj.
static UBOOL RetailCallFunction( UObject* Obj, FName FuncName, UObject* ReturnObj, FName ReturnVarName, INT Index )
{
	if( !Obj )
		return 0;
	DWORD ReturnValue = 0;
	UFunction* Function = Obj->FindFunction( FuncName, 0 );
	if( Function )
		Obj->ProcessEvent( Function, &ReturnValue, NULL );
	if( ReturnObj && ReturnVarName!=NAME_None )
	{
		UProperty* Property = FindField<UProperty>( ReturnObj->GetClass(), *ReturnVarName );
		if( Property )
			Property->CopySingleValue( (BYTE*)ReturnObj + Property->Offset + Property->ElementSize*Index, &ReturnValue, NULL );
	}
	return Function!=NULL;
}
void UObject::execCallFunction( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(FuncName);
	P_GET_OBJECT_OPTX(UObject,ReturnObj,NULL);
	P_GET_NAME_OPTX(ReturnVarName,NAME_None);
	P_GET_INT_OPTX(Index,0);
	P_FINISH;
	*(UBOOL*)Result = RetailCallFunction( this, FuncName, ReturnObj, ReturnVarName, Index );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execCallFunction );

void UObject::execCallFunctionS( FFrame& Stack, RESULT_DECL )
{
	P_GET_STR(FuncName);
	P_GET_OBJECT_OPTX(UObject,ReturnObj,NULL);
	P_GET_STR_OPTX(ReturnVarName,TEXT(""));
	P_GET_INT_OPTX(Index,0);
	P_FINISH;
	*(UBOOL*)Result = RetailCallFunction( this, FName(*FuncName,FNAME_Intrinsic), ReturnObj, ReturnVarName.Len() ? FName(*ReturnVarName,FNAME_Intrinsic) : FName(NAME_None), Index );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execCallFunctionS );

void UObject::execStaticCallFunction( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(UObject,Obj);
	P_GET_NAME(FuncName);
	P_GET_OBJECT_OPTX(UObject,ReturnObj,NULL);
	P_GET_NAME_OPTX(ReturnVarName,NAME_None);
	P_GET_INT_OPTX(Index,0);
	P_FINISH;
	*(UBOOL*)Result = RetailCallFunction( Obj, FuncName, ReturnObj, ReturnVarName, Index );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execStaticCallFunction );

void UObject::execStaticCallFunctionS( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(UObject,Obj);
	P_GET_STR(FuncName);
	P_GET_OBJECT_OPTX(UObject,ReturnObj,NULL);
	P_GET_STR_OPTX(ReturnVarName,TEXT(""));
	P_GET_INT_OPTX(Index,0);
	P_FINISH;
	*(UBOOL*)Result = RetailCallFunction( Obj, FName(*FuncName,FNAME_Intrinsic), ReturnObj, ReturnVarName.Len() ? FName(*ReturnVarName,FNAME_Intrinsic) : FName(NAME_None), Index );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execStaticCallFunctionS );

// Variables by name, as text. A variable can be read when it is public, and set when it is also not const.
UBOOL UObject::CanGetProperty( const FString& PropName )
{
	UProperty* Property = FindField<UProperty>( GetClass(), *PropName );
	return Property && (Property->GetFlags() & RF_Public);
}
UBOOL UObject::CanSetProperty( const FString& PropName )
{
	UProperty* Property = FindField<UProperty>( GetClass(), *PropName );
	return Property && (Property->GetFlags() & RF_Public) && !(Property->PropertyFlags & CPF_Const);
}
void UObject::SetPropertyText( const FString& PropName, const FString& Value )
{
	UProperty* Property = FindField<UProperty>( GetClass(), *PropName );
	if( Property && (Property->GetFlags() & RF_Public) && !(Property->PropertyFlags & CPF_Const) )
		Property->ImportText( *Value, (BYTE*)this + Property->Offset, PPF_Localized, NULL );
}
// The variable's text ("Name" or "Name[3]"), of this object or with bDefault of its class's default object.
FString UObject::GetPropertyText( const FString& PropName, UBOOL bDefault )
{
	TCHAR   Value[1024] = TEXT("");
	FString Name  = PropName;
	INT     Index = 0;
	if( Name.Right(1)==TEXT("]") )
	{
		INT Open = Name.InStr( TEXT("[") );
		if( Open>=0 )
		{
			Index = appAtoi( *Name.Mid( Open+1, Name.Len()-Open-2 ) );
			Name  = Name.Left( Open );
		}
	}
	UProperty* Property = FindField<UProperty>( GetClass(), *Name );
	if( Property && (Property->GetFlags() & RF_Public) )
	{
		BYTE* Data = bDefault ? (BYTE*)GetClass()->GetDefaultObject() : (BYTE*)this;
		Property->ExportText( Index, Value, Data, Data, PPF_Localized );
	}
	return Value;
}
void UObject::execCanGetProperty( FFrame& Stack, RESULT_DECL )
{
	P_GET_STR(PropName);
	P_FINISH;
	*(UBOOL*)Result = CanGetProperty( PropName );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execCanGetProperty );

void UObject::execCanSetProperty( FFrame& Stack, RESULT_DECL )
{
	P_GET_STR(PropName);
	P_FINISH;
	*(UBOOL*)Result = CanSetProperty( PropName );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execCanSetProperty );

// native simulated final function SetPropertyTextDefault( string PropName ): back to the class default.
void UObject::execSetPropertyTextDefault( FFrame& Stack, RESULT_DECL )
{
	P_GET_STR(PropName);
	P_FINISH;
	SetPropertyText( PropName, GetPropertyText( PropName, 1 ) );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execSetPropertyTextDefault );

/*-----------------------------------------------------------------------------
	Strings.
-----------------------------------------------------------------------------*/

// The last occurrence of a character (the stock one jumps to the C library's wcsrchr).
CORE_API TCHAR* appStrrchr( const TCHAR* String, INT c )
{
	TCHAR* Last = NULL;
	for( ; ; String++ )
	{
		if( *String==(TCHAR)c )
			Last = (TCHAR*)String;
		if( !*String )
			return Last;
	}
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
