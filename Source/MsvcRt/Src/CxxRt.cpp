/*=============================================================================
	CxxRt.cpp: the pieces of Visual C++'s static runtime library that code
	built by Visual C++ 7 (the static libraries of the source drop) calls and
	that msvcrt.dll does not export.
=============================================================================*/

typedef void (__thiscall *VcCtor)( void* );

// `eh vector constructor iterator': constructs an array's elements; when one throws, destroys the ones built.
void __stdcall VcEhVectorCtor( void* Array, unsigned Size, int Count, VcCtor Ctor, VcCtor Dtor ) __asm__("??_L@YGXPAXIHP6EX0@Z1@Z");
void __stdcall VcEhVectorCtor( void* Array, unsigned Size, int Count, VcCtor Ctor, VcCtor Dtor )
{
	int Built = 0;
	try
	{
		for( ; Built<Count; Built++ )
			Ctor( (char*)Array + Built*Size );
	}
	catch( ... )
	{
		while( --Built >= 0 )
			Dtor( (char*)Array + Built*Size );
		throw;
	}
}

// `eh vector destructor iterator': destroys an array's elements, last first.
void __stdcall VcEhVectorDtor( void* Array, unsigned Size, int Count, VcCtor Dtor ) __asm__("??_M@YGXPAXIHP6EX0@Z@Z");
void __stdcall VcEhVectorDtor( void* Array, unsigned Size, int Count, VcCtor Dtor )
{
	while( --Count >= 0 )
		Dtor( (char*)Array + Count*Size );
}
