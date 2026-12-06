/*=============================================================================
	UnEdProps.cpp: importing an object's properties from text (default
	properties, T3D), for the editor and for the tools build's script compile.
	The editor engine is optional here: the tools build has none.
=============================================================================*/

#include "EditorPrivate.h"

/*-----------------------------------------------------------------------------
	Object property porting.
-----------------------------------------------------------------------------*/

struct FDefinedProperty
{
    UProperty *Property;
    INT Index;
    bool operator== ( const FDefinedProperty& Other ) const
    {
        return( (Property == Other.Property) && (Index == Other.Index) );
    }
};

//
// Import text properties.
//
EDITOR_API const TCHAR* ImportProperties
(
	UClass*				ObjectClass,
	BYTE*				Object,
	ULevel*				Level,
	const TCHAR*		Data,
	UObject*			InParent,
	FFeedbackContext*	Warn,
	INT					Depth
)
{
	guard(ImportProperties);
	check(ObjectClass!=NULL);
	check(Object!=NULL);

	TCHAR StrLine[4096];
	// If bootstrapping, check the class we're BEGIN OBJECTing has had its properties imported.
	if( (GEditor && GEditor->Bootstrapping) && Depth==0 )
	{
		const TCHAR* TempData = Data;
		while( ParseLine( &TempData, StrLine, ARRAY_COUNT(StrLine) ) )
		{
			const TCHAR* Str = StrLine;
			if( GetBEGIN(&Str,TEXT("Object")))
			{
				UClass* SubObjectClass;
				if(	ParseObject<UClass>(Str,TEXT("Class="),SubObjectClass,ANY_PACKAGE) )
				{
					if( (SubObjectClass->ClassFlags&CLASS_NeedsDefProps) )
						return NULL;
				}
			}
		}
	}

    TArray<FDefinedProperty> DefinedProperties;

	// Parse all objects stored in the actor.
	// Build list of all text properties.
	UBOOL ImportedBrush = 0;
	while( ParseLine( &Data, StrLine, ARRAY_COUNT(StrLine) ) )
	{
		const TCHAR* Str = StrLine;

		if( GetBEGIN(&Str,TEXT("Brush")) && ObjectClass->IsChildOf(ABrush::StaticClass()) )
		{
			// Parse brush on this line.
			guard(Brush);
			TCHAR BrushName[NAME_SIZE];
			if( Parse( Str, TEXT("Name="), BrushName, NAME_SIZE ) )
			{
				// If a brush with this name already exists in the
				// level, rename the existing one.  This is necessary
				// because we can't rename the brush we're importing without
				// losing our ability to associate it with the actor properties
				// that reference it.
				UModel* ExistingBrush = FindObject<UModel>( InParent, BrushName );
				if( ExistingBrush )
					ExistingBrush->Rename();

				// Create model.
				UModelFactory* ModelFactory = new UModelFactory;
				ModelFactory->FactoryCreateText( Level,UModel::StaticClass(), InParent, BrushName, 0, NULL, TEXT("t3d"), Data, Data+appStrlen(Data), GWarn );
				ImportedBrush = 1;
			}
			unguard;
		}
		else if( GetBEGIN(&Str,TEXT("StaticMesh")))
		{
			// Parse static mesh on this line.

			guard(StaticMesh);

			TCHAR	StaticMeshName[NAME_SIZE];

			if(Parse(Str,TEXT("Name="),StaticMeshName,NAME_SIZE))
			{
				// Rename any static meshes that have the desired name.

				UStaticMesh*	ExistingStaticMesh = FindObject<UStaticMesh>(InParent,StaticMeshName);

				if(ExistingStaticMesh)
					ExistingStaticMesh->Rename();

				// Parse the static mesh.

#if U2_EDITOR_EXPORT	// (the tools build has no static mesh factory: a level's text import stops in UnEdFact.cpp before this)
				appErrorf( TEXT("!!NOT PORTED: a static mesh in property text needs the whole Editor (UStaticMeshFactory)") );
#else
				UStaticMeshFactory*	StaticMeshFactory = new UStaticMeshFactory;

				StaticMeshFactory->FactoryCreateText(Level,UStaticMesh::StaticClass(),InParent,FName(StaticMeshName),0,NULL,TEXT("t3d"),Data,Data + appStrlen(Data),GWarn);

				delete StaticMeshFactory;
#endif
			}

			unguard;
		}
		else if( GetBEGIN(&Str,TEXT("Object")))
		{
			// Parse subobject default properties.
			// Note: default properties subobjects have compiled class as their Outer (used for localization).
			guard(SubObject);
			TCHAR	SubObjectName[NAME_SIZE];
			UClass*	SubObjectClass;
			UObject* SubObjectOuter = (GEditor && GEditor->Bootstrapping) ? ObjectClass : InParent;
			if(	ParseObject<UClass>(Str,TEXT("Class="),SubObjectClass,ANY_PACKAGE) )
			{
				if( !(SubObjectClass->ClassFlags & CLASS_Compiled) )
					GWarn->Logf( NAME_Error, TEXT("BEGIN OBJECT: Can't create subobject as Class %s hasn't been compiled yet."), SubObjectClass->GetName() );

				UObject* NewSubObject;
				if( Parse(Str,TEXT("Name="),SubObjectName,NAME_SIZE) )
				{
					UObject* OldObject;
					if( (OldObject = FindObject<UObject>(SubObjectOuter,SubObjectName)) != NULL )
					{
						if( (GEditor && GEditor->Bootstrapping) )
							GWarn->Logf( NAME_Error, TEXT("BEGIN OBJECT: name %s redefined."), SubObjectName );
						else
							OldObject->Rename();
					}
					NewSubObject = ConstructObject<UObject>( SubObjectClass, SubObjectOuter, SubObjectName, RF_Public|((SubObjectClass->ClassFlags&CLASS_Localized) ? RF_PerObjectLocalized : 0) );
				}
				else
					NewSubObject = ConstructObject<UObject>( SubObjectClass, SubObjectOuter, NAME_None, (SubObjectClass->ClassFlags&CLASS_Localized) ? RF_PerObjectLocalized : 0 );

				Data = ImportProperties( SubObjectClass, (BYTE*)NewSubObject, Level, Data, SubObjectOuter, Warn, Depth+1 );
			}

			unguard;
		}
		else if( GetEND(&Str,TEXT("Actor")) || GetEND(&Str,TEXT("DefaultProperties")) || (GetEND(&Str,TEXT("Object")) && Depth) )
		{
			// End of properties.
			break;
		}
		else
		{
			// Property.
			TCHAR Token[4096];
			while( *Str==' ' || *Str==9 )
				Str++;
			const TCHAR* Start=Str;
			while( *Str && *Str!='=' && *Str!='(' && *Str!='[' )
				Str++;
			if( *Str )
			{
				appStrncpy( Token, Start, Str-Start+1 );
				// strip trailing whitespace on token
				INT l = appStrlen(Token);
				while( l && (Token[l-1]==' ' || Token[l-1]==9) )
				{
					Token[l-1] = 0;
					--l;
				}
				INT Index=-1;
				if( *Str=='(' || *Str=='[' )
				{
					Str++;
					Index = appAtoi(Str);
					while( *Str && *Str!=')' && *Str!=']' )
						Str++;
					if( !*Str++ )
					{
						Warn->Logf( NAME_ExecWarning, TEXT("%s: Missing ')' in default properties subscript: %s"), ObjectClass->GetPathName(), StrLine );
						continue;
					}
				}
				// strip whitespace before =
				while( *Str==' ' || *Str == 9 )
					Str++;
				if( *Str++!='=' )
				{
					Warn->Logf( NAME_ExecWarning, TEXT("%s: Missing '=' in default properties assignment: %s"), ObjectClass->GetPathName(), StrLine );
					continue;
				}
				// strip whitespace after =
				while( *Str==' ' || *Str == 9 )
					Str++;

				UProperty* Property = FindField<UProperty>( ObjectClass, Token );
				if( !Property )
				{
					// Check for a delegate property
					FString DelegateName = FString::Printf(TEXT("__%s__Delegate"), Token );
					Property = FindField<UDelegateProperty>( ObjectClass, *DelegateName );
                    if( !Property )
					{
						Warn->Logf( NAME_Error, TEXT("%s: Unknown property in defaults: %s"), ObjectClass->GetPathName(), StrLine );
						continue;
					}
				}
				if( ( Index>=Property->ArrayDim && !Property->IsA(UArrayProperty::StaticClass()) ) )
				{
					Warn->Logf( NAME_Error, TEXT("%s: Out of bound array default property (%i/%i)"), ObjectClass->GetPathName(), Index, Property->ArrayDim );
					continue;
				}

				FDefinedProperty D;
				D.Property = Property;
				D.Index = Index;
				if( DefinedProperties.FindItemIndex( D ) != INDEX_NONE )
				{
					Warn->Logf( NAME_Error, TEXT("redundant data: %s"), StrLine );
					continue;
				}
				DefinedProperties.AddItem( D );

				if( appStricmp(Property->GetName(),TEXT("Name"))!=0 )
				{
					l = appStrlen(Str);
					while( l && (Str[l-1]==';' || Str[l-1]==' ' || Str[l-1]==9) )
					{
						*(TCHAR*)(&Str[l-1]) = 0;
						--l;
					}
					if( Property->IsA(UStrProperty::StaticClass()) && (!l || *Str != '"' || Str[l-1] != '"') )
						Warn->Logf( NAME_Error, TEXT("%s: Missing '\"' in string default properties : %s"), ObjectClass->GetPathName(), StrLine );

					if (Index > -1 && Property->IsA(UArrayProperty::StaticClass())) //set single dynamic array element
					{
						FArray* Array=(FArray*)(Object + Property->Offset);
						UArrayProperty* ArrayProp = (UArrayProperty*)Property;
						if (Index>=Array->Num())
							Array->AddZeroed(ArrayProp->Inner->ElementSize,Index-Array->Num()+1);
						ArrayProp->Inner->ImportText( Str, (BYTE*)Array->GetData() + Index * ArrayProp->Inner->ElementSize, PPF_Delimited | PPF_CheckReferences );
					}
					else
					if( Property->IsA(UDelegateProperty::StaticClass()) )
					{
						if (Index == -1) Index = 0;
						FString Temp;
						if( appStrchr(Str, '.')==NULL )
						{
							Temp = Depth ? InParent->GetName() : ObjectClass->GetName();
							Temp = Temp + TEXT(".") + Str;
						}
						else
							Temp = Str;
						FScriptDelegate* D = (FScriptDelegate*)(Object + Property->Offset + Index*Property->ElementSize);
						D->Object = NULL;
						D->FunctionName = NAME_None;
						Property->ImportText( *Temp, Object + Property->Offset + Index*Property->ElementSize, PPF_Delimited | PPF_CheckReferences  );
						if( !D->Object || D->FunctionName==NAME_None )
							Warn->Logf( NAME_Error, TEXT("%s: Delegate assignment failed: %s"), ObjectClass->GetPathName(), StrLine );
					}
					else
					{
						if (Index == -1) Index = 0;
						Property->ImportText( Str, Object + Property->Offset + Index*Property->ElementSize, PPF_Delimited | PPF_CheckReferences  );
					}
				}
			}
		}
	}

	// Prepare brush.
	if( ImportedBrush && ObjectClass->IsChildOf(ABrush::StaticClass()) )
	{
		guard(PrepBrush);
		check(GIsEditor);
		ABrush* Actor = (ABrush*)Object;
		if( Actor->bStatic )
		{
			// Prepare static brush.
			Actor->SetFlags       ( RF_NotForClient | RF_NotForServer );
			Actor->Brush->SetFlags( RF_NotForClient | RF_NotForServer );
		}
		else
		{
			// Prepare moving brush.
#if U2_EDITOR_EXPORT	// (the tools build has no CSG: a level's text import stops in UnEdFact.cpp before this)
			appErrorf( TEXT("!!NOT PORTED: a moving brush's properties need the whole Editor (csgPrepMovingBrush)") );
#else
			GEditor->csgPrepMovingBrush( Actor );
#endif
		}
		unguard;
	}
	return Data;
	unguard;
}


/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
