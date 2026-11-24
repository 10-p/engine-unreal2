//=============================================================================
// UI.cpp
// $Author: Aleiby $
// $Date: 3/19/02 1:32a $
// $Revision: 15 $
//=============================================================================

#include "UI.h"
#include "ImportUI.h"

// Register names.
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name) UI_API FName UI_##name;
#define AUTOGENERATE_FUNCTION(cls,idx,name) IMPLEMENT_FUNCTION(cls,idx,name)
#if U2_RETAIL
#include "Retail/UIClasses.h"
#else
#include "UIClasses.h"
#endif
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NAMES_ONLY

IMPLEMENT_PACKAGE_EX(UI)
{
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name) UI_##name = FName(TEXT(#name),FNAME_Intrinsic);
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
#if U2_RETAIL
	#include "Retail/UIClasses.h"
#else
	#include "UIClasses.h"
#endif
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
}


EXECFUNC(SendEvent)
{
	if( !GIsEditor )
	{
		NOTE(debugf(TEXT("Sending Event: %s"), FString(inArgs[1])));
		if(inArgCount<1){ GExecDisp->Printf( TEXT("Warning! SendEvent: No event specified.") ); return; }
		FString ObjStr = FString(TEXT("Root"));
		FString EventStr = FString(inArgs[1]);
		FString(inArgs[1]).Split( TEXT("."), &ObjStr, &EventStr );
		UComponent* C = GetEventScopeTable().FindRef(ObjStr);
		if(!C){ GExecDisp->Printf( TEXT("Warning! Send event failed.  '%s' is not a registered component."), *ObjStr ); return; }
		C->SendEvent( GetEvent(EventStr) );
	}
}

EXECFUNC(LoadUI)
{
	NOTE(debugf(TEXT("LoadUI: %s"), FString(inArgs[1])));
	if(inArgCount<1){ GExecDisp->Printf( TEXT("Warning! LoadUI: No filename specified.") ); return; }

	UUIConsole* C=GetGConsole();

	// Clean up old stuff.
	if( C )
	{
		if( C->Root )
		{
			C->Root->DeleteUObject();
			C->Root = NULL;

			GetEventScopeTable().Empty();
			GetObjMap().Empty();
			GetGMouse() = NULL;
		}

		C->Root = GetGConsole()->LoadComponent( FString(inArgs[1]), TEXT("Root") );
	}
}

void StaticInitComponent( UComponent* C, const TCHAR* Name, UBOOL bTransient )
{
	C->Name = (bTransient || GetGTransient())
		? FNameTable::GetInstance()->CreateTransientName(Name)
		: FNameTable::GetInstance()->CreateName(Name);
	C->InitDefaults();
	C->Constructed();
}

uiClass* StringFindClass( const TCHAR* ClassName, UBOOL bCritical )
{
	for(uiClass* C=uiClass::GetClassList();C;C=C->NextClass())
		if( appStricmp( ClassName, C->GetName() )==0 )
			return C;

	if( bCritical )
		appErrorf(TEXT("StringFindClass: Class '%s' not found!"),ClassName);

	return NULL;
}

UComponent* StringCreateComponent( const TCHAR* Class, const TCHAR* Name )
{
	NOTE(for(uiClass* C=uiClass::GetClassList();C;C=C->NextClass()) debugf(TEXT("%s"),C->GetName()));

	uiClass* C = StringFindClass(Class);
	if(C) return C->CreateInstance(Name);

	// try tacking a 'U' on the front.
	FString UName = FString(TEXT("U")) + FString(Class);
	C = StringFindClass(*UName);
	if(C) return C->CreateInstance(Name);

	return NULL;
}

uiName::uiName(FString _Name){ *this=FNameTable::GetInstance()->FindName(_Name); }
FString uiName::operator*(){ return FNameTable::GetInstance()->GetName(*this); }
uiName uiName::None(){ static uiName None=FNameTable::GetInstance()->CreateName(TEXT("None")); return None; }
uiName uiName::Parent(){ static uiName Parent=FNameTable::GetInstance()->CreateName(TEXT("Parent")); return Parent; }

FString GetPathString( uiPath Path )
{
	guard(GetPathString);
	FString PathString = Path.Num() ? *Path.Pop() : TEXT("(empty)");
	while(Path.Num())
	{
		PathString += TEXT(".");
		PathString += *Path.Pop();
	}
	return PathString;
	unguard;
}


//
// Additional uiEvent support.
//

TEventTable &GetuiEventTable(){ static TEventTable uiEventTable=TEventTable(); return uiEventTable; }
static uiEvent uiLastEvent=EVENT_None;

uiEvent GetEvent( FString EventName )
{
	guard(UI::GetEvent);
	NOTE(debugf(TEXT("UI::GetEvent( %s )"), *EventName ));

	uiEvent* Event = GetuiEventTable().Find( EventName );

	if( Event )
		return *Event;
	else
		{ GetuiEventTable().Set( EventName, ++uiLastEvent ); return uiLastEvent; }

	unguard;
}

FString LookupEventName( uiEvent Event )
{
	guard(UI::LookupEventName);
	NOTE(debugf(TEXT("UI::LookupEventName( %d )"), Event ));

	FString* S=GetuiEventTable().FindKey(Event);
	return S ? *S : FString(TEXT("<event not found>"));

	unguard;
}


//
// UIHelper natives.
//

// (XMP's UIHelper has six native functions here; the retail UIHelper is script only.)

IMPLEMENT_CLASS(UUIHelper);

// Other.
UI_API	INT					ImportIndentLevel=0;

//-----------------------------------------------------------------------------
// end of UI.cpp
//-----------------------------------------------------------------------------
