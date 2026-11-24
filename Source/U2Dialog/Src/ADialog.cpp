/*=============================================================================
	ADialog.cpp: the base of the dialog classes, from the stock U2Dialog.dll.
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	ADialog.
-----------------------------------------------------------------------------*/

// Nothing to read at this level. (The stock function is a bare return.)
void ADialog::Import( SectionData Section )
{
}

// The node's name of "File.Node". A name without a dot is returned whole.
FString ADialog::GetUnScoped( FString ScopedName )
{
	guard(ADialogGetUnScoped);
	FString Scope, UnScoped;
	UnScoped = ScopedName;
	ScopedName.Split( TEXT("."), &Scope, &UnScoped );
	return UnScoped;
	unguard;
}

// The file's name of "File.Node". Empty for a name without a dot.
FString ADialog::GetScope( FString ScopedName )
{
	guard(ADialogGetScope);
	FString Scope, UnScoped;
	ScopedName.Split( TEXT("."), &Scope, &UnScoped );
	return Scope;
	unguard;
}

// static native function string GetOggFilename( string Filename );
// The path of a voice file: every dot of the name is a directory separator, and the extension is ".ogg".
void ADialog::execGetOggFilename( FFrame& Stack, RESULT_DECL )
{
	guard(ADialog::execGetOggFilename);
	P_GET_STR(Filename);
	P_FINISH;

	FString OggName;
	for( INT i=0; i<Filename.Len(); i++ )
	{
		if( Filename.Mid(i,1) != TEXT(".") )
			OggName += Filename.Mid(i,1);
		else
			OggName += TEXT("\\");
	}
	OggName += TEXT(".ogg");
	*(FString*)Result = OggName;
	unguard;
}
