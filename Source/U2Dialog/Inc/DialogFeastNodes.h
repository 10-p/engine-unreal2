// DialogFeastNodes.h: the nodes dialog conditions add to FEAST's standard expressions (included by DialogCondition.cpp).
#if __clang__ || !defined(_MSC_VER)
#define T (__LINE__-2)
#endif
template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(2);
	DEF_NAME		("TermObjReference");
	DEF_RULE		("primary_expr");
	DEF_PRODUCTION	("OBJREFERENCE");
	DEF_REGEX		("[a-zA-Z_]([a-zA-Z0-9_])*[0-9]+");

	// A name that ends in digits is an object of the level, by its object name ("Aida0").
	// UserData points to the actor the condition is evaluated for (DialogCondition::Evaluate).
	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		UObject* Object = UObject::StaticFindObject( UObject::StaticClass(), (*(AActor**)UserData)->GetLevel()->GetOuter(), *Term, 0 );
		if( Object )
		{
			Result = Object;
			return true;
		}
		debugf( NAME_Warning, TEXT("Can't find object reference for '%s'"), *Term );
	EVALUATE_T_END
};

// (The node ids are line numbers, as everywhere with FEAST's node templates: the terminal above is node 5 as in
// the stock DLL, and the lines here are laid out so that the Field node's EVALUATE_NT_START stands on line 95,
// where the stock DLL's assertion in it says it stood. A node must not stand on a line where
// StandardFeastNodes.h has one.)

// The value of a variable of an object, by the variable's name: bool, int, float, string and object variables.
static bool LookupProperty( DataType& Result, UObject* Object, FString PropName )
{
	guard(::LookupProperty);
	if( !Object )
	{
		debugf( NAME_Warning, TEXT("LookupProp  NULL object") );
		return false;
	}
	UProperty* Property = FindField<UProperty>( Object->GetClass(), *PropName );
	if( !Property )
	{
		debugf( NAME_Warning, TEXT("LookupProp  Can't find field '%s.%s'"), Object->GetName(), *PropName );
		return false;
	}
	BYTE* Address = (BYTE*)Object + Property->Offset;
	if( Property->IsA(UBoolProperty::StaticClass()) )
	{
		Result = (*(BITFIELD*)Address & Cast<UBoolProperty>(Property)->BitMask) != 0;
	}
	else if( Property->IsA(UIntProperty::StaticClass()) )
	{
		INT Value = 0;
		Property->CopySingleValue( &Value, Address, NULL );
		Result = Value;
	}
	else if( Property->IsA(UFloatProperty::StaticClass()) )
	{
		FLOAT Value = 0.f;
		Property->CopySingleValue( &Value, Address, NULL );
		Result = Value;
	}
	else if( Property->IsA(UStrProperty::StaticClass()) )
	{
		FString Value;
		Property->CopySingleValue( &Value, Address, NULL );
		Result = DataType( Value );
	}
	else if( Property->IsA(UObjectProperty::StaticClass()) )
	{
		UObject* Value = NULL;
		Property->CopySingleValue( &Value, Address, NULL );
		Result = Value;
	}
	else
	{
		debugf( NAME_Warning, TEXT("Object '%s' Property '%s' has unknown property type"), Object->GetName(), *PropName );
		return false;
	}
	return true;
	unguard;
}


template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Field");
	DEF_RULE		("postfix_expr");
	DEF_PRODUCTION	("postfix_expr:1 '.' IDENTIFIER:2");
	EVALUATE_NT_START(2)
		// "Object.Variable": the object is an object reference (Aida0.bMet) or, written as 'Tag', the first
		// actor of the level with that tag.
		FName Tag;
		FString PropName;
		UObject* Object;
		if( Operands[0].AsObject(Object) )
		{
			if( !Object )
			{
				debugf( NAME_Warning, TEXT("EvaluateField: NULL object") );
				return false;
			}
			if( !Operands[1].AsString(PropName) )
			{
				debugf( NAME_Warning, TEXT("EvaluateField: Bad property name") );
				return false;
			}
			return LookupProperty( Result, Object, PropName );
		}
		else if( Operands[0].AsTag(Tag) )
		{
			if( !Operands[1].AsString(PropName) )
			{
				debugf( NAME_Warning, TEXT("EvaluateField: Bad property name") );
				return false;
			}
			ULevel* Level = (*(AActor**)UserData)->GetLevel();
			TArray<AActor*> Actors = Level->Actors;		// (a copy, as in the stock code)
			for( INT i=0; i<Level->Actors.Num(); i++ )
				if( Actors(i) && Actors(i)->Tag == Tag )
					return LookupProperty( Result, Actors(i), PropName );
			debugf( NAME_Warning, TEXT("Can't find Tagged Object '%s'"), *Tag );
			return false;
		}
	EVALUATE_NT_END
};

#if __clang__ || !defined(_MSC_VER)
#undef T
#endif
