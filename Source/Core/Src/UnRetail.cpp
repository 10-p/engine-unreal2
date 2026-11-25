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

// Script tracing (Legend's debugging aid: every script and native call is logged while it is on) and the log
// echo. The console commands "TRACE ..." set these (UObject::StaticExec); FFrame::Step tests GTraceFuncs before
// every native function it runs.
CORE_API UBOOL          GTraceFuncs            = 0;
CORE_API UBOOL          GTraceGotos            = 0;
CORE_API UBOOL          GTraceShowFName        = 1;
CORE_API UBOOL          GTraceShowTime         = 1;
CORE_API UBOOL          GTraceShowFullName     = 0;
CORE_API INT            GTraceShowPadding      = 0;
CORE_API TCHAR          GTraceName[64]         = TEXT("");
CORE_API TCHAR          GTraceClass[64]        = TEXT("");
CORE_API FOutputDevice* GTraceOutputDeviceHook = NULL;
CORE_API FOutputDevice* GLogOutputDeviceHook   = NULL;

// When the script profile was last reset ("RESETPROFILE"), in seconds since the start.
CORE_API DOUBLE         GProfileStartTime      = 0.0;

// Set by the Engine while a level loads.
CORE_API UBOOL GIsLoadingLevel = 0;

// The script debugger's interface, in the stock launcher and editor. None here.
class FDebugInfo;
CORE_API FDebugInfo* GDebugInfo = NULL;

// Processor features, as the stock launcher reads them (plain C names in the export table).
extern "C" CORE_API UBOOL GIsMMX        = 0;
extern "C" CORE_API UBOOL GIsPentiumPro = 0;
extern "C" CORE_API UBOOL GIsKatmai     = 0;
extern "C" CORE_API UBOOL GIsK6         = 0;
extern "C" CORE_API UBOOL GIs3DNow      = 0;

// (Stock 0x1015a0d0: one "ret".)
CORE_API void appEnableFastMath( UBOOL Enable )
{
}

/*-----------------------------------------------------------------------------
	Native function table for the tracer.
-----------------------------------------------------------------------------*/

// The script function object of every numbered native function, for the tracer's messages. Decompiled: the
// Engine calls this once the script packages are loaded.
CORE_API UFunction* GNativeUFunctionPtrs[EX_Max];
CORE_API void InitGNativeUFunctionPtrs()
{
	guard(InitGNativeUFunctionPtrs);
	GLog->Logf( NAME_DevLoad, TEXT("") );
	GLog->Logf( NAME_DevLoad, TEXT("Initializing GNativeUFunctionPtrs") );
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
	Script tracing.
-----------------------------------------------------------------------------*/

//
// Log a line of the trace Type about Context, in front of it the trace's name, the time and the object's name
// as the trace options say. Nothing is logged for an object the trace is not limited to, or when the trace's
// name is suppressed (the three TR_ names after TR_Always cannot be). (Stock 0x1015a130.)
//
CORE_API void VARARGS appTracef( EName Type, const UObject* Context, const TCHAR* Fmt, ... )
{
	static UBOOL bFree = 1;		// (not while a trace line is being logged: logging can run script)
	if
	(	bFree
	&&	(!appStrlen(GTraceName)  || (Context && appStricmp( Context->GetName(), GTraceName )==0))
	&&	(!appStrlen(GTraceClass) || (Context && Context->IsA( GTraceClass )))
	&&	((Type>NAME_TR_Always && Type<NAME_TR_Max) || !FName::SafeSuppressed(Type)) )
	{
		TCHAR Temp[4096] = TEXT("");
		if( GTraceShowFName )
			appSprintf( Temp, TEXT("%-11s "), *FName(Type) );
		if( GTraceShowTime )
			appSprintf( Temp+appStrlen(Temp), TEXT("%8.3f "), appSeconds() );
		if( GTraceShowFullName )
			appSprintf( Temp+appStrlen(Temp), TEXT("%-*s "), Abs(GTraceShowPadding), Context ? Context->GetFullName() : TEXT("NULL") );
		else
			appSprintf( Temp+appStrlen(Temp), TEXT("%-*s "), Abs(GTraceShowPadding), Context ? Context->GetName() : TEXT("NULL") );
		INT Len = appStrlen( Temp );
		GET_VARARGS( Temp+Len, ARRAY_COUNT(Temp)-Len, Fmt, Fmt );
		bFree = 0;
		(GTraceOutputDeviceHook ? GTraceOutputDeviceHook : GLog)->Log( Temp );
		bFree = 1;
	}
}

//
// Called by FFrame::Step for the function token B it is about to run, while GTraceFuncs is on: a trace line
// with the function's name and kind. Operators and Object's own functions are left out. (Stock 0x10121300.)
//
void FFrame::MaybeDumpTraceInfo( const UObject* Context, INT B ) const
{
	static UBOOL bFree = 1;
	if( !bFree )
		return;
	if( Context && GTraceOutputDeviceHook && (Context->IsA( TEXT("UWindowBase") ) || Context->IsA( TEXT("Canvas") )) )
		return;		// (what draws the console the trace is echoed to)
	if( appStrlen(GTraceName) && (!Context || appStricmp( Context->GetName(), GTraceName )!=0) )
		return;
	if( appStrlen(GTraceClass) && (!Context || !Context->IsA( GTraceClass )) )
		return;
	bFree = 0;
	const TCHAR* Name = NULL;
	const TCHAR* Kind = NULL;
	if( B==EX_GlobalFunction || B==EX_VirtualFunction )
	{
		Name = *ReadNamePassive();
		Kind = B==EX_GlobalFunction ? TEXT("global") : TEXT("virtual");
	}
	else if( B==EX_FinalFunction )
	{
		UFunction* Function = (UFunction*)ReadObjectPassive();
		if( !Function )
		{
			bFree = 1;
			return;
		}
		Name = Function->GetPathName();
		Kind = (Function->FunctionFlags & FUNC_Native) ? TEXT("final native") : TEXT("final");
	}
	else
	{
		if( B<EX_ExtendedNative )
		{
			bFree = 1;
			return;
		}
		if( B<EX_FirstNative )
			B = (B-EX_ExtendedNative)*0x100 + *Code;
		// (The stock code does not test for a native index no script function is declared for.)
		UFunction* Function = GNativeUFunctionPtrs[B];
		if( !Function || (Function->FunctionFlags & FUNC_Operator) )
		{
			bFree = 1;
			return;
		}
		Name = Function->GetPathName();
		Kind = TEXT("indexed native");
	}
	if( Name && !appStrstr( Name, TEXT("Core.Object.") ) )
		appTracef( NAME_TR_Function, Context, TEXT("%*s (line=%*d): %s (%s)"), GTraceShowPadding, Node ? Node->GetPathName() : TEXT("NA"), GTraceShowPadding ? 5 : 0, LineNum, Name, Kind );
	bFree = 1;
}

/*-----------------------------------------------------------------------------
	Log events ("TRACE EVENT TOGGLE|SUPPRESS|ENABLE <names>").
-----------------------------------------------------------------------------*/

// A log event (Log, Warning, DevLoad...) is a name; a suppressed one is not logged. All decompiled
// (stock 0x10145c10 to 0x10145d60).

void UObject::EventToggle( FName Event )
{
	FName::GetEntry( Event.GetIndex() )->Flags ^= RF_Suppress;
}
void UObject::EventEnable( FName Event, UBOOL bEnable )
{
	if( bEnable )
		FName::GetEntry( Event.GetIndex() )->Flags &= ~RF_Suppress;
	else
		FName::GetEntry( Event.GetIndex() )->Flags |= RF_Suppress;
}
void UObject::EventToggleAndLog( FName Event, FOutputDevice& Ar )
{
	if( FName::GetEntry( Event.GetIndex() )->Flags & RF_Suppress )
	{
		Ar.Logf( TEXT("ToggleEvent -- enabling: %s"), *Event );
		FName::GetEntry( Event.GetIndex() )->Flags &= ~RF_Suppress;
	}
	else
	{
		Ar.Logf( TEXT("ToggleEvent -- suppressing: %s"), *Event );
		FName::GetEntry( Event.GetIndex() )->Flags |= RF_Suppress;
	}
}
void UObject::EventEnableAndLog( FName Event, UBOOL bEnable, FOutputDevice& Ar )
{
	if( bEnable )
	{
		Ar.Logf( TEXT("EnableEvent -- enabling: %s"), *Event );
		FName::GetEntry( Event.GetIndex() )->Flags &= ~RF_Suppress;
	}
	else
	{
		Ar.Logf( TEXT("EnableEvent -- suppressing: %s"), *Event );
		FName::GetEntry( Event.GetIndex() )->Flags |= RF_Suppress;
	}
}
void UObject::ProcessEventCommand( ProcessEventType PE, const TCHAR* EventList, FOutputDevice& Ar )
{
	TCHAR Token[32];
	while( ParseToken( EventList, Token, ARRAY_COUNT(Token), 0 ) )
	{
		FName Event( Token, FNAME_Find );
		if( Event==NAME_None )
			Ar.Logf( TEXT("ProcessEventCommand -- invalid event: %s"), Token );
		else if( PE==PE_Toggle )
			EventToggleAndLog( Event, Ar );
		else if( PE==PE_Suppress )
			EventEnableAndLog( Event, 0, Ar );
		else if( PE==PE_Enable )
			EventEnableAndLog( Event, 1, Ar );
	}
}

/*-----------------------------------------------------------------------------
	The script disassembler's output.
-----------------------------------------------------------------------------*/

//
// A line of the listing: the position of the token (iCode is the position after it), its byte, and the text,
// indented. Written to the archive as ANSI text. (Stock 0x1011c750.)
//
void VARARGS FDisasmInfo::Logf( INT iCode, const TCHAR* Fmt, ... )
{
	if( Ar )
	{
		static TCHAR Text[256];
		GET_VARARGS( Text, ARRAY_COUNT(Text), Fmt, Fmt );
		FStringOutputDevice Line;
		Line.Logf( TEXT("%08X: %02X   %s%s\r\n"), iCode-1, Code[iCode-1], appSpc(Indent), Text );
		FString  Copy = Line;
		ANSICHAR Ansi[256];
		INT      Len  = Copy.Len();
		for( INT i=0; i<Len; i++ )
			Ansi[i] = (*Copy)[i]>0xff ? 0x7f : (ANSICHAR)(*Copy)[i];
		Ar->Serialize( Ansi, Len );
	}
}

/*-----------------------------------------------------------------------------
	UObject.
-----------------------------------------------------------------------------*/

// Decompiled (stock 0x10133370). It works only in licensee mode ([Core.System] LicenseeMode above 0, which the
// shipped game does not set) and not for transactions: a table of objects and the objects that watch their
// destruction goes into the file when it is saved, and is read back from a file that has the first licensee
// flag. The stock code makes the table empty every time, so what it writes and reads is an empty table.
void UObject::SerializeDestroyObservers( FArchive& Ar )
{
	if( GSys->LicenseeMode>0 && !Ar.IsTrans() )
	{
		TMap< UObject*, TArray<UObject*> >* GObjDestroyObservers = new TMap< UObject*, TArray<UObject*> >;
		check(GObjDestroyObservers != NULL);
		UBOOL bDo;
		if( Ar.IsLoading() )
		{
			GObjDestroyObservers->Empty();
			bDo = (Ar.LicenseeFlags() & 1)!=0;
		}
		else bDo = Ar.IsSaving();
		if( bDo )
			Ar << *GObjDestroyObservers;
		delete GObjDestroyObservers;
	}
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
// retail Object.uc. (With goto tracing on, each writes a trace line: see the tracer above.)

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
	if( GTraceGotos )
		appTracef( NAME_TR_Goto, this, TEXT("%*s (line %*d): GotoState %s --> %s, %s"), GTraceShowPadding, Stack.Node ? Stack.Node->GetPathName() : TEXT("NA"), GTraceShowPadding ? 5 : 0, Stack.LineNum, *OldState, *NewState, *L );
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
	if( GTraceGotos )
		appTracef( NAME_TR_Goto, this, TEXT("%*s (line %*d): GotoLabel %s, %s"), GTraceShowPadding, Stack.Node ? Stack.Node->GetPathName() : TEXT("NA"), GTraceShowPadding ? 5 : 0, Stack.LineNum, *N, (StateFrame && StateFrame->StateNode!=GetClass()) ? StateFrame->StateNode->GetName() : TEXT("None") );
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
