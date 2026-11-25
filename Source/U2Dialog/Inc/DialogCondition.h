/*=============================================================================
	DialogCondition.h: the condition of a dialog node ("Condition=" in a dialog
	file): an expression over the variables of the level's objects, such as
	"Aida0.bMet && 'Door3'.bOpen". C++ only; the stock U2Dialog.dll exports the
	class. The expression is parsed by FEAST (DialogCondition.cpp).
=============================================================================*/
#ifndef _INC_DIALOGCONDITION
#define _INC_DIALOGCONDITION

class U2DIALOG_API DialogCondition
{
public:
	DialogCondition() {}
	DialogCondition( char* InExpression, INT Length );
	~DialogCondition();

	// The value of the condition for an actor of the level (the node). False when it cannot be evaluated or
	// does not give a truth value; bResult is written only when true is returned.
	bool Evaluate( AActor* Context, bool& bResult );
	void Serialize( FArchive& Ar );

private:
	char* Expression;				// the text, ANSI, allocated.
	FEAST::IPrsNode* Root;			// its syntax tree.
};
#if U2_STOCK_ABI
static_assert( sizeof(DialogCondition)==8, "the stock DLL allocates eight bytes for a DialogCondition" );
#endif

#endif
