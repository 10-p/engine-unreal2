/*=============================================================================
	AInternetLink.h: the C++ part of the retail game's AInternetLink.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (IpDrv/Classes/InternetLink.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	AInternetLink();
	void Destroy();
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );	
	SOCKET& GetSocket() 
	{ 
		return *(SOCKET*)&Socket;
	}
	FResolveInfo*& GetResolveInfo()
	{
		return *(FResolveInfo**)&PrivateResolveInfo;
	}
