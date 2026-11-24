/*=============================================================================
	UnRenderIterator.cpp: the retail Unreal II's render iterator base class
	(U2_RETAIL; see UnRenderIterator.h), written from the stock Engine.dll.
=============================================================================*/

#include "EnginePrivate.h"

#if U2_RETAIL

/*-----------------------------------------------------------------------------
	URenderIterator.
-----------------------------------------------------------------------------*/

URenderIterator::URenderIterator()
{}

//
// Prepare for iterating over the actor's stand-ins in this frame. (Stock 0x104046c0.)
//
void URenderIterator::Init( FSceneNode* InFrame )
{
	Frame = InFrame;
	if( Frame )
		Observer = Frame->Viewport->Actor;
}

// (Stock 0x104046e0.)
void URenderIterator::UnInit()
{
	Frame = NULL;
}

// (Stock 0x104046f0.)
void URenderIterator::First()
{
	Index = 0;
}

// (Stock 0x10404700.)
void URenderIterator::Next()
{
	Index++;
}

// (Stock 0x10404710.)
bool URenderIterator::IsDone()
{
	return Index >= MaxItems;
}

//
// The base class draws the actor itself: the iterator's outer. (Stock 0x10404730.)
//
AActor* URenderIterator::CurrentItem()
{
	guard(URenderIterator::CurrentItem);
	return (AActor*)GetOuter();
	unguard;
}

IMPLEMENT_CLASS(URenderIterator);

/*-----------------------------------------------------------------------------
	FActorNode.
-----------------------------------------------------------------------------*/

// (Stock 0x10315bd0.)
FActorNode::FActorNode()
:	NextNode( NULL )
{}

//
// Deletes the rest of the list. (Stock 0x10315be0.)
//
FActorNode::~FActorNode()
{
	if( NextNode )
		delete NextNode;
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
