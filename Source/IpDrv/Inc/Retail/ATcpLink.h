/*=============================================================================
	ATcpLink.h: the C++ part of the retail game's ATcpLink.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (IpDrv/Classes/TcpLink.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	ATcpLink();
	void PostScriptDestroyed();
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );	

	void CheckConnectionAttempt();
	void CheckConnectionQueue();
	void PollConnections();
	UBOOL FlushSendBuffer();
	void ShutdownConnection();
	XMP_VIRTUAL UBOOL ShouldTickInEntry() { return true; }
