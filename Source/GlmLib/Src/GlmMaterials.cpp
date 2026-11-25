/*=============================================================================
	GlmMaterials.cpp: the materials and colour frames objects of a model
	(part 3 of the rewrite): RGemMaterials, the class and casts of
	RGemMaterialsData, RGemColorFrames and the functions of its data
	(RGemColorFramesData is declared by part 4, GlmModel.h). Written from the
	stock GlmLib.dll; each function names the stock function it is.

	(The material records and their stages are part 2's RGemMaterialsMat,
	GlmGemNode.cpp.)
=============================================================================*/

#include "GlmEntityPrivate.h"

namespace GLM
{

//
// An attribute of an object that the class always has (inline in the stock code): added with its default when
// the file did not have it, then given user flags (0x14: read through GemObjAttributeGet, not saved).
//
static void InitIntAttr( IGemAttrTable* Attrs, const char* Name, GlmLong Default, GlmUnsignedLong Flags )
{
	if( !Attrs->AttrFind( Name, 0 ) )
		Attrs->AttrSetInt( Attrs->AttrAdd( Name, 0 ), Default );
	if( Flags )
		if( GlmUnsignedLong Attr = Attrs->AttrFind( Name, 0 ) )
			Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | Flags );
}

/*-----------------------------------------------------------------------------
	RGemColorFrames.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100bc0c0, GlmCast<RGemColorFramesData> )

// (Stock 0x100bc050.)
void RGemColorFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemColorFrames";
	StaticGetClass()->mDataClass = RGemColorFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x90;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Color/Alpha Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with 32-bit ARGB values\ncapable of being animated on vertices for color & alpha effects.\n";
}
GLM_HOOK( 0x100bc050, RGemColorFrames::StaticClassInit )

// (Stock: inline in StaticNew 0x10097860.)
RGemColorFrames::RGemColorFrames()
{
}

// (Stock 0x10094300: RGemObject's.)
RGemColorFrames::~RGemColorFrames()
{
}
GLM_HOOK_SYM( 0x10094300, "??1RGemColorFrames@GLM@@UAE@XZ" )

// (Stock 0x100bbf00.)
void RGemColorFrames::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	if( !Attrs->AttrFind( "PlayRate", 0 ) )
		Attrs->AttrSetFloat( Attrs->AttrAdd( "PlayRate", 0 ), 1.f );
	InitIntAttr( Attrs, "FrameCount", 0, 0x14 );
	InitIntAttr( Attrs, "ColorCount", 0, 0x14 );
}
GLM_HOOK_SYM( 0x100bbf00, "?GemObjInitAttributes@RGemColorFrames@GLM@@UAEXXZ" )

// The counts are the data's (when it is read). (Stock 0x100bc0e0.)
bool RGemColorFrames::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	RGemColorFramesData* Data = GlmCast<RGemColorFramesData>( GemObjGetData( true ) );
	if( !Data )
		return true;
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "FrameCount", 0 ) )
	{
		Attrs->AttrSetInt( Attr, Data->mFrames.mCount );
		return true;
	}
	if( Attr==Attrs->AttrFind( "ColorCount", 0 ) )
		Attrs->AttrSetInt( Attr, Data->mFrames.mCount ? Data->mFrames[0].mCount : 0 );
	return true;
}
GLM_HOOK_SYM( 0x100bc0e0, "?GemObjAttributeGet@RGemColorFrames@GLM@@UAE_NK@Z" )

// (Stock 0x100bbe60.)
bool RGemColorFrames::GemObjAttributeSet( GlmUnsignedLong Attr )
{
	return true;
}
GLM_HOOK_SYM( 0x100bbe60, "?GemObjAttributeSet@RGemColorFrames@GLM@@UAE_NK@Z" )

// The colours wanted, from the first frame whatever the frame asked for (as the stock code does). (Stock 0x100bc170.)
bool RGemColorFrames::ColorFramesEval( REntEntity* Entity, CEntVertexEval& Eval, float Frame )
{
	if( !Entity || !(Eval.mColors.mFlags & ENTVEBF_Evaluate) )
		return false;
	GlmUnsignedLong* Out = (GlmUnsignedLong*)Eval.mColors.mData;
	RGemColorFramesData* Data = GlmCast<RGemColorFramesData>( GemObjGetData( false ) );
	if( !Data || !Data->mFrames.mCount )
		return false;
	memcpy( Out + Eval.mColors.mFirst, Data->mFrames[0].mData + Eval.mColors.mFirst, Eval.mColors.mCount*4 );
	return true;
}
GLM_HOOK( 0x100bc170, RGemColorFrames::ColorFramesEval )

// (Stock 0x100bbfd0.)
void RGemColorFramesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100bbfd0, RGemColorFramesData::StaticClassInit )

// (Stock 0x100bc1e0: FrameCount frames of ColorCount colours.)
bool RGemColorFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong FrameCount = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	GlmUnsignedLong ColorCount = Attrs->AttrGetInt( Attrs->AttrFind( "ColorCount", 0 ), 0 );
	if( FrameCount )
	{
		((FEntColorFrames&)mFrames).Add( FrameCount );
		if( ColorCount )
			for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			{
				mFrames[i].SetCountExact( ColorCount );		// (stock 0x100a4850)
				File->FileRead( mFrames[i].mData, ColorCount*4 );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100bc1e0, "?GemObjDataLoad@RGemColorFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100bc2a0.)
bool RGemColorFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong FrameCount = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	GlmUnsignedLong ColorCount = Attrs->AttrGetInt( Attrs->AttrFind( "ColorCount", 0 ), 0 );
	if( FrameCount && ColorCount )
		for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			File->FileWrite( mFrames[i].mData, ColorCount*4 );
	return true;
}
GLM_HOOK_SYM( 0x100bc2a0, "?GemObjDataSave@RGemColorFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemMaterials.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100c6cd0, GlmCast<RGemMaterialsData> )
GLM_HOOK( 0x100c7670, GlmCast<RGemMaterials> )

// (Stock 0x100c6c20.)
void RGemMaterials::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemMaterials";
	StaticGetClass()->mDataClass = RGemMaterialsData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x9a;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Materials";
	StaticGetClass()->mDescription = "These objects contain a set of materials composed of various rendering\nsettings, potentially using multiple texture stages.  Each triangle in\na model has a material index that refers to one of these materials.\n";
}
GLM_HOOK( 0x100c6c20, RGemMaterials::StaticClassInit )

// (Stock: inline in StaticNew 0x10098110.)
RGemMaterials::RGemMaterials()
{
}

// (Stock 0x10095250: RGemObject's.)
RGemMaterials::~RGemMaterials()
{
}
GLM_HOOK_SYM( 0x10095250, "??1RGemMaterials@GLM@@UAE@XZ" )

// (Stock 0x100c6330.)
void RGemMaterials::GemObjInitAttributes()
{
	InitIntAttr( mAttributes, "MaterialCount", 0, 0x14 );
	InitIntAttr( mAttributes, "LevelCount", 0, 0x14 );
}
GLM_HOOK_SYM( 0x100c6330, "?GemObjInitAttributes@RGemMaterials@GLM@@UAEXXZ" )

// The counts are the data's: the materials, and their records together. (Stock 0x100c9430, in part 4's addresses.)
bool RGemMaterials::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	RGemMaterialsData* Data = GlmCast<RGemMaterialsData>( GemObjGetData( true ) );
	if( !Data )
		return true;
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "MaterialCount", 0 ) )
	{
		Attrs->AttrSetInt( Attr, Data->mMaterials.mCount );
		return true;
	}
	if( Attr==Attrs->AttrFind( "LevelCount", 0 ) )
	{
		GlmUnsignedLong Count = 0;
		for( GlmUnsignedLong i=0; i<Data->mMaterials.mCount; i++ )
			if( GlmCast<RGemMaterialsMat>( Data->mMaterials[i].mLink->mObject ) )
				Count += GlmCast<RGemMaterialsMat>( Data->mMaterials[i].mLink->mObject )->mRecords.mCount;
		Attrs->AttrSetInt( Attr, Count );
	}
	return true;
}
GLM_HOOK_SYM( 0x100c9430, "?GemObjAttributeGet@RGemMaterials@GLM@@UAE_NK@Z" )

// (Stock 0x100c61a0: the editor's materials dialog.)
GlmUnsignedLong RGemMaterials::GemObjGetEditDialogClassCount()
{
	return 1;
}

// (Stock 0x100c6c90: the editor's materials dialog class, tool side; a game has none.)
WDialogClass* RGemMaterials::GemObjGetEditDialogClass( GlmUnsignedLong Index )
{
	return 0;
}

// (Stock 0x100c61b0.)
const char* RGemMaterials::GemObjGetEditDialogName( GlmUnsignedLong Index )
{
	return Index ? 0 : "Materials";
}
GLM_HOOK_SYM( 0x100c61b0, "?GemObjGetEditDialogName@RGemMaterials@GLM@@UAEPBDK@Z" )

// (Stock 0x100c63e0.)
GlmUnsignedLong RGemMaterials::MaterialsGetMatCount()
{
	IGemAttrTable* Attrs = mAttributes;
	return Attrs->AttrGetInt( Attrs->AttrFind( "MaterialCount", 0 ), 0 );
}

// (Stock 0x100c94f0.)
REntMaterial* RGemMaterials::MaterialsGetMat( GlmUnsignedLong Index )
{
	RGemMaterialsData* Data = GlmCast<RGemMaterialsData>( GemObjGetData( false ) );
	if( !Data || Index>=Data->mMaterials.mCount )
		return 0;
	return GlmCast<RGemMaterialsMat>( Data->mMaterials[Index].mLink->mObject );
}

// A material by name (the names are reference strings: compared by index). (Stock 0x100c9530.)
REntMaterial* RGemMaterials::MaterialsGetMatNamed( const char* Name )
{
	if( !Name )
		return 0;
	RGemMaterialsData* Data = GlmCast<RGemMaterialsData>( GemObjGetData( false ) );
	if( !Data )
		return 0;
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<Data->mMaterials.mCount; i++ )
	{
		RGemMaterialsMat* Material = GlmCast<RGemMaterialsMat>( Data->mMaterials[i].mLink->mObject );
		if( Material && Material->mName.mIndex==Key.mIndex )
			return Material;
	}
	return 0;
}
GLM_HOOK_SYM( 0x100c9530, "?MaterialsGetMatNamed@RGemMaterials@GLM@@QAEPAVREntMaterial@2@PBD@Z" )

/*-----------------------------------------------------------------------------
	RGemMaterialsData.
-----------------------------------------------------------------------------*/

// (Stock 0x100c6400.)
void RGemMaterialsData::StaticClassInit()
{
	StaticGetClass()->mVersion = 2;
}
GLM_HOOK( 0x100c6400, RGemMaterialsData::StaticClassInit )

// (Stock 0x100a02e0: the materials array made empty, 0x10099400.)
RGemMaterialsData::RGemMaterialsData()
{
}
GLM_HOOK_SYM( 0x100a02e0, "??0RGemMaterialsData@GLM@@QAE@XZ" )

// The materials are deleted with it. (Stock 0x100a3e70; the array's destructor inline there: 0x1009b210, 0x10092ec0.)
RGemMaterialsData::~RGemMaterialsData()
{
	for( GlmUnsignedLong i=0; i<mMaterials.mCount; i++ )
		if( GlmCast<RGemMaterialsMat>( mMaterials.mData[i].mLink->mObject ) )
			if( RGemMaterialsMat* Material = GlmCast<RGemMaterialsMat>( mMaterials.mData[i].mLink->mObject ) )
				delete Material;
}
GLM_HOOK_SYM( 0x100a3e70, "??1RGemMaterialsData@GLM@@UAE@XZ" )

// The stock code reads into these statics, then takes the value (0 when the read failed).
GLM_VAR( GlmUnsignedLong, GMatReadDword, 0x102ae430 )
GLM_VAR( GlmUnsignedLong, GMatReadFloat, 0x102ae42c )
GLM_VAR( unsigned short, GMatReadWord, 0x102ae868 )
GLM_VAR( unsigned char, GMatReadByte, 0x102ae434 )
static GlmUnsignedLong MatReadDword( IFileRead* File )
{
	return File->FileRead( &GMatReadDword(), 4 ) ? GMatReadDword() : 0;
}
static unsigned short MatReadWord( IFileRead* File )
{
	return File->FileRead( &GMatReadWord(), 2 ) ? GMatReadWord() : 0;
}
static unsigned char MatReadByte( IFileRead* File )
{
	return File->FileRead( &GMatReadByte(), 1 ) ? GMatReadByte() : 0;
}

// Count reference pointers more, pointing at nothing (stock 0x100c6540, FEntRefArray::Add of
// GlmEntityTemplates.cpp).
static void MatAddRefPtrs( TDatArray<CRefPtr>& Array, GlmUnsignedLong Count )
{
	GlmUnsignedLong First = Array.AddUninitialized( Count );
	for( GlmUnsignedLong i=First; i<First+Count; i++ )
		::new( &Array.mData[i], GlmPlacement ) CRefPtr( (RObject*)0 );
}

//
// The materials (the object's attribute MaterialCount of them). Version 2: per material a header of 32 bytes
// (name index, a dword, priority byte, record count byte, first record word, 20 bytes unused), then the records,
// 320 bytes each (flags, source and destination blend words, five colours, vertex and pixel shader name indices, 28
// bytes unused, eight stages of 32 bytes: flags, texture name index, colour and alpha operations, a byte of the
// texture coordinate source (index in its low nibble), 15 bytes unused). Version 1: headers of 64 bytes (name,
// flags with the priority in the top nibble, stage count and first stage words, blends, colours, a dword, vertex
// shader, 20 bytes), then stages of 32 bytes (texture name, flags, colour and alpha operations, 16 bytes), into one
// record. (Stock 0x100c6d00.)
//
bool RGemMaterialsData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version>GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Count = Attrs->AttrGetInt( Attrs->AttrFind( "MaterialCount", 0 ), 0 );
	Attrs->AttrGetInt( Attrs->AttrFind( "LevelCount", 0 ), 0 );
	if( !Count )
		return true;
	if( Version<2 )
	{
		LOG_Logf( (char*)"Found old version 1 materials object; converting..." );
		MatAddRefPtrs( mMaterials, Count );
		for( GlmUnsignedLong i=0; i<Count; i++ )
		{
			RGemMaterialsMat* Material = new RGemMaterialsMat;
			mMaterials.mData[i].Set( Material );
			Material->mIndex = i;
			RGemMaterialsMat::SRecord* Record = Material->mRecords.mData;
			Material->mName = MatReadDword( File );
			Material->mRetailUnknown20 = 0;
			Record->mFlags = MatReadDword( File );
			Material->mPriority = Record->mFlags >> 28;
			Record->mFlags &= 0x0fffffff;
			GlmUnsignedLong StageCount = MatReadWord( File );
			GlmUnsignedLong FirstStage = MatReadWord( File );
			Record->mSrcBlend = MatReadWord( File );
			Record->mDstBlend = MatReadWord( File );
			for( int c=0; c<5; c++ )
				Record->mColors[c] = MatReadDword( File );
			File->FileRead( &GMatReadFloat(), 4 );
			Record->mVertexShader = MatReadDword( File );
			Record->mPixelShader = GlmUnsignedLong( 0 );
			for( int j=0; j<5; j++ )
				MatReadDword( File );
			if( StageCount )
			{
				GlmUnsignedLong Position = File->FileTell();
				File->FileSeek( (FirstStage + Count*2) * 32 );
				CGemMaterialStage* Stage = Record->mStages;
				for( GlmUnsignedLong s=0; s<StageCount; s++, Stage++ )
				{
					Stage->mTextureName = MatReadDword( File );
					Stage->mFlags = MatReadDword( File );
					if( Stage->mFlags )
						Stage->mFlags = 2;
					Stage->mColorOp = MatReadDword( File );
					GlmUnsignedLong AlphaOp = MatReadDword( File );
					Stage->mTexCoordIndex = 0;
					Stage->mTexCoordAutoGen = 0;
					Stage->mAlphaOp = AlphaOp;
					for( int j=0; j<4; j++ )
						MatReadDword( File );
				}
				File->FileSeek( Position );
			}
		}
		return true;
	}
	MatAddRefPtrs( mMaterials, Count );
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		RGemMaterialsMat* Material = new RGemMaterialsMat;
		mMaterials.mData[i].Set( Material );
		Material->mIndex = i;
		Material->mName = MatReadDword( File );
		Material->mRetailUnknown20 = MatReadDword( File );
		Material->mPriority = MatReadByte( File );
		GlmUnsignedLong RecordCount = MatReadByte( File );
		GlmUnsignedLong FirstRecord = MatReadWord( File );
		for( int j=0; j<5; j++ )
			MatReadDword( File );
		if( !RecordCount )
			continue;
		if( Material->mRecords.mCount<RecordCount )
			Material->mRecords.Add( RecordCount - Material->mRecords.mCount );		// (stock 0x1009f7d0)
		GlmUnsignedLong Position = File->FileTell();
		File->FileSeek( (Count + FirstRecord*10) * 32 );
		for( GlmUnsignedLong r=0; r<RecordCount; r++ )
		{
			RGemMaterialsMat::SRecord* Record = &Material->mRecords.mData[r];
			Record->mFlags = MatReadDword( File );
			Record->mSrcBlend = MatReadWord( File );
			Record->mDstBlend = MatReadWord( File );
			for( int c=0; c<5; c++ )
				Record->mColors[c] = MatReadDword( File );
			Record->mVertexShader = MatReadDword( File );
			Record->mPixelShader = MatReadDword( File );
			for( int j=0; j<7; j++ )
				MatReadDword( File );
			for( int s=0; s<8; s++ )
			{
				CGemMaterialStage* Stage = &Record->mStages[s];
				Stage->mFlags = MatReadDword( File );
				Stage->mTextureName = MatReadDword( File );
				Stage->mColorOp = MatReadDword( File );
				Stage->mAlphaOp = MatReadDword( File );
				unsigned char Source = MatReadByte( File );
				Stage->mTexCoordIndex = Source & 0xf;
				Stage->mTexCoordAutoGen = Source >> 4;
				for( int j=0; j<15; j++ )
					MatReadByte( File );
			}
		}
		File->FileSeek( Position );
	}
	return true;
}
GLM_HOOK_SYM( 0x100c6d00, "?GemObjDataLoad@RGemMaterialsData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// A value written from a temporary, as the stock code writes them.
template<class T> static inline void MatWrite( IFileWrite* File, T Value, GlmUnsignedLong Size )
{
	File->FileWrite( &Value, Size );
}

//
// Version 2 of GemObjDataLoad's format: the headers (a material is made for an empty entry), then every material's
// records; the names' places noted in the fixups. Nothing at all (not even the fixups' end) when there are no
// materials. (Stock 0x100c9630, the editor's.)
//
bool RGemMaterialsData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Count = Attrs->AttrGetInt( Attrs->AttrFind( "MaterialCount", 0 ), 0 );
	Attrs->AttrGetInt( Attrs->AttrFind( "LevelCount", 0 ), 0 );
	if( !Count )
		return true;
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	GlmUnsignedLong FirstRecord = 0;
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		if( !GlmCast<RGemMaterialsMat>( mMaterials.mData[i].mLink->mObject ) )
			mMaterials.mData[i].Set( new RGemMaterialsMat );
		RGemMaterialsMat* Material = GlmCast<RGemMaterialsMat>( mMaterials.mData[i].mLink->mObject );
		Fixups->FixupAddNames( File->FileTell(), 1 );
		MatWrite<GlmUnsignedLong>( File, Material->mName.mIndex, 4 );
		MatWrite<GlmUnsignedLong>( File, Material->mRetailUnknown20, 4 );
		MatWrite<unsigned char>( File, (unsigned char)Material->mPriority, 1 );
		MatWrite<unsigned char>( File, (unsigned char)Material->mRecords.mCount, 1 );
		MatWrite<GlmUnsignedLong>( File, FirstRecord, 2 );
		FirstRecord += Material->mRecords.mCount;
		for( int j=0; j<5; j++ )
			MatWrite<GlmUnsignedLong>( File, 0, 4 );
	}
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		RGemMaterialsMat* Material = GlmCast<RGemMaterialsMat>( mMaterials.mData[i].mLink->mObject );
		for( GlmUnsignedLong r=0; r<Material->mRecords.mCount; r++ )
		{
			RGemMaterialsMat::SRecord* Record = &Material->mRecords.mData[r];
			MatWrite<GlmUnsignedLong>( File, Record->mFlags, 4 );
			MatWrite<GlmUnsignedLong>( File, Record->mSrcBlend, 2 );
			MatWrite<GlmUnsignedLong>( File, Record->mDstBlend, 2 );
			for( int c=0; c<5; c++ )
				MatWrite<GlmUnsignedLong>( File, Record->mColors[c], 4 );
			Fixups->FixupAddNames( File->FileTell(), 2 );
			MatWrite<GlmUnsignedLong>( File, Record->mVertexShader.mIndex, 4 );
			MatWrite<GlmUnsignedLong>( File, Record->mPixelShader.mIndex, 4 );
			for( int j=0; j<7; j++ )
				MatWrite<GlmUnsignedLong>( File, 0, 4 );
			for( int s=0; s<8; s++ )
			{
				CGemMaterialStage* Stage = &Record->mStages[s];
				MatWrite<GlmUnsignedLong>( File, Stage->mFlags, 4 );
				Fixups->FixupAddNames( File->FileTell(), 1 );
				MatWrite<GlmUnsignedLong>( File, Stage->mTextureName.mIndex, 4 );
				MatWrite<GlmUnsignedLong>( File, Stage->mColorOp, 4 );
				MatWrite<GlmUnsignedLong>( File, Stage->mAlphaOp, 4 );
				MatWrite<unsigned char>( File, (unsigned char)((Stage->mTexCoordIndex & 0xf) | (Stage->mTexCoordAutoGen << 4)), 1 );
				for( int j=0; j<15; j++ )
					MatWrite<unsigned char>( File, 0, 1 );
			}
		}
	}
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x100c9630, "?GemObjDataSave@RGemMaterialsData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
