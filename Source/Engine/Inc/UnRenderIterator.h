/*=============================================================================
	UnRenderIterator.h: the retail Unreal II's render iterator.

	An actor's RenderIterator (Actor.uc) stands in for the actor when it is
	drawn: the renderer asks it for a sequence of actors to draw in the actor's
	place (copies with other locations, colours and so on). Legend.dll's effects
	are built on it: coronas, motion blur, lines, always-facing sprites.
	XMP has no such class. The declaration follows the retail RenderIterator.uc
	(four variables, 56 bytes) and the stock Engine.dll's table (six functions,
	slots 28 to 33, tools/re/slots.py).
=============================================================================*/

class ENGINE_API URenderIterator : public UObject
{
	DECLARE_CLASS(URenderIterator,UObject,0,Engine)

	// Variables (RenderIterator.uc).
	INT						MaxItems;
	INT						Index;
	class AController*		Observer;
	class FSceneNode*		Frame;		// (script: an Actor variable used as a plain pointer)

	// Constructor.
	URenderIterator();

	// URenderIterator interface.
	virtual void Init( FSceneNode* InFrame );	// Prepare for iterating over the actor's stand-ins for this frame.
	virtual void UnInit();
	virtual void First();
	virtual void Next();
	virtual bool IsDone();
	virtual AActor* CurrentItem();
};

/*-----------------------------------------------------------------------------
	Copies of actors for iterators (the stock Engine.dll exports FActorNode's
	constructor and destructor; Legend.dll's line and motion blur iterators
	keep lists of them).
-----------------------------------------------------------------------------*/

// Room for a copy of an actor (RenderIterator.uc: struct ActorBuffer { var byte Padding[ActorSize]; }).
struct ActorBuffer
{
	BYTE Padding[ sizeof(AActor) ];
};

// A copy of an actor in a list.
class ENGINE_API FActorNode
{
public:
	ActorBuffer	ActorProxy;
	FActorNode*	NextNode;

	FActorNode();		// NextNode = NULL
	~FActorNode();		// deletes the rest of the list

	AActor* GetActor() { return (AActor*)&ActorProxy; }
};
#if U2_STOCK_ABI
static_assert( sizeof(ActorBuffer)==0x3a0, "the stock AActor" );
static_assert( sizeof(FActorNode)==0x3a4 && __builtin_offsetof(FActorNode,NextNode)==0x3a0, "the stock FActorNode" );
#endif
