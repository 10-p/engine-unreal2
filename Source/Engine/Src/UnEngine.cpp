/*=============================================================================
	UnEngine.cpp: Unreal engine main.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Tim Sweeney
=============================================================================*/

#include "EnginePrivate.h"
#if U2_RETAIL
#include "FLineManager.h"
#endif
#include "UnLinker.h"
#include "FTimerManager.h"
/*-----------------------------------------------------------------------------
	Object class implementation.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UEngine);
IMPLEMENT_CLASS(URenderDevice);

#if U2_RETAIL
// Stock 0x1063cce8: the statistics object, set by UEngine::Init (Retail/UnStats.h).
FStats* GRetailStats = NULL;
#endif

/*-----------------------------------------------------------------------------
	Engine init and exit.
-----------------------------------------------------------------------------*/

//
// Construct the engine.
//
UEngine::UEngine()
{
	guard(UEngine::UEngine);
	unguard;
}

//
// Init class.
//
void UEngine::StaticConstructor()
{
	guard(UEngine::StaticConstructor);

	new(GetClass(),TEXT("CacheSizeMegs"),      RF_Public)UIntProperty (CPP_PROPERTY(CacheSizeMegs      ), TEXT("Settings"), CPF_Config );
#if U2_RETAIL	// (stock 0x10383140)
	CurrentTickRate = 0.f;
#endif

	unguard;
}

// Register things.
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name) ENGINE_API FName ENGINE_##name;
#define AUTOGENERATE_FUNCTION(cls,idx,name) IMPLEMENT_FUNCTION(cls,idx,name)
#if U2_RETAIL
#include "Retail/EngineClasses.h"
#else
#include "EngineClasses.h"
#endif
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NAMES_ONLY

// Register natives.
#define NATIVES_ONLY
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name)
#define AUTOGENERATE_FUNCTION(cls,idx,name)
#if U2_RETAIL
#include "Retail/EngineClasses.h"
#else
#include "EngineClasses.h"
#endif
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NATIVES_ONLY
#undef NAMES_ONLY

//
// Init audio.
//
void UEngine::InitAudio()
{
	guard(UEngine::InitAudio);
	if
	(	UseSound
	&&	GIsClient
	&&	!ParseParam(appCmdLine(),TEXT("NOSOUND")) )
	{
		UClass* AudioClass = StaticLoadClass( UAudioSubsystem::StaticClass(), NULL, TEXT("ini:Engine.Engine.AudioDevice"), NULL, LOAD_NoFail, NULL );
		Audio = ConstructObject<UAudioSubsystem>( AudioClass );
		if( !Audio->Init() )
		{
#if U2_RETAIL	// (stock 0x10383950)
			debugf( NAME_Log, TEXT("Audio initialization failed.") );
#else
			debugf( NAME_Error, TEXT("Audio initialization failed.") );
#endif
			delete Audio;
			Audio = NULL;
		}
	}
	unguard;
}

//
// Initialize the engine.
//
void UEngine::Init()
{
	guard(UEngine::Init);

	// Add the intrinsic names.
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name) ENGINE_##name = FName(TEXT(#name),FNAME_Intrinsic);
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
#if U2_RETAIL
	#include "Retail/EngineClasses.h"
#else
	#include "EngineClasses.h"
#endif
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY

	// (The retail game's Init: stock 0x10384010.)
	debugf( TEXT("Verifying ALevelInfo class size") );	// (stock: GLog->Logf, the plain log name)
	check(sizeof(ALevelInfo)==ALevelInfo::StaticClass()->GetPropertiesSize());

	// Subsystems.
	FURL::StaticInit();
	GEngineMem.Init( 65536 );
	GCache.Init( 1024 * 1024 * CacheSizeMegs, 16384 );

	// Objects.
	Cylinder = new UPrimitive;

	// The engine's statistics (stock: also into the module's own pointer, 0x1063cce8).
	Stats = GRetailStats = new FStats;

	// Add to root.
	AddToRoot();

	// Golem.
	ULegendMesh::StaticInit();

	// Create GGlobalTempObjects
	GGlobalTempObjects = new UGlobalTempObjects;

	// Ensure all native classes are loaded.
	for( TObjectIterator<UClass> It ; It ; ++It )
		if( !It->GetLinker() )
			LoadObject<UClass>( It->GetOuter(), It->GetName(), NULL, LOAD_Quiet|LOAD_NoWarn, NULL );

	debugf( NAME_Init, TEXT("Unreal engine initialized") );
	unguard;
}

#if U2_RETAIL
//
// Before the engine is destroyed: the audio subsystem goes. (Stock 0x10383210.)
//
void UEngine::Exit()
{
	guard(UEngine::Exit);
	if( Audio )
	{
		delete Audio;
		Audio = NULL;
	}
	unguard;
}

//
// Exit the engine. (Stock 0x10383740.)
//
void UEngine::Destroy()
{
	guard(UEngine::Destroy);

	ULegendMesh::StaticShutdown( 0 );

	// Remove from root.
	RemoveFromRoot();

	FLineManager::FreeInstance();
	FTimerManager::FreeInstance();

	if( Stats )
		delete Stats;
	Stats	 = NULL;

	// Shut down all subsystems.
	Audio	 = NULL;
	Client	 = NULL;
	FURL::StaticExit();
	GEngineMem.Exit();
	GCache.Exit( 1 );

	Super::Destroy();
	unguard;
}
#else
//
// Exit the engine.
//
void UEngine::Destroy()
{
	guard(UEngine::Destroy);

	// Remove from root.
	RemoveFromRoot();

	// Shut down all subsystems.
	Audio	 = NULL;
	Client	 = NULL;
	FURL::StaticExit();
	GEngineMem.Exit();
	GCache.Exit( 1 );
	if(GStatGraph)
	{
		delete GStatGraph;
		GStatGraph = NULL;
	}
	
	if(GTempLineBatcher)
	{
		delete GTempLineBatcher;
		GTempLineBatcher = NULL;
	}

	FTimerManager::FreeInstance();

	Super::Destroy();
	unguard;
}
#endif

//
// Flush all caches.
//
void UEngine::Flush( UBOOL AllowPrecache )
{
	guard(UEngine::Flush);

	GCache.Flush();
	if( Client )
		Client->Flush( AllowPrecache );

	unguard;
}

//
// Update Gamma/Brightness/Contrast settings.
//
void UEngine::UpdateGamma()
{
	guard(UEngine::UpdateGamma);

	if( Client )
		Client->UpdateGamma();

	unguard;
}

//
// Restore Gamma/Brightness/Contrast settings.
//
void UEngine::RestoreGamma()
{
	guard(UEngine::RestoreGamma);

	if( Client )
		Client->RestoreGamma();

	unguard;
}

//
// Tick rate.
//
FLOAT UEngine::GetMaxTickRate()
{
	guard(UEngine::GetMaxTickRate);
	return ( GIsEditor ? 30 : 0);
	unguard;
}

//
// Progress indicator.
//
void UEngine::SetProgress( const TCHAR* Str1, const TCHAR* Str2, FLOAT Seconds )
{
	guard(UEngine::SetProgress);
	unguard;
}

//
// Serialize.
//
void UEngine::Serialize( FArchive& Ar )
{
	guard(UGameEngine::Serialize);

	Super::Serialize( Ar );
	Ar << Cylinder << Client << Audio << GRenDev;

	unguardobj;
}

/*-----------------------------------------------------------------------------
	Input.
-----------------------------------------------------------------------------*/

//
// This always going to be the last exec handler in the chain. It
// handles passing the command to all other global handlers.
//
UBOOL UEngine::Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	guard(UEngine::Exec);

	// See if any other subsystems claim the command.
	if( GSys    && GSys->Exec		(Cmd,Ar) ) return 1;
	if( UObject::StaticExec			(Cmd,Ar) ) return 1;
	if( GCache.Exec					(Cmd,Ar) ) return 1;
	if( GExec   && GExec->Exec      (Cmd,Ar) ) return 1;
	if( Client  && Client->Exec		(Cmd,Ar) ) return 1;
	if( Audio   && Audio->Exec		(Cmd,Ar) ) return 1;
#if !U2_RETAIL	// (stock 0x10384d10: no stat graph in retail)
	if( GStatGraph && GStatGraph->Exec(Cmd,Ar) ) return 1;
#endif
	if( GExecDisp )
	{
		GExecDisp->UserData = this;
		if( GExecDisp->Exec(Cmd,Ar) )
			return 1;
	}

	// Handle engine command line.
	if( ParseCommand(&Cmd,TEXT("FLUSH")) )
	{
		Flush(1);
		Ar.Log( TEXT("Flushed engine caches") );
		return 1;
	}
	else if( ParseCommand(&Cmd,TEXT("STAT")) )
	{
		// (The retail game's STAT commands: stock UEngine::Exec, 0x10384d10. The stock code keeps the net flag at 0x64
		// and the animation flag at 0x68, which the retail Engine.uc names the other way round: bShowAnimStats is the
		// net statistics' flag here and bShowNetStats the animation statistics'.)
		UBOOL& bNetFlag  = bShowAnimStats;
		UBOOL& bAnimFlag = bShowNetStats;
#if __EMSCRIPTEN__
		// (The web: any STAT display turns the statistics timers' clock reads on; STAT DEFAULT/RESET turns them off.)
		GStatClocks = 1;
#endif
		if( ParseCommand(&Cmd,TEXT("ANIM")) )
		{
			bAnimFlag = !bAnimFlag;
			return 1;
		}
		else if( ParseCommand(&Cmd,TEXT("DEFAULT")) || ParseCommand(&Cmd,TEXT("RESET")))
		{
#if __EMSCRIPTEN__
			GStatClocks			= 0;
#endif
			bAnimFlag			= 0;
			bShowRenderStats	= 0;
			bShowQuickStats		= 0;
			bShowHardwareStats	= 0;
			bShowMatineeStats	= 0;
			bShowGameStats		= 0;
			bAccumulateStats	= 0;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("FPS")))
		{
			bShowFrameRate = !bShowFrameRate;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("QUICK")))
		{
			bShowQuickStats = !bShowQuickStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("AUDIO")))
		{
			bShowAudioStats = !bShowAudioStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("LOCK")))
		{
			bStatLock = !bStatLock;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("RENDER")))
		{
			bShowRenderStats = !bShowRenderStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("HARDWARE")))
		{
			bShowHardwareStats = !bShowHardwareStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("GAME")))
		{
			bShowGameStats = !bShowGameStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("XBOXMEM")))
		{
			bShowXboxMemStats = !bShowXboxMemStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("MATINEE")))
		{
			bShowMatineeStats = !bShowMatineeStats;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("ACCUM")))
		{
			bAccumulateStats = !bAccumulateStats;
			if( bAccumulateStats )
			{
				bShowFrameRate		= 1;
				bShowRenderStats	= 1;
				bShowHardwareStats	= 1;
				bShowMatineeStats	= 1;
				bShowGameStats		= 1;
			}
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("NET")))
		{
			bNetFlag = !bNetFlag;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("ALL")))
		{
			UBOOL bAll = !bAnimFlag && !bShowFrameRate && !bShowRenderStats && !bShowHardwareStats && !bShowMatineeStats && !bShowGameStats;
			bShowGameStats		= bAll;
			bShowMatineeStats	= bAll;
			bShowHardwareStats	= bAll;
			bShowRenderStats	= bAll;
			bShowFrameRate		= bAll;
			bAnimFlag			= bAll;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("NONE")))
		{
			bAnimFlag			= 0;
			bShowFrameRate		= 0;
			bShowRenderStats	= 0;
			bShowQuickStats		= 0;
			bShowAudioStats		= 0;
			bShowHardwareStats	= 0;
			bShowMatineeStats	= 0;
			bShowGameStats		= 0;
			return 1;
		}
		else if(ParseCommand(&Cmd,TEXT("CLEAR")))
		{
			if( !bStatLock )
				Stats->ClearStats();
			Stats->ResetFrameTimeWindow();
			return 1;
		}
		return 0;
	}
	else if( ParseCommand(&Cmd,TEXT("CRACKURL")) )
	{
		FURL URL(NULL,Cmd,TRAVEL_Absolute);
		if( URL.Valid )
		{
			Ar.Logf( TEXT("     Protocol: %s"), *URL.Protocol );
			Ar.Logf( TEXT("         Host: %s"), *URL.Host );
			Ar.Logf( TEXT("         Port: %i"), URL.Port );
			Ar.Logf( TEXT("          Map: %s"), *URL.Map );
			Ar.Logf( TEXT("   NumOptions: %i"), URL.Op.Num() );
			for( INT i=0; i<URL.Op.Num(); i++ )
				Ar.Logf( TEXT("     Option %i: %s"), i, *URL.Op(i) );
			Ar.Logf( TEXT("       Portal: %s"), *URL.Portal );
			Ar.Logf( TEXT("       String: '%s'"), *URL.String() );
		}
		else Ar.Logf( TEXT("BAD URL") );
		return 1;
	}
#if 1 //NEW (mdf)	
	else if( ParseCommand(&Cmd,TEXT("GETCOMMANDLINE")) )
	{
		Ar.Logf( TEXT("%s"), appCmdLine() );
		return 1;
	}
#endif	
	else return 0;
	unguard;
}

//
// Key handler.
//
UBOOL UEngine::Key( UViewport* Viewport, EInputKey Key )
{
	guard(UEngine::Key);

	if( !GIsRunning )
		return false;

	return Viewport->Console && Viewport->Console->KeyType( Key );

	unguard;
}

//
// Input event handler.
//
UBOOL UEngine::InputEvent( UViewport* Viewport, EInputKey iKey, EInputAction State, FLOAT Delta )
{
	guard(UEngine::InputEvent);

	if( !GIsRunning )
		return false;

	// Process it.
	if( Viewport->Console && Viewport->Console->KeyEvent( iKey, State, Delta ) )
	{
		if( State == IST_Release )
			Viewport->Input->PreProcess( iKey, State, Delta );

		// Player console handled it.
		return 1;
	}
	else if
	(	Viewport->Input->PreProcess( iKey, State, Delta )
	&&	Viewport->Input->Process( Viewport->Console ? (FOutputDevice&)*Viewport->Console : *GLog, iKey, State, Delta ) )
	{
		// Input system handled it.
		return 1;
	}
	else
	{
		// Nobody handled it.
		return 0;
	}

	unguard;
}

INT UEngine::ChallengeResponse( INT Challenge )
{
	guard(UEngine::ChallengeResponse);
	return 0;
	unguard;
}

#if DEMOVERSION
INT UEngine::DummyFunctionToBreakCompatibility( INT i )
{
	return i++;
}
#endif

/*-----------------------------------------------------------------------------
	UServerCommandlet.
-----------------------------------------------------------------------------*/

void UServerCommandlet::StaticConstructor()
{
	guard(UServerCommandlet::StaticConstructor);

	LogToStdout = 1;
	IsClient    = 0;
	IsEditor    = 0;
	IsServer    = 1;
	LazyLoad    = 1;

	unguard;
}

INT UServerCommandlet::Main( const TCHAR* Parms )
{
	guard(UServerCommandlet::Main);

	// Language.
	TCHAR Temp[256];
	if( GConfig->GetString( TEXT("Engine.Engine"), TEXT("Language"), Temp, ARRAY_COUNT(Temp) ) )
	UObject::SetLanguage( Temp );

	// Create the editor class.
#if U2_RETAIL	// (stock 0x10383a70)
	UClass* EngineClass = UObject::StaticLoadClass( UEngine::StaticClass(), NULL, TEXT("ini:Engine.Engine.GameEngine"), NULL, LOAD_NoFail|LOAD_DisallowFiles, NULL );
#else
	UClass* EngineClass = UObject::StaticLoadClass( UEngine::StaticClass(), NULL, TEXT("ini:Engine.Engine.GameEngine"), NULL, LOAD_NoFail, NULL );
#endif
	UEngine* Engine = ConstructObject<UEngine>( EngineClass );
	Engine->Init();

	// Main loop.
	GIsRunning = 1;
	DOUBLE OldTime = appSeconds();
	DOUBLE SecondStartTime = OldTime;
	INT TickCount = 0;
	while( GIsRunning && !GIsRequestingExit )
	{
		// Update the world.
		guard(UpdateWorld);
		DOUBLE NewTime = appSeconds();
		Engine->Tick( NewTime - OldTime );
		OldTime = NewTime;
		TickCount++;
		if( OldTime > SecondStartTime + 1 )
		{
			Engine->CurrentTickRate = (FLOAT)TickCount / (OldTime - SecondStartTime);
			SecondStartTime = OldTime;
			TickCount = 0;
		}
		unguard;

		// Enforce optional maximum tick rate.
		guard(EnforceTickRate);
		FLOAT MaxTickRate = Engine->GetMaxTickRate();
		if( MaxTickRate>0.f )
		{
			FLOAT Delta = (1.f/MaxTickRate) - (appSeconds()-OldTime);
			appSleep( Max(0.f,Delta) );
		}
		unguard;
	}
	GIsRunning = 0;
	return 0;
	unguard;
}

IMPLEMENT_CLASS(UServerCommandlet)



/*-----------------------------------------------------------------------------
	UGlobalTempObjects.
-----------------------------------------------------------------------------*/

ENGINE_API UGlobalTempObjects* GGlobalTempObjects = NULL;
IMPLEMENT_CLASS(UGlobalTempObjects)

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

