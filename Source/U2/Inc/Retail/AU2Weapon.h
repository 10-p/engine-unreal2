/*=============================================================================
	AU2Weapon.h: the C++ part of the retail U2 package's U2Weapon, included
	into the class by Retail/U2Classes.h.

	Written from the stock U2.dll: the weapon's tick, which Legend moved from
	script to C++ ("way too slow"; U2Weapon.uc still has the script version in
	a comment), and the functions it is made of. The stock DLL exports them.
=============================================================================*/

	// AActor interface.
	void TickSpecial( FLOAT DeltaSeconds );

	// AU2Weapon interface.
	UBOOL IsFirstPerson();
	void HideFirstPersonEffects_and_UpdateEffectsFOV();
	void MoveDecos( FLOAT DeltaSeconds, UBOOL bFullUpdate );
	FString MeshGetNodeWeapon( UMesh* InMesh );
	void MoveWeapon();
