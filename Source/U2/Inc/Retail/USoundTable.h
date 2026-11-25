/*=============================================================================
	USoundTable.h: the C++ part of the retail U2 package's SoundTable, included
	into the class by Retail/U2Classes.h.

	Written from the stock U2.dll, which exports these three.
=============================================================================*/

	void Initialize( FString VoicePackage );
	UBOOL StringToSlot( FString SlotString, BYTE& SlotEnum );
	UBOOL ParseSoundName( FString VoicePackage, FString ExportName );
