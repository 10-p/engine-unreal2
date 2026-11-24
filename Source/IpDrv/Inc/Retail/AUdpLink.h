/*=============================================================================
	AUdpLink.h: the C++ part of the retail game's AUdpLink.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (IpDrv/Classes/UdpLink.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	AUdpLink();
	void PostScriptDestroyed();
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );	
	FSocketData GetSocketData();
