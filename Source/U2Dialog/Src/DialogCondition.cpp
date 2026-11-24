/*=============================================================================
	DialogCondition.cpp: the conditions of dialog nodes, from the stock
	U2Dialog.dll.

	A condition is an expression in FEAST's standard expression grammar
	(Thirdparty/Feast: numbers, strings, + - * / %, comparisons, && || !),
	which the UI's "Exp(...)" uses too, with two additions for the level's
	objects (DialogFeastNodes.h): a name ending in digits is an object, 'Tag'
	is the actor with that tag, and Object.Variable is the value of one of its
	variables. FEAST's expression framework (FeastExpressions.h) builds the
	parser from the node templates and evaluates a syntax tree with them.

	The stock DLL carries FEAST itself (statically linked); this one links
	the same library (Feast/Lib/feast_mtdll.lib).
=============================================================================*/

#include "U2Dialog.h"

#include "FeastExpressions.h"
#include "StandardFeastNodes.h"
#include "DialogFeastNodes.h"

/*-----------------------------------------------------------------------------
	DialogCondition.
-----------------------------------------------------------------------------*/

// The condition for a text (not terminated: Length characters of it).
DialogCondition::DialogCondition( char* InExpression, INT Length )
{
	Expression = NULL;
	Expression = new char[Length+1];
	strncpy( Expression, InExpression, Length );
	Expression[Length] = 0;
	Root = ParseExpression( Expression );
}

// (The syntax tree is left to FEAST, as in the stock code.)
DialogCondition::~DialogCondition()
{
	if( Expression )
	{
		delete[] Expression;
		Expression = NULL;
	}
}

bool DialogCondition::Evaluate( AActor* Context, bool& bResult )
{
	DataType Result;
	if( EvaluateExpression( Root, Result, &Context ) && Result.AsBool( bResult ) )
		return true;
	return false;
}

// The text is what is saved; the tree is parsed again on loading.
void DialogCondition::Serialize( FArchive& Ar )
{
	guard(DialogCondition::Serialize);
	// (The stock code leaves Length unset for an archive that neither loads nor saves.)
	INT Length = 0;
	if( Ar.IsSaving() )
		Length = strlen( Expression );
	Ar << Length;
	if( Ar.IsLoading() )
	{
		Expression = new char[Length+1];
		// The stock code does not end the text it is about to read and parse; it relies on what the
		// allocator left in the last byte. Ended here.
		Expression[Length] = 0;
	}
	Ar.Serialize( Expression, Length );
	if( Ar.IsLoading() )
		Root = ParseExpression( Expression );
	unguard;
}

static FArchive& operator<<( FArchive& Ar, DialogCondition& C )
{
	guard(operator<<DialogCondition);
	C.Serialize( Ar );
	return Ar;
	unguard;
}

// A node's condition. The pointer itself goes into the archive: all that is read back from it is whether
// there is a condition.
static FArchive& operator<<( FArchive& Ar, DialogCondition*& C )
{
	guard(operator<<DialogCondition*);
	Ar.ByteOrderSerialize( &C, sizeof(C) );
	if( C )
	{
		if( Ar.IsLoading() )
			C = new DialogCondition;
		Ar << *C;
	}
	return Ar;
	unguard;
}

/*-----------------------------------------------------------------------------
	ADialogNode.
-----------------------------------------------------------------------------*/

void ADialogNode::Serialize( FArchive& Ar )
{
	guard(ADialogNode::Serialize);
	Ar << Condition;
	Super::Serialize( Ar );
	unguard;
}
