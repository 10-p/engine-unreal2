/*=============================================================================
	ADialogEngine.cpp: the level's dialog engine, from the stock U2Dialog.dll:
	every dialog tree and every dialog controller of the level, and the
	lookups by name the rest of the package and the script use.
	(Reading the dialog files is in ImportDialog.cpp.)
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	Lookups.
-----------------------------------------------------------------------------*/

// The dialog engine of the level Helper is in: the one its game info made. The game must be a DialogGameInfo.
ADialogEngine* ADialogEngine::GetInstance( AActor* Helper )
{
	guard(ADialogEngine::GetInstance);
	check(Helper);
	check(Helper->GetLevel());
	check(Helper->GetLevel()->GetLevelInfo());
	check(Cast<ADialogGameInfo>(Helper->GetLevel()->GetLevelInfo()->Game));
	return Cast<ADialogGameInfo>(Helper->GetLevel()->GetLevelInfo()->Game)->GetDialogEngine();
	unguard;
}

// The node of that name, in whichever tree has it.
ADialogNode* ADialogEngine::GetNode( AActor* Helper, FName Which )
{
	guard(ADialogEngine::GetNode);
	ADialogNode* Node = NULL;
	ADialogEngine* DE = GetInstance( Helper );
	if( DE )
	{
		for( INT i=0; i<DE->Trees.Num(); i++ )
		{
			if( DE->Trees(i) )
			{
				Node = DE->Trees(i)->GetNode( Which );
				if( Node )
					break;
			}
		}
	}
	return Node;
	unguard;
}

// The actor that speaks as Who.
AActor* ADialogEngine::NameToActor( AActor* Helper, FName Who )
{
	guard(ADialogEngine::NameToActor);
	ADialogEngine* DE = GetInstance( Helper );
	if( DE )
		for( INT i=0; i<DE->DControllers.Num(); i++ )
			if( Who == FName( *DE->DControllers(i)->DCSpeaker, FNAME_Find ) )
				return DE->DControllers(i)->Actor;
	return NULL;
	unguard;
}

AActor* ADialogEngine::StringToActor( AActor* Helper, FString Who )
{
	guard(ADialogEngine::StringToActor);
	ADialogEngine* DE = GetInstance( Helper );
	if( DE )
		for( INT i=0; i<DE->DControllers.Num(); i++ )
			if( DE->DControllers(i)->DCSpeaker == Who )
				return DE->DControllers(i)->Actor;
	return NULL;
	unguard;
}

// The controller of the speaker Who. (The guard's name is the stock one.)
ADialogController* ADialogEngine::NameToDC( AActor* Helper, FName Who )
{
	guard(ADialogEngine::NameToADC);
	ADialogEngine* DE = GetInstance( Helper );
	if( DE )
		for( INT i=0; i<DE->DControllers.Num(); i++ )
			if( Who == FName( *DE->DControllers(i)->DCSpeaker, FNAME_Find ) )
				return DE->DControllers(i);
	return NULL;
	unguard;
}

// (The stock function does not test the engine here as the three above do.)
ADialogController* ADialogEngine::StringToDC( AActor* Helper, FString Who )
{
	guard(ADialogEngine::StringToDC);
	ADialogEngine* DE = GetInstance( Helper );
	for( INT i=0; i<DE->DControllers.Num(); i++ )
		if( DE->DControllers(i)->DCSpeaker == Who )
			return DE->DControllers(i);
	return NULL;
	unguard;
}

// The tree of that topic: the last one, when several have it.
ADialogTree* ADialogEngine::GetDialogByTopic( FName Topic )
{
	guard(ADialogEngine::GetDialogByTopic);
	ADialogTree* Tree = NULL;
	if( Topic != NAME_None )
	{
		for( INT i=0; i<Trees.Num(); i++ )
			if( Trees(i)->Topic == Topic )
				Tree = Trees(i);
	}
	else
		debugf( NAME_Warning, TEXT("(ADialogEngine::GetDialogByTopic) Bad Topic (%s)"), *Topic );
	if( !Tree )
		debugf( NAME_Warning, TEXT("(ADialogEngine::GetDialogByTopic) Unable to find any dialog about %s"), *Topic );
	return Tree;
	unguard;
}

// The trees all of the participants speak in, added to FoundTrees; the trees for special events (the abort and
// resume dialogs) are left out. Returns whether FoundTrees has any.
INT ADialogEngine::GetDialogByParticipants( TArray<ADialogController*> Participants, TArray<ADialogTree*>& FoundTrees )
{
	guard(ADialogEngine::GetDialogByParticipants);
	// The stock code prints the speaker name of the missing controller here, which reads through a null
	// pointer; the name is left empty instead.
	for( INT i=0; i<Participants.Num(); i++ )
		if( !Participants(i) )
			debugf( NAME_Warning, TEXT("(ADialogEngine::GetDialogByParticipants) Bad Speaker string '%s'"), TEXT("") );

	for( INT i=0; i<Trees.Num(); i++ )
	{
		if( !Trees(i)->bSpecialEventTree )
		{
			bool bAllSpeak = true;
			for( INT j=0; j<Participants.Num(); j++ )
				if( !Trees(i)->HasSpeaker( Participants(j)->DCSpeaker ) )
					bAllSpeak = false;
			if( bAllSpeak )
				FoundTrees.AddUniqueItem( Trees(i) );
		}
	}
	return FoundTrees.Num() > 0;
	unguard;
}

/*-----------------------------------------------------------------------------
	Trees.
-----------------------------------------------------------------------------*/

// Makes the tree of a root node and adds it to the engine's.
void ADialogEngine::AddDialogTree( FString TreeName, ADialogNode* RootNode, bool bSpecialEvent )
{
	guard(ADialogEngine::AddDialogTree);
	if( RootNode )
	{
		ADialogTree* NewTree = CastChecked<ADialogTree>( GetLevel()->SpawnActor( ADialogTree::StaticClass(), NAME_None, FVector(0,0,0), FRotator(0,0,0) ) );
		NewTree->Init( TreeName, RootNode );
		NewTree->bSpecialEventTree = bSpecialEvent;
		Trees.AddUniqueItem( NewTree );
	}
	unguard;
}

// The subtitle font: the loaded one of that name, or loaded now. An error when there is none.
UFont* ADialogEngine::LoadSubtitleFont( FString FontStr )
{
	guard(ADialogEngine::LoadSubtitleFont);
	UFont* Font = Cast<UFont>( UObject::StaticFindObject( UFont::StaticClass(), NULL, *FontStr, 0 ) );
	if( !Font )
		Font = CastChecked<UFont>( UObject::StaticLoadObject( UFont::StaticClass(), NULL, *FontStr, NULL, LOAD_NoWarn, NULL ) );
	return Font;
	unguard;
}

/*-----------------------------------------------------------------------------
	Script interface.
-----------------------------------------------------------------------------*/

// native function LoadDialogFiles( string Directory, optional string File );
void ADialogEngine::execLoadDialogFiles( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execLoadDialogFiles);
	P_GET_STR(Directory);
	P_GET_STR_OPTX(File,TEXT(""));
	P_FINISH;
	LoadDialogFiles( Directory, File );
	unguard;
}

// native function FindDialogFiles( string Directory, out array<string>Files );
void ADialogEngine::execFindDialogFiles( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execFindDialogFiles);
	P_GET_STR(Directory);
	P_GET_TARRAY_REF(Files,FString);
	P_FINISH;
	FindDialogFiles( Directory, *Files );
	unguard;
}

// native function bool GetDialogByParticipants( array<DialogController> Participants, array<DialogTree> FoundTrees );
// (The stock code takes both arrays by reference: the script gets the trees found although it does not say "out".)
void ADialogEngine::execGetDialogByParticipants( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execGetDialogByParticipants);
	P_GET_TARRAY_REF(Participants,ADialogController*);
	P_GET_TARRAY_REF(FoundTrees,ADialogTree*);
	P_FINISH;
	*(UBOOL*)Result = GetDialogByParticipants( *Participants, *FoundTrees );
	unguard;
}

// native function DialogTree GetDialogByTopic( name Topic );
void ADialogEngine::execGetDialogByTopic( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execGetDialogByTopic);
	P_GET_NAME(Topic);
	P_FINISH;
	*(ADialogTree**)Result = GetDialogByTopic( Topic );
	unguard;
}

// native function font LoadSubtitleFont( string FontStr );
void ADialogEngine::execLoadSubtitleFont( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execLoadSubtitleFont);
	P_GET_STR(FontStr);
	P_FINISH;
	*(UFont**)Result = LoadSubtitleFont( FontStr );
	unguard;
}

// static native function DialogNode GetNode( actor Helper, name Which );
void ADialogEngine::execGetNode( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execGetNode);
	P_GET_OBJECT(AActor,Helper);
	P_GET_NAME(Which);
	P_FINISH;
	*(ADialogNode**)Result = GetNode( Helper, Which );
	unguard;
}

// static native function Actor NameToActor( actor Helper, name Who );
void ADialogEngine::execNameToActor( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execNameToActor);
	P_GET_OBJECT(AActor,Helper);
	P_GET_NAME(Who);
	P_FINISH;
	*(AActor**)Result = NameToActor( Helper, Who );
	unguard;
}

// static native function Actor StringToActor( actor Helper, string Who );
void ADialogEngine::execStringToActor( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execStringToActor);
	P_GET_OBJECT(AActor,Helper);
	P_GET_STR(Who);
	P_FINISH;
	*(AActor**)Result = StringToActor( Helper, Who );
	unguard;
}

// static native function DialogController NameToDC( actor Helper, name Who );
void ADialogEngine::execNameToDC( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execNameToADC);
	P_GET_OBJECT(AActor,Helper);
	P_GET_NAME(Who);
	P_FINISH;
	*(ADialogController**)Result = NameToDC( Helper, Who );
	unguard;
}

// static native function DialogController StringToDC( actor Helper, string Who );
void ADialogEngine::execStringToDC( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogEngine::execStringToDC);
	P_GET_OBJECT(AActor,Helper);
	P_GET_STR(Who);
	P_FINISH;
	*(ADialogController**)Result = StringToDC( Helper, Who );
	unguard;
}
