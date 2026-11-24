/*=============================================================================
	LegendRenderIterators.h: the retail Legend package's classes that its
	header exporter does not declare.

	The retail game ships Legend.dll without source. Its render iterators
	(Engine's URenderIterator, UnRenderIterator.h) are "native noexport" in
	script: the exporter leaves them to a hand-written header, which we do not
	have. They are declared here from their scripts (the variables, in the
	scripts' order) and from the stock Legend.dll (the constructors, the
	functions each one replaces and the helpers it exports; sizes and tables
	are checked by tools/msvcabi/build.py --layout and --vtables).

	Also here:
	- Three classes the stock DLL exports and nothing uses.
=============================================================================*/

#ifndef _INC_LEGEND_RENDER_ITERATORS
#define _INC_LEGEND_RENDER_ITERATORS

#if SUPPORTS_PRAGMA_PACK
#pragma pack (push,4)
#endif

/*-----------------------------------------------------------------------------
	Render iterators.
-----------------------------------------------------------------------------*/

// Runs its ActorRotator once for every frame the rotator is drawn in (ActorRotatorRI.uc).
class LEGEND_API UActorRotatorRI : public URenderIterator
{
	DECLARE_CLASS(UActorRotatorRI,URenderIterator,0,Legend)

	// Variables.
	FLOAT LastTimeSeconds;

	// Constructor.
	UActorRotatorRI();

	// URenderIterator interface.
	void First();
};

// Rolls its actor such that the actor's +Z axis always faces the viewer (AlwaysFaceRI.uc).
class LEGEND_API UAlwaysFaceRI : public URenderIterator
{
	DECLARE_CLASS(UAlwaysFaceRI,URenderIterator,0,Legend)

	// Constructor.
	UAlwaysFaceRI();

	// URenderIterator interface.
	AActor* CurrentItem();
};

// AlwaysFaceRI with a second item, a sprite copy of the actor for when it is seen head-on (AlwaysFace2RI.uc).
class LEGEND_API UAlwaysFace2RI : public URenderIterator
{
	DECLARE_CLASS(UAlwaysFace2RI,URenderIterator,0,Legend)

	// Variables.
	ActorBuffer SpriteActor;

	// Constructor.
	UAlwaysFace2RI();

	// URenderIterator interface.
	AActor* CurrentItem();
};

// Draws a sprite copy of its actor that fades in while the actor is in sight and out when it is not (CoronaRI.uc).
class LEGEND_API UCoronaRI : public URenderIterator
{
	DECLARE_CLASS(UCoronaRI,URenderIterator,0,Legend)

	// Variables.
	ActorBuffer SpriteActor;
	FLOAT FadeTimer;
	FLOAT LastRenderTime;

	// Constructor.
	UCoronaRI();

	// URenderIterator interface.
	void First();
	bool IsDone();
	AActor* CurrentItem();
};

// Fades its actor out near the end of the actor's visibility radius and height (DistanceFadeRI.uc).
class LEGEND_API UDistanceFadeRI : public URenderIterator
{
	DECLARE_CLASS(UDistanceFadeRI,URenderIterator,0,Legend)

	// Variables.
	FLOAT FadeDistance;
	ActorBuffer FadedVersion;

	// Constructor.
	UDistanceFadeRI();

	// URenderIterator interface.
	AActor* CurrentItem();
};

// Draws its Line as copies of the actor, a segment's length apart from the line's start to its end (LineRI.uc).
class LEGEND_API ULineRI : public URenderIterator
{
	DECLARE_CLASS(ULineRI,URenderIterator,0,Legend)

	// Variables.
	FActorNode* FirstNode;		// (script: Actor variables used as plain pointers)
	FActorNode* CurrentNode;
	FVector PrevStart;
	FVector PrevEnd;
	FLOAT PrevDensity;

	// Constructor.
	ULineRI();

	// UObject interface.
	void Destroy();
	void Serialize( FArchive& Ar );

	// URenderIterator interface.
	void First();
	void Next();
	bool IsDone();
	AActor* CurrentItem();

private:
	void CreateLine();
	FVector ConnectPoints( FVector Start, FVector End, FLOAT Density );
	FActorNode* GetSegment();
	void ResetSegments();
};

// Draws its actor and the copies of it taken in the frames before, each fainter than the one after it
// (MotionBlurRI.uc: MaxItems is the number of copies).
class LEGEND_API UMotionBlurRI : public URenderIterator
{
	DECLARE_CLASS(UMotionBlurRI,URenderIterator,0,Legend)

	// Variables.
	FActorNode* FirstNode;		// (script: Actor variables used as plain pointers)
	FActorNode* CurrentNode;
	INT NumNodes;

	// Constructor.
	UMotionBlurRI();

	// UObject interface.
	void Destroy();
	void Serialize( FArchive& Ar );

	// URenderIterator interface.
	void First();
	void Next();
	bool IsDone();
	AActor* CurrentItem();

private:
	FActorNode* MakeCopy( AActor* Actor );
	void UpdateCopies();
};

// Turns its actor to face the viewer with its Y axis across the view (WetWindshieldRI.uc).
class LEGEND_API UWetWindshieldRI : public URenderIterator
{
	DECLARE_CLASS(UWetWindshieldRI,URenderIterator,0,Legend)

	// Constructor.
	UWetWindshieldRI();

	// URenderIterator interface.
	AActor* CurrentItem();
};

/*-----------------------------------------------------------------------------
	Exported and unused.
-----------------------------------------------------------------------------*/

// The stock DLL exports a constructor that does nothing and an assignment that copies the whole object for each
// of these three classes (32, 12 and 8 bytes). No script, no layout dump and no other stock DLL's imports name
// them, and no code in Legend.dll uses them: their members are UNKNOWN. They are declared with the stock sizes so
// that the DLL exports what the stock one does.
class LEGEND_API FTItemInfo
{
public:
	DWORD Unknown[8];
	FTItemInfo() {}
};
class LEGEND_API FTItemRequirement
{
public:
	DWORD Unknown[3];
	FTItemRequirement() {}
};
class LEGEND_API FTItemSortInfo
{
public:
	DWORD Unknown[2];
	FTItemSortInfo() {}
};

#if SUPPORTS_PRAGMA_PACK
#pragma pack (pop)
#endif

#endif
