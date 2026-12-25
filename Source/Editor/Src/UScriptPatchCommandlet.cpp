/*=============================================================================
	UScriptPatchCommandlet.cpp: recompiles the classes of a script package
	whose text changed, in the loaded package, and saves it.

	ucc-bin Editor.ScriptPatch <Package> <classes folder> <output file>
	ucc-bin Editor.ScriptPatch <Package> -verify

	The package is loaded whole (its textures, sounds and every other object
	stay the shipped ones); each <Class>.uc of the folder replaces that class's
	script text and default properties (a file whose class the package has not
	adds the class), then the script compiler recompiles every class of the
	package, the changed ones from their new text, and their subclasses in
	other packages (MakeScriptsWith, UnScrCom.cpp: no editor engine, never
	bootstrapping, so no #exec runs), and the package is saved to the output
	file, its guid made from the shipped guid and its contents (the same
	patches make the same file). (A class left as loaded would keep byte code
	naming the changed classes' old fields.)

	-verify recompiles every class of the package from its own text and
	compares each function's, state's and class's byte code with the loaded
	one, object references by path name; it writes nothing.

	A property's flag bit 0x80000000 (CPF_RetailUnknown80000000: four static
	arrays across the retail packages, U2.DamageFilter.Filter among them) is
	in no script text, so the compiler cannot set it: the recompiled property
	takes it from the loaded one.

	A patch must leave every other package's byte code and properties as
	they were (only the package is saved): a change there stops the patch.
=============================================================================*/

#include "EditorPrivate.h"
#include "UnLinker.h"

/*-----------------------------------------------------------------------------
	The byte code of a struct, object references and names as text.
-----------------------------------------------------------------------------*/

class FArchiveScriptDump : public FArchive
{
public:
	TArray<BYTE> Bytes;
	FArchiveScriptDump()
	{
		ArIsSaving = 1;
	}
	void Serialize( void* V, INT Length )
	{
		INT Pos = Bytes.Add( Length );
		appMemcpy( &Bytes(Pos), V, Length );
	}
	FArchive& operator<<( class FName& N )
	{
		Text( *N );
		return *this;
	}
	FArchive& operator<<( class UObject*& Res )
	{
		Text( Res ? Res->GetPathName() : TEXT("None") );
		return *this;
	}
	INT Tell()
	{
		return Bytes.Num();
	}
	void Seek( INT InPos )
	{
		// (SerializeExpr reads ahead for the optional debug info and seeks back.)
		if( InPos < Bytes.Num() )
			Bytes.Remove( InPos, Bytes.Num()-InPos );
	}
private:
	void Text( const TCHAR* S )
	{
		BYTE Mark = 0xff;
		Serialize( &Mark, 1 );
		for( ; *S; S++ )
		{
			BYTE C = (BYTE)*S;
			Serialize( &C, 1 );
		}
		Serialize( &Mark, 1 );
	}
};

// A loaded package lets a foreach on a None object leave its loop: the loader moves the call's skip offset
// (UStruct::SerializeExpr, EX_Iterator). The same for code from the compiler, so that the two compare.
static void MoveIteratorSkips( UStruct* Struct )
{
	guard(MoveIteratorSkips);
	TArray<BYTE>& Script = Struct->Script;
	FArchiveScriptDump Scan;
	for( INT iCode=0; iCode<Script.Num(); )
	{
		const INT Start = iCode;
		Struct->SerializeExpr( iCode, Scan );
		if( Script(Start)!=EX_Iterator || (Script(Start+1)!=EX_Context && Script(Start+1)!=EX_ClassContext) )
			continue;
		const INT CallEnd = iCode - sizeof(_WORD);
		INT SkipCode = Start + 2;
		Struct->SerializeExpr( SkipCode, Scan ); // Object expression.
		_WORD Skip, EndCode;
		appMemcpy( &Skip, &Script(SkipCode), sizeof(Skip) );
		appMemcpy( &EndCode, &Script(CallEnd), sizeof(EndCode) );
		const INT SkipFrom  = SkipCode + sizeof(_WORD) + sizeof(BYTE);
		const INT LeaveLoop = EndCode + 1 - SkipFrom;
		if( SkipFrom+Skip==CallEnd && LeaveLoop>Skip && LeaveLoop<=MAXWORD )
		{
			Skip = LeaveLoop;
			appMemcpy( &Script(SkipCode), &Skip, sizeof(Skip) );
		}
	}
	unguard;
}

// Every struct of a package (classes, states, functions, structs), by path name: its byte code as dumped, with the
// function flags and parameter sizes of a function; and every property. Others: those of every other package instead.
static void DumpScripts( UObject* Package, TMap<FString,FString>& Out, UBOOL Others=0 )
{
	guard(DumpScripts);
	for( TObjectIterator<UStruct> It; It; ++It )
	{
		if( It->IsIn( Package )==Others )
			continue;
		const TArray<BYTE> Kept = It->Script;
		MoveIteratorSkips( *It );
		FArchiveScriptDump Ar;
		INT iCode = 0;
		while( iCode < It->Script.Num() )
			It->SerializeExpr( iCode, Ar );
		FString Line = FString::Printf( TEXT("%i bytes"), It->Script.Num() );
		UFunction* Function = Cast<UFunction>( *It );
		if( Function )
			Line += FString::Printf( TEXT(" flags %08x native %i parms %i/%i return %i"), Function->FunctionFlags, Function->iNative,
				Function->NumParms, Function->ParmsSize, Function->ReturnValueOffset );
		Line += TEXT(" ");
		for( INT i=0; i<Ar.Bytes.Num(); i++ )
			Line += FString::Printf( TEXT("%02x"), Ar.Bytes(i) );
		It->Script = Kept;
		Out.Set( It->GetPathName(), *Line );
	}
	// Every property: its flags, its object flags (public, final), where it is and what it holds.
	for( TObjectIterator<UProperty> It; It; ++It )
	{
		if( It->IsIn( Package )==Others )
			continue;
		FString Line = FString::Printf( TEXT("%s flags %08x object %08x offset %i dim %i size %i"), It->GetClass()->GetName(),
			It->PropertyFlags, It->GetFlags() & (RF_Public|RF_Final|RF_Native), It->Offset, It->ArrayDim, It->ElementSize );
		UObjectProperty* ObjProp = Cast<UObjectProperty>( *It );
		if( ObjProp )
			Line += FString::Printf( TEXT(" class %s"), ObjProp->PropertyClass ? ObjProp->PropertyClass->GetPathName() : TEXT("None") );
		UStructProperty* StructProp = Cast<UStructProperty>( *It );
		if( StructProp )
			Line += FString::Printf( TEXT(" struct %s"), StructProp->Struct ? StructProp->Struct->GetPathName() : TEXT("None") );
		UIntProperty* IntProp = Cast<UIntProperty>( *It );
		if( IntProp && (It->PropertyFlags & CPF_HasMinMax) )
			Line += FString::Printf( TEXT(" range %i %i %i"), IntProp->MinValue, IntProp->MaxValue, IntProp->Interval );
		UFloatProperty* FloatProp = Cast<UFloatProperty>( *It );
		if( FloatProp && (It->PropertyFlags & CPF_HasMinMax) )
			Line += FString::Printf( TEXT(" range %g %g %g"), FloatProp->MinValue, FloatProp->MaxValue, FloatProp->Interval );
		UByteProperty* ByteProp = Cast<UByteProperty>( *It );
		if( ByteProp )
			Line += FString::Printf( TEXT(" enum %s"), ByteProp->Enum ? ByteProp->Enum->GetPathName() : TEXT("None") );
		Out.Set( It->GetPathName(), *Line );
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	A class's text, split as the class factory splits a .uc (UnEdFact.cpp).
-----------------------------------------------------------------------------*/

static void SplitClassText( const TCHAR* Buffer, FString& ClassName, FString& BaseName, FString& Script, FString& Defaults )
{
	guard(SplitClassText);
	FStringOutputDevice ScriptText, DefaultPropText;
	FString StrLine;
	while( ParseLine( &Buffer, StrLine, 1 ) )
	{
		const TCHAR* Str = *StrLine, *Temp;
		if( ParseCommand( &Str, TEXT("cpptext") ) )
		{
			ScriptText.Logf( TEXT("// (cpptext)\r\n// (cpptext)\r\n") );
			ParseLine( &Buffer, StrLine, 1 );
			while( ParseLine( &Buffer, StrLine, 1 ) )
			{
				ScriptText.Logf( TEXT("// (cpptext)\r\n") );
				if( *(const TCHAR*)*StrLine=='}' )
					break;
			}
		}
		else if( ParseCommand( &Str, TEXT("defaultproperties") ) )
		{
			while( ParseLine( &Buffer, StrLine, 1 ) )
			{
				Str = *StrLine;
				ParseNext( &Str );
				if( *Str=='}' )
					break;
				DefaultPropText.Logf( TEXT("%s\r\n"), *StrLine );
			}
		}
		else
		{
			ScriptText.Logf( TEXT("%s\r\n"), *StrLine );
			INT Pos = StrLine.InStr( TEXT("//") );
			if( Pos>=0 )
				StrLine = StrLine.Left( Pos );
			Str = *StrLine;
			if( ClassName==TEXT("") && (Temp=appStrfind(Str,TEXT("class")))!=0 )
			{
				Temp += 6;
				ParseToken( Temp, ClassName, 0 );
			}
			if( BaseName==TEXT("") && (Temp=appStrfind(Str,TEXT("extends")))!=0 )
			{
				Temp += 7;
				ParseToken( Temp, BaseName, 0 );
				while( BaseName.Right(1)==TEXT(";") )
					BaseName = BaseName.LeftChop( 1 );
			}
		}
	}
	Script   = ScriptText;
	Defaults = DefaultPropText;
	unguard;
}

/*-----------------------------------------------------------------------------
	UScriptPatchCommandlet.
-----------------------------------------------------------------------------*/

class UScriptPatchCommandlet : public UCommandlet
{
	DECLARE_CLASS(UScriptPatchCommandlet,UCommandlet,CLASS_Transient,Editor);
	void StaticConstructor()
	{
		guard(UScriptPatchCommandlet::StaticConstructor);
		LogToStdout     = 0;
		IsClient        = 1;
		IsEditor        = 1;
		IsServer        = 1;
		LazyLoad        = 0;
		ShowErrorCount  = 1;
		unguard;
	}
	INT Main( const TCHAR* Parms )
	{
		guard(UScriptPatchCommandlet::Main);
		FString PackageName, Folder, OutFile;
		if( !ParseToken( Parms, PackageName, 0 ) )
			appErrorf( TEXT("Usage: ucc-bin Editor.ScriptPatch <Package> <classes folder> <output file> | <Package> -verify") );
		UBOOL Verify = ParseParam( appCmdLine(), TEXT("verify") );
		if( !Verify && (!ParseToken( Parms, Folder, 0 ) || !ParseToken( Parms, OutFile, 0 )) )
			appErrorf( TEXT("Usage: ucc-bin Editor.ScriptPatch <Package> <classes folder> <output file> | <Package> -verify") );

		// The script packages, whole, in the order ucc make builds them ([Editor.EditorEngine] EditPackages): what a
		// script names by object (a const Texture'JLSSGrey' of Legend's) resolves as it does in a make.
		TMultiMap<FString,FString>* EditorSection = GConfig->GetSectionPrivate( TEXT("Editor.EditorEngine"), 0, 1 );
		TArray<FString> EditPackages;
		if( EditorSection )
			EditorSection->MultiFind( FString(TEXT("EditPackages")), EditPackages );
		for( INT i=0; i<EditPackages.Num(); i++ )
		{
			UObject* EditPackage = LoadPackage( NULL, *EditPackages(i), LOAD_NoWarn );
			if( !EditPackage )
				continue;
			BeginLoad();
			ULinkerLoad* EditLinker = GetPackageLinker( EditPackage, NULL, LOAD_NoWarn, NULL, NULL );
			if( EditLinker )
				EditLinker->LoadAllObjects();
			EndLoad();
		}

		// The package, whole.
		UObject* Package = LoadPackage( NULL, *PackageName, LOAD_NoWarn );
		if( !Package )
			appErrorf( TEXT("Cannot load package %s"), *PackageName );
		BeginLoad();
		ULinkerLoad* Linker = GetPackageLinker( Package, NULL, LOAD_NoWarn, NULL, NULL );
		if( Linker )
			Linker->LoadAllObjects();
		EndLoad();

		TMap<FString,FString> Before;
		INT Changed = 0;
		if( Verify )
		{
			// Every class of the package from its own text.
			DumpScripts( Package, Before );
			for( TObjectIterator<UClass> It; It; ++It )
				if( It->IsIn( Package ) && It->ScriptText )
				{
					It->ClassFlags &= ~(CLASS_Parsed | CLASS_Compiled);
					Changed++;
				}
		}
		else
		{
			// The classes of the folder.
			TArray<FString> Files = GFileManager->FindFiles( *(Folder * TEXT("*.uc")), 1, 0 );
			for( INT i=0; i<Files.Num(); i++ )
			{
				FString Text;
				FString Path = Folder * Files(i);
				if( !appLoadFileToString( Text, *Path ) )
					appErrorf( TEXT("Cannot read %s"), *Path );
				FString ClassName, BaseName, Script, Defaults;
				SplitClassText( *Text, ClassName, BaseName, Script, Defaults );
				if( ClassName!=Files(i).LeftChop(3) )
					appErrorf( TEXT("%s declares class %s"), *Path, *ClassName );
				UClass* Class = FindObject<UClass>( Package, *ClassName );
				if( !Class )
				{
					// A new class: as ucc make imports one.
					UFactory* Factory = ConstructObject<UFactory>( UClassFactoryUC::StaticClass() );
					Class = ImportObject<UClass>( NULL, Package, FName(*ClassName), RF_Public|RF_Standalone, *Path, NULL, Factory, NULL, GWarn );
					if( !Class )
						appErrorf( TEXT("Cannot import new class %s"), *ClassName );
					GWarn->Logf( TEXT("New class %s"), *ClassName );
				}
				else
				{
					if( !Class->GetSuperClass() || BaseName!=Class->GetSuperClass()->GetName() )
						appErrorf( TEXT("%s: %s extends %s, the file %s"), *Path, *ClassName,
							Class->GetSuperClass() ? Class->GetSuperClass()->GetName() : TEXT("nothing"), *BaseName );
					if( Class->ScriptText && Class->ScriptText->Text==Script )
						continue;
					if( Class->ScriptText )
						Class->ScriptText->Text = Script;
					else
						Class->ScriptText = new( Class, TEXT("ScriptText"), RF_NotForClient|RF_NotForServer )UTextBuffer( *Script );
					GWarn->Logf( TEXT("Changed class %s"), *ClassName );
				}
				Class->DefaultPropText = Defaults;
				Class->ClassFlags &= ~(CLASS_Parsed | CLASS_Compiled);
				Changed++;
			}

			// Every other class of the package too: a class not recompiled keeps byte code that names the changed
			// classes' old fields, and the save would write those as objects the loaded package does not have.
			if( Changed )
				for( TObjectIterator<UClass> It; It; ++It )
					if( It->IsIn( Package ) && It->ScriptText )
						It->ClassFlags &= ~(CLASS_Parsed | CLASS_Compiled);
		}
		if( !Changed )
		{
			GWarn->Logf( TEXT("Nothing to compile") );
			return 0;
		}

		// The properties with the flag bit the text does not carry.
		TArray<UObject*> TopBitOuters;
		TArray<FName> TopBitNames;
		for( TObjectIterator<UProperty> It; It; ++It )
			if( It->PropertyFlags & CPF_RetailUnknown80000000 )
			{
				TopBitOuters.AddItem( It->GetOuter() );
				TopBitNames.AddItem( It->GetFName() );
			}

		// What the other packages hold: the compile also recompiles the changed classes' subclasses there, and only
		// this package is saved, so a patch must leave them as they are (a property added to a class with
		// subclasses in another package would move theirs).
		TMap<FString,FString> OthersBefore;
		if( !Verify )
			DumpScripts( Package, OthersBefore, 1 );

		// Compile.
		UTextBuffer* Results = new( GetTransientPackage(), TEXT("ScriptPatchResults") )UTextBuffer;
		UBOOL Success = MakeScriptsWith( NULL, Results, NULL, GWarn, 0, 0, 1, 1 );
		GWarn->Logf( TEXT("%s"), *Results->Text );
		if( !Success )
			appErrorf( TEXT("Script compile failed") );
		for( INT i=0; i<TopBitOuters.Num(); i++ )
		{
			UProperty* Property = FindObject<UProperty>( TopBitOuters(i), *TopBitNames(i) );
			if( Property && !(Property->PropertyFlags & CPF_RetailUnknown80000000) )
			{
				Property->PropertyFlags |= CPF_RetailUnknown80000000;
				GWarn->Logf( TEXT("Kept flag bit 0x80000000 of %s"), Property->GetPathName() );
			}
		}

		if( Verify )
		{
			// The byte code, compared.
			TMap<FString,FString> After;
			DumpScripts( Package, After );
			INT Same = 0, Differ = 0, Gone = 0, New = 0;
			for( TMap<FString,FString>::TIterator It(Before); It; ++It )
			{
				FString* A = After.Find( It.Key() );
				if( !A )
				{
					Gone++;
					GWarn->Logf( TEXT("GONE %s"), *It.Key() );
				}
				else if( *A==It.Value() )
					Same++;
				else
				{
					Differ++;
					GWarn->Logf( TEXT("DIFF %s\n  shipped  %s\n  compiled %s"), *It.Key(), *It.Value(), **A );
				}
			}
			for( TMap<FString,FString>::TIterator It(After); It; ++It )
				if( !Before.Find( It.Key() ) )
				{
					New++;
					GWarn->Logf( TEXT("NEW %s"), *It.Key() );
				}
			GWarn->Logf( TEXT("Verify %s: %i structs the same, %i differ, %i gone, %i new"), *PackageName, Same, Differ, Gone, New );
			return Differ || Gone || New;
		}

		// The other packages, unchanged.
		TMap<FString,FString> OthersAfter;
		DumpScripts( Package, OthersAfter, 1 );
		INT OthersChanged = 0;
		for( TMap<FString,FString>::TIterator It(OthersBefore); It; ++It )
		{
			FString* A = OthersAfter.Find( It.Key() );
			if( !A || *A!=It.Value() )
			{
				if( OthersChanged++ < 20 )
					GWarn->Logf( TEXT("Changed outside %s: %s"), *PackageName, *It.Key() );
			}
		}
		if( OthersChanged )
			appErrorf( TEXT("The patch changes %i structs of other packages, which are not saved"), OthersChanged );

		// Save. The save gives a package a new random guid; the patched package's is the MD5 of the shipped guid and
		// the saved file (its guid bytes zero), so the same patches of the same game make the same file.
		FGuid ShippedGuid = Linker ? Linker->Summary.Guid : FGuid(0,0,0,0);
		if( !SavePackage( Package, NULL, RF_Standalone, *OutFile, GWarn ) )
			appErrorf( TEXT("Cannot save %s"), *OutFile );
		TArray<BYTE> Saved;
		const INT GuidAt = 36; // (FPackageFileSummary: tag, version, flags, then the name, export and import tables' counts and offsets)
		if( !appLoadFileToArray( Saved, *OutFile ) || Saved.Num()<GuidAt+16 )
			appErrorf( TEXT("Cannot read back %s"), *OutFile );
		appMemzero( &Saved(GuidAt), 16 );
		FMD5Context Context;
		appMD5Init( &Context );
		appMD5Update( &Context, (BYTE*)&ShippedGuid, sizeof(ShippedGuid) );
		appMD5Update( &Context, &Saved(0), Saved.Num() );
		appMD5Final( &Saved(GuidAt), &Context );
		if( !appSaveArrayToFile( Saved, *OutFile ) )
			appErrorf( TEXT("Cannot write %s"), *OutFile );
		GWarn->Logf( TEXT("Saved %s"), *OutFile );
		return 0;
		unguard;
	}
};
IMPLEMENT_CLASS(UScriptPatchCommandlet)

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
