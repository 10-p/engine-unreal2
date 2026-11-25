/*=============================================================================
	UnActor.cpp: Actor list functions.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Tim Sweeney
=============================================================================*/

#include "EnginePrivate.h"

/*-----------------------------------------------------------------------------
	UPlayer object implementation.
-----------------------------------------------------------------------------*/

UPlayer::UPlayer()
{}
void UPlayer::Serialize( FArchive& Ar )
{
	guard(UPlayer::Serialize);
	Super::Serialize( Ar );
	unguard;
}
void UPlayer::Destroy()
{
	guard(UPlayer::Destroy);
	if( GIsRunning && Actor )
	{
		ULevel* Level = Actor->GetLevel();
		Actor->Player = NULL;
#if U2_RETAIL	// (stock 0x103ed370: the player's pawn goes first)
		if( Actor->Pawn )
			Level->DestroyActor( Actor->Pawn, 1 );
#endif
		if( Actor->RendMap != REN_Prefab && Actor->RendMap != REN_PrefabCompiled )		// !!hack - I don't know why this crashes when it's a REN_Prefab
			Level->DestroyActor( Actor, 1 );
		Actor = NULL;
	}
	Super::Destroy();
	unguard;
}
UBOOL UPlayer::Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	guard(UPlayer::Exec);
	// (The retail game's order of who gets the command: stock UPlayer::Exec.)
	check(Actor);
	if( Actor->GetLevel()->Exec(Cmd,Ar) )
		return 1;
	if( Actor->Level && Actor->Level->Game && Actor->Level->Game->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
		return 1;
	if( Actor->myHUD && Actor->myHUD->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
		return 1;
	if( Actor->ExecManagers.Num() )
		for( INT i=0; i<Actor->ExecManagers.Num(); i++ )
			if( Actor->ExecManagers(i) && Actor->ExecManagers(i)->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
				return 1;
	if( Actor->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
		return 1;
	if( Actor->Pawn )
	{
		if( Actor->Pawn->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
			return 1;
		if( Actor->Pawn->Weapon && Actor->Pawn->Weapon->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
			return 1;
		for( AInventory* Inv=Actor->Pawn->Inventory; Inv; Inv=Inv->Inventory )
			if( Inv!=Actor->Pawn->Weapon && Inv->ScriptConsoleExec(Cmd,Ar,Actor->Pawn) )
				return 1;
	}
	return Actor->GetLevel()->Engine->Exec(Cmd,Ar)!=0;
	unguard;
}
IMPLEMENT_CLASS(UPlayer);

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

