/*
UnErrorChecking.cpp
Actor Error checking functions
	Copyright 2001 Epic Games, Inc. All Rights Reserved.

Revision history:
	* Created by Steven Polge
=============================================================================*/

#include "EnginePrivate.h"

void ALevelInfo::CheckForErrors()
{
	guard(ALevelInfo::CheckForErrors);

	if ( PathsRebuiltStamp < RequiredPathsRebuiltStamp )	// (stock 0x10385300)
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("Paths need to be rebuilt!") ) );
	//if ( !Screenshot )
	//	GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("No screenshot for this level!") ) );
	if ( Title.Len() == 0 && Level->bVerboseWarnings )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("No title for this level!") ) );
	unguard;
}

void AActor::CheckForErrors()
{
	guard(AActor::CheckForErrors);

	if ( bObsolete )
	{
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s is obsolete and must be removed!!!"), GetName() ) );
		return;
	}
	if ( GetClass()->GetDefaultActor()->bStatic && !bStatic )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s bStatic false, but is bStatic by default - map will fail in netplay"), GetName() ) );
	if ( GetClass()->GetDefaultActor()->bNoDelete && !bNoDelete )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s bNoDelete false, but is bNoDelete by default - map will fail in netplay"), GetName() ) );

	if ( Event != NAME_None && (!IsA(ATriggers::StaticClass()) || !((ATriggers*)this)->bTriggerNPCs) )	// (stock 0x10385500)
	{
		INT bSuccess = 0;

		// make sure actor with matching tag for all events
		for ( INT i=0; i<GetLevel()->Actors.Num(); i++)
		{
			AActor *A = GetLevel()->Actors(i); 
			if ( A && !A->bDeleteMe && (A->Tag == Event) )
			{
				bSuccess = 1;
				break;
			}
		}
		if ( !bSuccess )
			GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("No Actor with Tag corresponding to this Actor's Event"));
	}
	if ( AttachTag != NAME_None )
	{
		INT bSuccess = 0;

		// make sure actor with matching tag for all events
		for ( INT i=0; i<GetLevel()->Actors.Num(); i++)
		{
			AActor *A = GetLevel()->Actors(i); 
			if ( A && !A->bDeleteMe && (A->Tag == AttachTag) )
			{
				bSuccess = 1;
				break;
			}
		}
		if ( !bSuccess )
			GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("No Actor with Tag corresponding to this Actor's AttachTag"));
	}

	// check if placed in same location as another actor of same class
	if ( GetClass()->ClassFlags & CLASS_Placeable )
		for ( INT i=0; i<GetLevel()->Actors.Num(); i++)
		{
			AActor *A = GetLevel()->Actors(i); 
			if ( A && (A != this) && ((A->Location - Location).SizeSquared() < 1.f) && (A->GetClass() == GetClass()) && (A->Rotation == Rotation)
				&& (A->DrawType == DrawType) && (A->DrawScale3D == DrawScale3D) && ((DrawType != DT_StaticMesh) || (StaticMesh == A->StaticMesh)) )
				GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s in same location as %s"), GetName(), A->GetName() ) );
		}

	if ( !bStatic && (Mass == 0.f) )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s mass must be greater than zero!"), GetName() ) );

	// Check missing resources
	if( DrawType == DT_StaticMesh && !StaticMesh )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s : NULL static mesh reference (DT_StaticMesh)"), GetName() ) );
	if( DrawType == DT_Sprite && !Texture )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s : NULL texture reference (DT_Sprite)"), GetName() ) );
	if( DrawType == DT_Mesh && !Mesh )
		GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s : NULL mesh reference (DT_Mesh)"), GetName() ) );

	// Check for obsolete light effects.

	if(LightEffect == LE_WateryShimmer || LightEffect == LE_FireWaver || LightEffect == LE_TorchWaver || LightEffect == LE_CloudCast)
		GWarn->MapCheck_Add(MCTYPE_WARNING,this,*FString::Printf(TEXT("%s : Obsolete LightEffect"),GetName()));

	// (Legend) Names the old tools gave.
	if( !appStrnicmp( GetName(), TEXT("U2PATROLPOINT"), appStrlen(TEXT("U2PATROLPOINT")) ) )
		GWarn->MapCheck_Add( MCTYPE_ERROR, this, *FString::Printf(TEXT("%s : should be renamed (use fixnames command)"), GetName() ) );
	if( !appStrnicmp( GetName(), TEXT("U2HOLDSPOT"), appStrlen(TEXT("U2HOLDSPOT")) ) )
		GWarn->MapCheck_Add( MCTYPE_ERROR, this, *FString::Printf(TEXT("%s : should be renamed (use fixnames command)"), GetName() ) );

	// (The stock code has Karma's check inline: KCheckActor's one test.)
	if( Physics == PHYS_Karma && !KParams && !IsA(AKConstraint::StaticClass()) )
		GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("Actor using PHYS_Karma has no KParams.") );

	unguard;
}

void ANote::CheckForErrors()
{
	guard(ANote::CheckForErrors);

	GWarn->MapCheck_Add( MCTYPE_NOTE, this, *Text );

	AActor::CheckForErrors();

	unguard;
}

void ABrush::CheckForErrors()
{
	guard(ABrush::CheckForErrors);

	// NOTE : don't report NULL texture references on the builder brueh - it doesn't matter there
	// NOTE : don't check volume brushes since those are forced to have the NULL texture on all polys
	if( Brush
			&& this != GetLevel()->Brush()
			&& !IsVolumeBrush() )
	{
		// Check for missing textures
		for( INT x = 0 ; x < Brush->Polys->Element.Num() ; ++x )
		{
			FPoly* Poly = &(Brush->Polys->Element(x));
			if( !Poly->Material )
			{
				GWarn->MapCheck_Add( MCTYPE_WARNING, this, *FString::Printf(TEXT("%s : Brush has NULL material reference(s)"), GetName() ) );
				break;
			}
		}
	}

	AActor::CheckForErrors();

	unguard;
}

void ATerrainInfo::CheckForErrors()
{
	guard(ATerrainInfo::CheckForErrors);

	UBOOL HadAlphaTexture = 0;
	for(INT LayerIndex = 0;LayerIndex < ARRAY_COUNT(Layers);LayerIndex++)
	{
		if( HadAlphaTexture && Cast<UTexture>(Layers[LayerIndex].Texture) && !Cast<UTexture>(Layers[LayerIndex].Texture)->bAlphaTexture )
			GWarn->MapCheck_Add(
				MCTYPE_WARNING,
				this,
				*FString::Printf(
					TEXT("Terrain layer %d (%s) is not an alpha texture, but a layer below it is.  Alpha textures must be last in the layer list."),
					LayerIndex,
					Layers[LayerIndex].Texture->GetPathName()
					)
				);

		
		if(Layers[LayerIndex].Texture)
		{
			UTexture* Tex = Cast<UTexture>(Layers[LayerIndex].Texture);
			if( Tex && Tex->bAlphaTexture )
			HadAlphaTexture = 1;
		}

		if(Layers[LayerIndex].AlphaMap && Layers[LayerIndex].AlphaMap->Mips.Num() > 1)
			GWarn->MapCheck_Add(
				MCTYPE_WARNING,
				this,
				*FString::Printf(
					TEXT("Terrain alpha map %s has more than one mip level.  This will cause visual artifacts."),
					Layers[LayerIndex].AlphaMap->GetPathName()
					)
				);
	}

	unguard;
}

// (Stock 0x10385d70.)
void APawn::CheckForErrors()
{
	guard(APawn::CheckForErrors);
	AActor::CheckForErrors();
	unguard;
}

// (Stock 0x10385de0.)
void ANavigationPoint::CheckForErrors()
{
	guard(ANavigationPoint::CheckForErrors);

	AActor::CheckForErrors();

	if ( ExtraCost < 0 )
		GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("ExtraCost cannot be less than zero!") );

	unguard;
}

