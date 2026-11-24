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
