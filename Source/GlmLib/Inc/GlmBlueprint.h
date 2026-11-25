/*=============================================================================
	GlmBlueprint.h: Golem's blueprints (part 3 of the rewrite): the gem
	object that makes entities (IEntEntityFactory). A blueprint names a
	model, script groups, an agent and attachments, and the values the
	engine reads (OriginScale, DefaultParams, ...) as attributes; "common
	blueprints" lend it theirs (the unified attributes). Layouts from the
	stock constructor 0x1009fc20.
=============================================================================*/

#ifndef _INC_GLMBLUEPRINT
#define _INC_GLMBLUEPRINT

namespace GLM
{

// What makes entities (the engine finds it in a blueprint, at +0x90). Names: RGemBlueprint's exports.
class IEntEntityFactory
{
public:
	virtual const char* EntityFactoryGetName() = 0;						// 0
	virtual REntEntity* EntityFactoryNew( const char* Params ) = 0;		// 1: Params: "Name=Value, ..." (the engine passes the actor's tag)
};

// The base of blueprints (0x94 bytes: the object and the factory's table).
class GLM_API RGemBlueprintBase : public RGemObject, public IEntEntityFactory
{
public:
	RGemBlueprintBase();
	RGemBlueprintBase( const RGemBlueprintBase& );
	virtual ~RGemBlueprintBase();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemBlueprintBase& operator=( const RGemBlueprintBase& );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemBlueprintBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

//
// A blueprint (0xa8 bytes; stock constructor 0x1009fc20, destructor 0x1009fc90).
//
class GLM_API RGemBlueprint : public RGemBlueprintBase
{
public:
	IGemAttrTable*			mUnified;			// 0x94: the common blueprints' attributes with this one's (BuildUnifiedAttributes)
	TDatArray<CRefPtr>		mRetailUnknown98;	// 0x98 (made empty, destroyed; nothing the game runs fills it)

	RGemBlueprint();
	RGemBlueprint( const RGemBlueprint& );
	virtual ~RGemBlueprint();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemBlueprint& operator=( const RGemBlueprint& );
protected:
	void BuildUnifiedAttributes();
public:
	virtual const char* EntityFactoryGetName();
	virtual REntEntity* EntityFactoryNew( const char* Params );
	virtual bool GemObjAttributeSet( unsigned long Attr );
	virtual void GemObjInitAttributes();
	virtual bool GemObjSetModified();
	virtual RClass* GetClass();
	IGemAttrTable* GetUnifiedAttributes();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemBlueprint* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

GLM_LAYOUT( sizeof(RGemBlueprintBase)==0x94 && sizeof(RGemBlueprint)==0xa8 );
GLM_LAYOUT( __builtin_offsetof(RGemBlueprint,mUnified)==0x94 && __builtin_offsetof(RGemBlueprint,mRetailUnknown98)==0x98 );

} // namespace GLM

#endif
