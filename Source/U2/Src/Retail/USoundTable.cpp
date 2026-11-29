/*=============================================================================
	USoundTable.cpp: the tables of voice sounds of the retail Unreal II,
	rewritten from the stock U2.dll (see U2.cpp).

	A sound table lists the sounds of a voice package by what they are for (a
	slot of Legend's SoundSlotInterf.ESoundTableSlot: STS_Acquire, STS_Attack
	...). A sound's slot is the group it is in: the package Voice has the sound
	Voice.Attack.Yell01 for the slot STS_Attack.
=============================================================================*/

#include "U2.h"
#include "UnLinker.h"		// (the package file's export table)

// The enum whose names (after their prefix) are the groups of a voice package.
static FString SoundTableSlotEnum( TEXT("Legend.ESoundTableSlot") );

/*-----------------------------------------------------------------------------
	USoundTable.
-----------------------------------------------------------------------------*/

//
// The slot of a group's name ("Attack" is STS_Attack). The first slot, STS_None, is no answer.
// Decompiled (0x10005ab0).
//
UBOOL USoundTable::StringToSlot( FString SlotString, BYTE& SlotEnum )
{
	guard(USoundTable::StringToSlot);

	static UEnum* Enum = Cast<UEnum>( StaticLoadObject( UEnum::StaticClass(), NULL, *SoundTableSlotEnum, NULL, LOAD_NoWarn|LOAD_Quiet, NULL ) );

	for( BYTE i=1; i<Enum->Names.Num(); i++ )
	{
		FString SlotName = *Enum->Names(i);
		SlotName = SlotName.Mid( SlotName.InStr( FString(TEXT("_")) ) + 1 );
		if( SlotName == SlotString )
		{
			SlotEnum = i;
			return 1;
		}
	}
	return 0;

	unguard;
}

//
// Takes the sound an export of the voice package's file names into the list, if it is one of the package's and
// in a group that is a slot. (An export's full name is "Class Package.Group.Name".)
// Decompiled (0x10005c50). The stock function returns 0 whatever it did, and its warning prints the sound's name
// where it says slot name.
//
UBOOL USoundTable::ParseSoundName( FString VoicePackage, FString ExportName )
{
	guard(USoundTable::ParseSoundName);

	FString PackageName, SlotName, SoundName, Right, Left;

	// Without the class.
	if( ExportName.Split( FString(TEXT(" ")), &Left, &Right ) )
		ExportName = Right;
	else
		ExportName = Left;

	if( ExportName.Split( FString(TEXT(".")), &PackageName, &Right ) && !(PackageName != VoicePackage) )
	{
		if( Right.Split( FString(TEXT(".")), &SlotName, &SoundName ) )
		{
			BYTE Slot;
			if( StringToSlot( SlotName, Slot ) )
				new(SoundList) FSoundInfoT( SoundName, Slot );
			else
				debugf( NAME_Warning, TEXT("Slot name '%s' is not a valid sound slot for voice package %s"), *SoundName, *VoicePackage );
		}
	}
	return 0;

	unguard;
}

//
// Fills the list with the sounds of a voice package: every export of the package's file is looked at.
// Decompiled (0x10005ed0).
//
void USoundTable::Initialize( FString VoicePackage )
{
	guard(USoundTable::Initialize);

	if( VoicePackage != TEXT("") )
	{
		try
		{ APP_THROWF_CATCHER
			BeginLoad();
			ULinkerLoad* Linker = GetPackageLinker( NULL, *VoicePackage, LOAD_NoFail, NULL, NULL );
			if( !Linker )
			{
				debugf( NAME_Warning, TEXT("SoundTable %s unable to load voice package: '%s'"), GetFullName(), *VoicePackage );
				EndLoad();
				return;
			}
			for( INT i=0; i<Linker->ExportMap.Num(); i++ )
				ParseSoundName( VoicePackage, Linker->GetExportFullName(i) );
			EndLoad();
		}
		catch( TCHAR* Error )
		{
			debugf( NAME_Warning, TEXT("(%s)SoundTable::Initialize -- Exception %s"), GetFullName(), Error );
			EndLoad();
		}
	}

	if( SoundList.Num() < 1 )
		debugf( NAME_Warning, TEXT("(%s)SoundTable::Initialize -- no sounds found"), GetFullName() );

	unguard;
}

// Decompiled (0x100060a0). (The script declares a result; the stock function gives none.)
void USoundTable::execInitialize( FFrame& Stack, RESULT_DECL )
{
	guard(USoundTable::execInitialize);

	P_GET_STR(VoicePackage);
	P_FINISH;

	Initialize( VoicePackage );

	unguard;
}

// Decompiled (0x100061c0).
void USoundTable::execStringToSlot( FFrame& Stack, RESULT_DECL )
{
	guard(USoundTable::execStringToSlot);

	P_GET_STR(SlotString);
	P_GET_BYTE_REF(SlotEnum);
	P_FINISH;

	UBOOL bResult = StringToSlot( SlotString, *SlotEnum );
	if( !bResult )
		debugf( NAME_Warning, TEXT("Slot name '%s' is not a valid sound slot for %s"), *SlotString, GetFullName() );

	*(DWORD*)Result = bResult;

	unguard;
}

IMPLEMENT_CLASS(USoundTable);

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
