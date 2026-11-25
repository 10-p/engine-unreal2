/*=============================================================================
	UWeaponPanel.cpp: the weapon panel of the retail Unreal II's HUD, rewritten
	from the stock U2.dll (see U2.cpp). XMP's source has the same function.
=============================================================================*/

#include "U2.h"

////////////////
// Interfaces //
////////////////

// implements auto-hide feature
// Decompiled (0x10006390).
//------------------------------------------------------------------------------
void UWeaponPanel::Tick( float DeltaTime )
{
	guard(UWeaponPanel::Tick);
	NOTE(debugf(TEXT("(%s)UWeaponPanel::Tick( %f )"), GetFullName(), DeltaTime ));

	TimeShown += DeltaTime;

	if( bShown && TimeShown > TimeShownMax )
		eventHide();

	unguard;
}

IMPLEMENT_CLASS(UWeaponPanel);

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
