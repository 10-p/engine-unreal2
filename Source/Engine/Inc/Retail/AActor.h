/*=============================================================================
	Retail/AActor.h: the C++ part of the retail Unreal II's AActor.
	The retail header (Retail/EngineClasses.h, written by the retail game's own
	exporter) includes this file in place of ../AActor.h, XMP's.

	The virtual functions are the retail Engine.dll's, in its table's order and
	with its signatures: slot by slot from the exported names (see
	tools/msvcabi/vtables.py; the order among functions with identical code,
	which the linker folds into one, follows XMP's). build.py --vtables checks
	the result against the DLL. The other declarations are XMP's, for the code
	of this tree; a function that is virtual in XMP and has no slot in the retail
	table is declared plainly here and marked.
=============================================================================*/

	// Constructors.
	AActor() {}
	void Destroy();

	// UObject interface.
	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// slot 28
	void ProcessEvent( UFunction* Function, void* Parms, void* Result=NULL );
	void ProcessState( FLOAT DeltaSeconds );
	UBOOL ProcessRemoteFunction( UFunction* Function, void* Parms, FFrame* Stack );
	void ProcessDemoRecFunction( UFunction* Function, void* Parms, FFrame* Stack );
	void Serialize( FArchive& Ar );
	void InitExecution();
	void PostEditChange();
	void PreEditUndo();			// (virtual in XMP; no slot in retail)
	void PostEditUndo();		// (virtual in XMP; no slot in retail)
	virtual void DeleteUObject();	// (retail only: the stock AActor has its own)
	void PostLoad();
	void InitActorKarma(); //NEW (mdf)
	void NetDirty(UProperty* property); 

	// AActor interface.
	class ULevel* GetLevel() const;
	APawn* GetPlayerPawn() const;		// (virtual in XMP; no slot in retail: stock 0x1031a060, UnActor.cpp)
	virtual UBOOL IsPlayer() const {return false;}																// 29
	UBOOL IsOwnedBy( const AActor *TestOwner ) const;
	UBOOL IsBlockedBy( const AActor* Other ) const;
	UBOOL IsInZone( const AZoneInfo* Other ) const;
	UBOOL IsBasedOn( const AActor *Other ) const;
	UBOOL IsJoinedTo( const AActor *Other) const;
	
	// Editor specific
	UBOOL IsHiddenEd() { return (bHiddenEd || bHiddenEdGroup); }
	
	virtual FLOAT GetNetPriority( AActor* Sent, FLOAT Time, FLOAT Lag );											// 30
	virtual FLOAT WorldLightRadius() const {return 25.f * (LightRadius+1.0f);}									// 31
	virtual FPlane Light( FSceneNode* SceneNode, struct FTransSample& Sample, DWORD Flags );						// 32 (retail only)
	virtual void ManualTick( FLOAT DeltaSeconds ) {}															// 33 (retail only)
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );												// 34
	virtual void PostEditMove() {}																				// 35
	virtual void PostEditLoad() {}																				// 36
	virtual void PreRaytrace() {}																				// 37
	virtual void PostRaytrace() {}																				// 38
	virtual void Spawned() {}																					// 39
	virtual bool GoodFName( FName Name );																		// 40 (retail only)
	virtual void PreVarReceive( FName VarName );																// 41 (retail only)
	virtual void PostVarReceive( FName VarName );																// 42 (retail only)
	void PreNetReceive();			// (virtual in XMP; no slot in retail)
	void PostNetReceive();			// (virtual in XMP; no slot in retail)
	virtual void PostNetReceiveLocation();																		// 43
	virtual UMaterial* GetSkin( INT Index );																	// 44
	virtual INT GetAnimCount();																					// 45 (retail only)
	UBOOL ShouldTickInEntry() { return false; }		// (virtual in XMP; no slot in retail)

	// Rendering info.

	virtual FCoords ToLocal() const																			// 46
	{
		return GMath.UnitCoords / Rotation / Location;
	}
	virtual FCoords ToWorld() const																			// 47
	{
		return GMath.UnitCoords * Location * Rotation;
	}
	virtual FMatrix LocalToWorld() const																	// 48
	{
#if 0
		FTranslationMatrix LToW( -PrePivot );
		FScaleMatrix TempScale( DrawScale3D * DrawScale );
		FRotationMatrix TempRot( Rotation );
		FTranslationMatrix TempTrans( Location );
		LToW *= TempScale;
		LToW *= TempRot;
		LToW *= TempTrans;
		return LToW;
#else
		FMatrix Result;

		FLOAT	SR	= GMath.SinTab(Rotation.Roll),
				SP	= GMath.SinTab(Rotation.Pitch),
				SY	= GMath.SinTab(Rotation.Yaw),
				CR	= GMath.CosTab(Rotation.Roll),
				CP	= GMath.CosTab(Rotation.Pitch),
				CY	= GMath.CosTab(Rotation.Yaw);
		
		FLOAT	LX	= Location.X,
				LY	= Location.Y,
				LZ	= Location.Z,
				PX	= PrePivot.X,
				PY	= PrePivot.Y,
				PZ	= PrePivot.Z;
				
		FLOAT	DX	= DrawScale3D.X * DrawScale,
				DY	= DrawScale3D.Y * DrawScale,
				DZ	= DrawScale3D.Z * DrawScale;
				
		Result.M[0][0] = CP * CY * DX;
		Result.M[0][1] = CP * DX * SY;
		Result.M[0][2] = DX * SP;
		Result.M[0][3] = 0.f;

		Result.M[1][0] = DY * ( CY * SP * SR - CR * SY );
		Result.M[1][1] = DY * ( CR * CY + SP * SR * SY );
		Result.M[1][2] = -CP * DY * SR;
		Result.M[1][3] = 0.f;

		Result.M[2][0] = -DZ * ( CR * CY * SP + SR * SY );
		Result.M[2][1] =  DZ * ( CY * SR - CR * SP * SY );
		Result.M[2][2] = CP * CR * DZ;
		Result.M[2][3] = 0.f;

		Result.M[3][0] = LX - CP * CY * DX * PX + CR * CY * DZ * PZ * SP - CY * DY * PY * SP * SR + CR * DY * PY * SY + DZ * PZ * SR * SY;
		Result.M[3][1] = LY - (CR * CY * DY * PY + CY * DZ * PZ * SR + CP * DX * PX * SY - CR * DZ * PZ * SP * SY + DY * PY * SP * SR * SY);
		Result.M[3][2] = LZ - (CP * CR * DZ * PZ + DX * PX * SP - CP * DY * PY * SR);
		Result.M[3][3] = 1.f;

		return Result;
#endif
	}
	virtual FMatrix WorldToLocal() const																	// 49
	{
		return	FTranslationMatrix(-Location) *
				FInverseRotationMatrix(Rotation) *
				FScaleMatrix(FVector( 1.f / DrawScale3D.X, 1.f / DrawScale3D.Y, 1.f / DrawScale3D.Z) / DrawScale) *
				FTranslationMatrix(PrePivot);
	}
	class FDynamicActor* GetActorRenderData();
	class FDynamicLight* GetLightRenderData();
	void ClearRenderData();
	void UpdateRenderData();

	virtual void Render( FDynamicActor* Owner, FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI ){}	// 50

	FLOAT LifeFraction()
	{
		return Clamp( 1.f - LifeSpan / GetClass()->GetDefaultActor()->LifeSpan, 0.f, 1.f );
	}
	FVector GetCylinderExtent() const {return FVector(CollisionRadius,CollisionRadius,CollisionHeight);}
	FBox GetCollisionBoundingBox();
	// (exported by the stock Engine.dll; UI.dll's CutsceneTimedEvent calls it)
	void PlaySound( class USound* Sound, ESoundSlot Slot, FLOAT Volume, UBOOL bNoOverride, FLOAT Radius, FLOAT Pitch, UBOOL Attenuate, UBOOL RetailUnknown8 );
	// (exported by the stock Engine.dll; U2.dll's weapon and impact handler call them)
	void physicsMounting();											// moves the actor to its mount (MountParentActor, MountParentNode...)
	void MeshSetStaticMeshAttachmentSkinsAll( class UMaterial* Skin );
	void RedoBNetInitial();

	AActor* GetTopOwner();
	UBOOL IsPendingKill() {return bDeleteMe;}
	void PostScriptDestroyed() {}	// (virtual in XMP; no slot in retail)
	
	// AActor collision functions.
	virtual UBOOL ShouldTrace(AActor *SourceActor, DWORD TraceFlags);											// 51
	virtual UPrimitive* GetPrimitive();																			// 52
	virtual UMaterial* GetHitTexture( const FCheckResult& Hit );												// 53 (retail only)
	UBOOL IsOverlapping( AActor *Other, FCheckResult* Hit=NULL );

	// AActor general functions.
	void BeginTouch(AActor *Other);
	void EndTouch(AActor *Other, UBOOL NoNotifySelf);
	void SetOwner( AActor *Owner );
	UBOOL IsBrush()       const;
	UBOOL IsStaticBrush() const;
	UBOOL IsMovingBrush() const;
	UBOOL IsVolumeBrush() const;
	UBOOL IsEncroacher() const;
	UBOOL IsAnimating(int Channel=0) const;

	virtual void NotifyBump(AActor *Other);																		// 54
	void SetCollision( UBOOL NewCollideActors, UBOOL NewBlockActors, UBOOL NewBlockPlayers);
	void SetCollisionSize( FLOAT NewRadius, FLOAT NewHeight );
	void SetDrawScale( FLOAT NewScale);
	void SetDrawScale3D( FVector NewScale3D);
	void SetStaticMesh( UStaticMesh* NewStaticMesh );
	void SetDrawType( EDrawType NewDrawType );
	virtual void SetBase(AActor *NewBase, FVector NewFloor = FVector(0,0,1), int bNotifyActor=1);				// 55
	virtual FBox GetVisibilityBox();																			// 56 (retail only)
	FRotator GetViewRotation();
	virtual void NotifyAnimEnd( int Channel );																	// 57
	virtual void UpdateAnimation(FLOAT DeltaSeconds);															// 58
	void ReplicateAnim(INT channel, FName SequenceName, FLOAT Rate, FLOAT Frame, FLOAT TweenR, FLOAT Last, UBOOL bLoop);
	void PlayReplicatedAnim();
	virtual void StartAnimPoll( INT Channel );																	// 59 (XMP: no parameter)
	virtual UBOOL CheckAnimFinished();																			// 60 (XMP: a channel)
	void UpdateTimers(FLOAT DeltaSeconds);
	virtual UBOOL CheckOwnerUpdated();																			// 61
	virtual void TickAuthoritative( FLOAT DeltaSeconds );														// 62
	virtual void TickSimulated( FLOAT DeltaSeconds );															// 63
	virtual void TickSpecial( FLOAT DeltaSeconds );																// 64
    void UpdateOverlay(FLOAT DeltaSeconds);
	virtual UBOOL PlayerControlled();																			// 65
	virtual UBOOL IsNetRelevantFor(APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation );		// 66
	UBOOL RecurseIsNetRelevantFor( APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation );	// (virtual in XMP; no slot in retail)
	UBOOL DelayScriptReplication(FLOAT LastFullUpdateTime) { return false; }								// (virtual in XMP; no slot in retail)
	UBOOL AttachToBone( AActor* Attachment, FName BoneName );
	UBOOL DetachFromBone( AActor* Attachment );
	inline AActor* GetAmbientLightingActor() { return this; }	// (No bUseLightingFromBase in the retail actor.)

	// AActor Rendering in editor
	virtual void RenderEditorInfo(FLevelSceneNode* SceneNode,FRenderInterface* RI, FDynamicActor* FDA);		// 67
	virtual void RenderEditorSelected(FLevelSceneNode* SceneNode,FRenderInterface* RI, FDynamicActor* FDA);	// 68
	virtual UBOOL VisibleTo( FVector ViewLocation );															// 69 (retail only)
	virtual UBOOL RequiresSorting();																			// 70 (retail only)

	// AActor audio.
	FLOAT GetAmbientVolume(FLOAT Attenuation);		// (virtual in XMP; no slot in retail)
	
	// Level functions
	virtual void SetZone( UBOOL bTest, UBOOL bForceRefresh );													// 71
	virtual void SetVolumes();																					// 72
	virtual void PostBeginPlay();																				// 73

	// Movement.
	UBOOL Move( FVector Delta, UBOOL bTest );
	UBOOL SetLocation( FVector NewLocation );
	UBOOL SetRotation( FRotator NewRotation );

	// Physics functions.
	virtual void setPhysics(BYTE NewPhysics, AActor *NewFloor = NULL, FVector NewFloorV = FVector(0,0,1) );	// 74
	void FindBase();
	virtual void performPhysics(FLOAT DeltaSeconds);															// 75
	void physProjectile(FLOAT deltaTime, INT Iterations);
	virtual void BoundProjectileVelocity();																		// 76
	virtual void performAmbientRotation( FLOAT DeltaSeconds );													// 77 (retail only)
	virtual void processHitWall( FCheckResult& Hit );															// 78 (XMP: normal and actor)
	virtual void processLanded( FCheckResult& Hit, FLOAT remainingTime, INT Iterations );						// 79 (XMP: normal and actor)
	virtual UBOOL CapFallingVelocity( FVector& Velocity ) const;												// 80 (retail only)
	virtual void physFalling(FLOAT deltaTime, INT Iterations);													// 81
	void physicsRotation(FLOAT deltaTime);
	int fixedTurn(int current, int desired, int deltaRate); 
	void TwoWallAdjust(FVector &DesiredDir, FVector &Delta, FVector &HitNormal, FVector &OldHitNormal, FLOAT HitTime);
	void physTrailer(FLOAT DeltaTime);
	void physRootMotion(FLOAT DeltaTime);
	UBOOL moveSmooth(FVector Delta);
	virtual FRotator FindSlopeRotation(FVector FloorNormal, FRotator NewRotation);								// 82
	void UpdateRelativeRotation();
	void GetNetBuoyancy(FLOAT &NetBuoyancy, FLOAT &NetFluidFriction);

	// (Functions only the retail AActor has; the stock Engine.dll exports them. Parameter names are ours.)
	UBOOL CanEncroach( const AActor* Other ) const;
	void DrawMove( const FVector& Start, const FVector& End, const FPlane& Color );
	ETestMoveResult FallLanding( FVector FallVelocity, FLOAT MaxFallSpeed, INT bMoveActor );
	UBOOL FitActorAt( FVector& TestLocation, FLOAT Radius, FLOAT Height );
	FRotator GetAdjustedRotation( const FRotator& InRotation, const FVector& FloorNormal ) const;
	UBOOL GetAverageSurfaceNormal( FLOAT TraceDist, const FVector& A, const FVector& B, const FVector& C, const FVector& D, FVector* OutNormal );
	static FLOAT GetFloatHeightAtCenter( const AActor* Actor, const FCheckResult& Hit, INT RetailUnknown );
	FLOAT GetHeightAboveFloor( ULevel* InLevel, INT RetailUnknown2, FLOAT RetailUnknown3, INT RetailUnknown4 );
	static UBOOL GetHitBelowLocation( ULevel* InLevel, FCheckResult& Hit, const FVector& TestLocation, FLOAT TraceDist );
	UBOOL GetMountBase( FVector& OutLocation, FRotator& OutRotation );
	UBOOL IsEncroachingMover() const;
	UBOOL MaybeSetAlignMeshNormal( FLOAT DeltaSeconds );
	void NativeDOREP( FName VarName );
	void NativeFORCEREP( FName VarName );
	UBOOL PlaceAboveFloor( ULevel* InLevel, FLOAT RetailUnknown2, INT RetailUnknown3, FLOAT RetailUnknown4 );
	INT* UCReplication( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );
	FLOAT WorldVolumetricRadius() const;
	void physSwinging( FLOAT DeltaTime );
	virtual void SmoothHitWall( FCheckResult& Hit );															// 83 (XMP: normal and actor)
	virtual void stepUp(FVector GravDir, FVector DesiredDir, FVector Delta, FCheckResult &Hit);				// 84
	UBOOL ShrinkCollision(AActor *HitActor);		// (virtual in XMP; no slot in retail)
    
#ifdef WITH_KARMA
	virtual McdModelID getKModel();																				// 85 (XMP: const)

	void KWake();
	void KGetRigidBodyState(FKRigidBodyState* state);
	UBOOL KIsAwake();
	void KDrawRigidBodyState(FKRigidBodyState* state, UBOOL AltColour);
	void KAddForces(FVector force, FVector torque);

	void physKarma(FLOAT DeltaTime);				// (virtual in XMP; no slot in retail)
	void physKarma_internal(FLOAT DeltaTime);

	void preKarmaStep_skeletal(FLOAT DeltaTime);
	void postKarmaStep_skeletal();

	void preKarmaStep(FLOAT DeltaTime);				// (virtual in XMP; no slot in retail)
	void postKarmaStep();							// (virtual in XMP; no slot in retail)

	void physKarmaRagDoll(FLOAT DeltaTime);
	void physKarmaRagDoll_internal(FLOAT DeltaTime);
	void KFreezeRagdoll();

	void preContactUpdate();						// (virtual in XMP; no slot in retail)
#endif

	// AI functions.
	void CheckNoiseHearing(FLOAT Loudness);
	int TestCanSeeMe(class APlayerController *Viewer);
	virtual void AddMyMarker(AActor *S) {}																		// 86 (XMP returns a count)
	void ClearMarker() {}							// (virtual in XMP; no slot in retail)
	virtual AActor* AssociatedLevelGeometry();																	// 87
	virtual UBOOL HasAssociatedLevelGeometry(AActor *Other);													// 88
	FVector SuggestFallVelocity(FVector Dest, FVector Start, FLOAT XYSpeed, FLOAT BaseZ, FLOAT JumpZ, FLOAT MaxXYSpeed);

	// Animation functions
	virtual void PlayAnim(INT Channel,FName SequenceName, FLOAT PlayAnimRate, FLOAT TweenTime, INT Loop);		// 89 (XMP returns success)

	// Special editor behavior
	AActor* GetHitActor();
	virtual void CheckForErrors();																				// 90

	// path creation
	virtual void PrePath() {}																					// 91
	virtual void PostPath() {}																					// 92

	// Projectors
	void AttachProjector( AProjector* Projector );
	void DetachProjector( AProjector* Projector );
	virtual AActor* GetProjectorBase();																			// 93

	// (Virtual in XMP. The retail classes have no such slots: the stock code asks IsA(<class>), and so do these,
	// in UnActor.h. The classes' own versions, which return true, only save the test where the type is known.)
	UBOOL IsABrush();
	UBOOL IsAMover();
	UBOOL IsAVolume();
	UBOOL IsAPlayerController();
	UBOOL IsAPawn();
	UBOOL IsAProjectile();

	// Natives.
	DECLARE_FUNCTION(execPollSleep)
	DECLARE_FUNCTION(execPollFinishAnim)
	DECLARE_FUNCTION(execPollFinishAnimLoop)
	DECLARE_FUNCTION(execPollFinishInterpolation)

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
