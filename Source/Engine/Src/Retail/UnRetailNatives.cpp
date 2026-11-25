/*=============================================================================
	UnRetailNatives.cpp: native classes and functions of the retail Engine.u
	that XMP's Engine did not have and whose stock homes are other parts'
	files (the HUD and InternetInfo natives sit in the stock UnScript.cpp and
	UnActor.cpp). The Epic particle emitters are in Src/Retail/UnEmitter*.cpp.

	The natives are registered by the class header (Inc/Retail/EngineClasses.h,
	AUTOGENERATE_FUNCTION, expanded in UnEngine.cpp); each body is written from
	the stock Engine.dll, its address in a comment.
=============================================================================*/

#include "EnginePrivate.h"

/*-----------------------------------------------------------------------------
	AInternetInfo (stock UnActor.cpp).
-----------------------------------------------------------------------------*/

// (stock 0x1036b200: up to sixteen addresses, until the first empty one)
void AInternetInfo::execGetBeaconAddressList( FFrame& Stack, RESULT_DECL )
{
	guard(AInternetInfo::execGetBeaconAddressList);
	P_FINISH;

	TArray<FString> List;
	for( INT i=0; i<16; i++ )
	{
		FString Address = eventGetBeaconAddress(i);
		if( Address != TEXT("") )
			new(List)FString(Address);
		else
			break;
	}
	*(TArray<FString>*)Result = List;

	unguardexec;
}

// (stock 0x1036b390)
void AInternetInfo::execGetBeaconTextList( FFrame& Stack, RESULT_DECL )
{
	guard(AInternetInfo::execGetBeaconTextList);
	P_FINISH;

	TArray<FString> List;
	for( INT i=0; i<16; i++ )
	{
		FString Text = eventGetBeaconText(i);
		if( Text != TEXT("") )
			new(List)FString(Text);
		else
			break;
	}
	*(TArray<FString>*)Result = List;

	unguardexec;
}

/*-----------------------------------------------------------------------------
	AHUD (stock UnScript.cpp).
-----------------------------------------------------------------------------*/

// (A native class of the retail Engine.u; XMP's HUD was a script class.)
IMPLEMENT_CLASS(AHUD);

// (stock 0x10429460: UT2003's text; no guard in the stock code)
void AHUD::execDraw3DLine( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AHUD::execDraw3DLine);

	P_GET_VECTOR(Start);
	P_GET_VECTOR(End);
	P_GET_STRUCT(FColor,LineColor);
	P_FINISH;

	if ( PlayerOwner && PlayerOwner->Player )
	{
		UViewport *V = Cast<UViewport>(PlayerOwner->Player);
		if ( V )
		{
			FLineBatcher LineBatcher(V->RI);
			LineBatcher.DrawLine(Start,End,LineColor);
		}
	}

	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	The Epic particle emitters (stock UnParticleEmitter.cpp and its siblings):
	their classes, UParticleEmitter::execSpawnParticle and all their functions
	are in Src/Retail/UnEmitter*.cpp.
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	The end.
-----------------------------------------------------------------------------*/
