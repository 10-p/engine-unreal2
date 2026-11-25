/*=============================================================================
	GlmTriangles.cpp: Golem's triangles (part 4 of the rewrite): the
	triangles of a model in levels of detail (RGemTriangles, its data and
	RGemTrianglesData::CTriLevel, which the engine renders through the
	IEntModelLevel/Tris/Prims/Links interfaces), the old separate objects of
	a level's primitives and links (RGemTriPrims, RGemTriLinks: read into
	level 0 by data versions below 3, then renamed DELETE_ME_), and the
	level-of-detail information (RGemLodInfo). Written from the stock
	GlmLib.dll; each function names the stock function it is.

	The data of triangles, version 3 (every model file of the game): for each
	of LevelCount levels a header of 80 bytes (the triangle count twice,
	VertexCount, PointCount, NormalCount, the detail (float), the counts of
	batches, commands, indices, link points, link edges, link triangles and
	connects, the point and normal evaluation styles (a byte each), 26
	bytes of 0), then those arrays in that order.

	Not written: the level-of-detail computation (RGemLodInfoData::Construct,
	Imprint and their helpers, CTriLevel::LevelBuildTriLinks/TriPrims): the
	editor's, not reached; the editor's dialog classes (stock 0x101025c0).
=============================================================================*/

#include "GlmModelPrivate.h"

namespace GLM
{

typedef RGemTrianglesData::CTriLevel CTriLevel;

/*-----------------------------------------------------------------------------
	Out-of-line copies the stock compiler made in the part's range.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x10101850, GlmCast<RGemTrianglesData> )
GLM_HOOK( 0x101027e0, GlmCast<RGemTriPrimsData> )
GLM_HOOK( 0x10102800, GlmCast<RGemTriLinksData> )
GLM_HOOK( 0x101048a0, GlmCast<RGemTriPrims> )
GLM_HOOK( 0x101048c0, GlmCast<RGemTriLinks> )
GLM_HOOK( 0x100ff4e0, TDatArray<CTriLevel>::Add )

GLM_HOOK( 0x100fb100, FModelArray<0x3c>::Fit )
GLM_HOOK( 0x100fb210, FModelArray<0x20>::Fit )
GLM_HOOK( 0x100fb320, FModelArray<8>::Fit )
GLM_HOOK( 0x100fb390, FModelArray<8>::Add )
GLM_HOOK( 0x100fb430, FModelArray<0x20>::Fit )
GLM_HOOK( 0x100fb4a0, FModelArray<0x20>::Add )
GLM_HOOK( 0x100fdf80, FModelArray<0x20>::Destroy )
GLM_HOOK( 0x100fe010, FModelArray<8>::Destroy )
GLM_HOOK( 0x100fe4f0, FModelRecord<RGemLodInfoData::SPoint>::Destroy )
GLM_HOOK( 0x100fe550, FModelRecord<RGemLodInfoData::SCollapse>::Destroy )
GLM_HOOK( 0x100fefa0, FModelRecord<RGemLodInfoData::SReorder>::Destroy )
GLM_HOOK( 0x100ff620, FModelArrayOf<RGemLodInfoData::SPoint>::Construct )
GLM_HOOK( 0x100ff910, FModelArrayOf<RGemLodInfoData::SCollapse>::Construct )
GLM_HOOK( 0x100ffbb0, TDatArray<RGemLodInfoData::SCollapse>::Add )
GLM_HOOK( 0x10100200, TDatArray<RGemLodInfoData::SPoint>::Remove )
GLM_HOOK( 0x10100280, TDatArray<RGemLodInfoData::SCollapse>::Remove )
GLM_HOOK( 0x101007b0, FModelArrayOf<RGemLodInfoData::SPoint>::Destroy )
GLM_HOOK( 0x10100820, FModelArrayOf<RGemLodInfoData::SCollapse>::Destroy )

/*-----------------------------------------------------------------------------
	RGemTrianglesData::CTriLevel.
-----------------------------------------------------------------------------*/

// (Stock 0x1009b660: the counts are left as the memory has them.)
CTriLevel::CTriLevel()
:	mPointEvalStyle( 0 ), mNormalEvalStyle( 0 )
{
}
GLM_HOOK_SYM( 0x1009b660, "??0CTriLevel@RGemTrianglesData@GLM@@QAE@XZ" )

// (Stock 0x1009b760.)
CTriLevel::~CTriLevel()
{
}
GLM_HOOK_SYM( 0x1009b760, "??1CTriLevel@RGemTrianglesData@GLM@@QAE@XZ" )

// (Stocks 0x10094840-0x100949e0, in the order of the interfaces' slots.)
GlmUnsignedLong CTriLevel::LevelGetIndex()			{ return mIndex; }
float CTriLevel::LevelGetDetail()					{ return mDetail; }
GlmUnsignedLong CTriLevel::LevelGetVertexCount()		{ return mVertexCount; }
GlmUnsignedLong CTriLevel::LevelGetPointCount()		{ return mPointCount; }
GlmUnsignedLong CTriLevel::LevelGetNormalCount()		{ return mNormalCount; }
GlmUnsignedLong CTriLevel::LevelGetPointEvalStyle()	{ return mPointEvalStyle; }
GlmUnsignedLong CTriLevel::LevelGetNormalEvalStyle()	{ return mNormalEvalStyle; }
IEntModelTris* CTriLevel::LevelGetTris()			{ return mTris.mCount ? (IEntModelTris*)this : 0; }
IEntModelPrims* CTriLevel::LevelGetPrims()			{ return mBatches.mCount ? (IEntModelPrims*)this : 0; }
IEntModelLinks* CTriLevel::LevelGetLinks()			{ return mLinkPoints.mCount ? (IEntModelLinks*)this : 0; }
GlmUnsignedLong CTriLevel::TrisGetTriangleCount()		{ return mTris.mCount; }
SEntModelTrisTri* CTriLevel::TrisGetTriangles()		{ return mTris.mCount ? mTris.mData : 0; }
GlmUnsignedLong CTriLevel::PrimsGetBatchCount()		{ return mBatches.mCount; }
SEntModelPrimsBatch* CTriLevel::PrimsGetBatches()	{ return mBatches.mCount ? mBatches.mData : 0; }
GlmUnsignedLong CTriLevel::PrimsGetCommandCount()		{ return mCommands.mCount; }
SEntModelPrimsCommand* CTriLevel::PrimsGetCommands()	{ return mCommands.mCount ? mCommands.mData : 0; }
GlmUnsignedLong CTriLevel::PrimsGetIndexCount()		{ return mIndices.mCount; }
unsigned short* CTriLevel::PrimsGetIndices()		{ return mIndices.mCount ? mIndices.mData : 0; }
GlmUnsignedLong CTriLevel::LinksGetPointCount()		{ return mLinkPoints.mCount; }
SEntModelLinksPoint* CTriLevel::LinksGetPoints()	{ return mLinkPoints.mCount ? mLinkPoints.mData : 0; }
GlmUnsignedLong CTriLevel::LinksGetEdgeCount()		{ return mLinkEdges.mCount; }
SEntModelLinksEdge* CTriLevel::LinksGetEdges()		{ return mLinkEdges.mCount ? mLinkEdges.mData : 0; }
GlmUnsignedLong CTriLevel::LinksGetTriCount()			{ return mLinkTris.mCount; }
SEntModelLinksTri* CTriLevel::LinksGetTris()		{ return mLinkTris.mCount ? mLinkTris.mData : 0; }
GlmUnsignedLong CTriLevel::LinksGetConnectCount()		{ return mLinkConnects.mCount; }
unsigned short* CTriLevel::LinksGetConnects()		{ return mLinkConnects.mCount ? mLinkConnects.mData : 0; }
GLM_HOOK_SYM( 0x10094840, "?LevelGetIndex@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094850, "?LevelGetDetail@CTriLevel@RGemTrianglesData@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x10094860, "?LevelGetVertexCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094870, "?LevelGetPointCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094880, "?LevelGetNormalCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094890, "?LevelGetPointEvalStyle@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100948a0, "?LevelGetNormalEvalStyle@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100948b0, "?LevelGetTris@CTriLevel@RGemTrianglesData@GLM@@UAEPAVIEntModelTris@3@XZ" )
GLM_HOOK_SYM( 0x100948c0, "?LevelGetPrims@CTriLevel@RGemTrianglesData@GLM@@UAEPAVIEntModelPrims@3@XZ" )
GLM_HOOK_SYM( 0x100948d0, "?LevelGetLinks@CTriLevel@RGemTrianglesData@GLM@@UAEPAVIEntModelLinks@3@XZ" )
GLM_HOOK_SYM( 0x100948e0, "?TrisGetTriangleCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100948f0, "?TrisGetTriangles@CTriLevel@RGemTrianglesData@GLM@@UAEPAUSEntModelTrisTri@3@XZ" )
GLM_HOOK_SYM( 0x10094900, "?PrimsGetBatchCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094910, "?PrimsGetBatches@CTriLevel@RGemTrianglesData@GLM@@UAEPAUSEntModelPrimsBatch@3@XZ" )
GLM_HOOK_SYM( 0x10094920, "?PrimsGetCommandCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094930, "?PrimsGetCommands@CTriLevel@RGemTrianglesData@GLM@@UAEPAUSEntModelPrimsCommand@3@XZ" )
GLM_HOOK_SYM( 0x10094940, "?PrimsGetIndexCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094950, "?PrimsGetIndices@CTriLevel@RGemTrianglesData@GLM@@UAEPAGXZ" )
GLM_HOOK_SYM( 0x10094960, "?LinksGetPointCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094970, "?LinksGetPoints@CTriLevel@RGemTrianglesData@GLM@@UAEPAUSEntModelLinksPoint@3@XZ" )
GLM_HOOK_SYM( 0x10094980, "?LinksGetEdgeCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x10094990, "?LinksGetEdges@CTriLevel@RGemTrianglesData@GLM@@UAEPAUSEntModelLinksEdge@3@XZ" )
GLM_HOOK_SYM( 0x100949a0, "?LinksGetTriCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100949b0, "?LinksGetTris@CTriLevel@RGemTrianglesData@GLM@@UAEPAUSEntModelLinksTri@3@XZ" )
GLM_HOOK_SYM( 0x100949d0, "?LinksGetConnectCount@CTriLevel@RGemTrianglesData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100949e0, "?LinksGetConnects@CTriLevel@RGemTrianglesData@GLM@@UAEPAGXZ" )

/*-----------------------------------------------------------------------------
	RGemTrianglesData.
-----------------------------------------------------------------------------*/

// (Stock 0x100a16e0.)
RGemTrianglesData::RGemTrianglesData()
{
}
GLM_HOOK_SYM( 0x100a16e0, "??0RGemTrianglesData@GLM@@QAE@XZ" )

// (Stock 0x100a1730.)
RGemTrianglesData::~RGemTrianglesData()
{
}
GLM_HOOK_SYM( 0x100a1730, "??1RGemTrianglesData@GLM@@UAE@XZ" )

// (Stock 0x100fcf10.)
void RGemTrianglesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 3;
}
GLM_HOOK( 0x100fcf10, RGemTrianglesData::StaticClassInit )

//
// Version 3: the levels, each its header and arrays (see the top). Below 3: one level, from TriCount triangles in
// the data (version 1: after MaterialCount dwords not used) and the object's TriPrims and TriLinks objects, which
// are then renamed DELETE_ME_<name>; the attributes of the old form are taken off the object. (Stock 0x101057a0.)
//
bool RGemTrianglesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version>GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	if( Version<3 )
	{
		GlmUnsignedLong TriCount = GemModelAttrInt( Attrs, "TriCount" );
		if( Version<2 )
			for( GlmUnsignedLong n=GemModelAttrInt( Attrs, "MaterialCount" ); n; n-- )
				File->FileRead( &GGemModelReadDword(), 4 );
		mLevels.Add( 1 );
		mLevels.mData->mIndex = 0;
		mLevels.mData->mDetail = 1.f;
		mLevels.mData->mVertexCount = GemModelAttrInt( Attrs, "VertexCount" );
		mLevels.mData->mPointCount = GemModelAttrInt( Attrs, "PointCount" );
		mLevels.mData->mNormalCount = GemModelAttrInt( Attrs, "NormalCount" );
		if( TriCount )
		{
			mLevels.mData->mTris.AddUninitialized( TriCount );
			File->FileRead( mLevels.mData->mTris.mData, TriCount*sizeof(SEntModelTrisTri) );
		}
		if( RGemTriPrims* Prims = GlmCast<RGemTriPrims>( Attrs->AttrGetObject( Attrs->AttrFind( "TriPrims", 0 ), 0 ) ) )
		{
			if( RGemTriPrimsData* Data = GlmCast<RGemTriPrimsData>( Prims->GemObjGetData( false ) ) )
			{
				mLevels.mData->mBatches = Data->mBatches;
				mLevels.mData->mCommands = Data->mCommands;
				mLevels.mData->mIndices = Data->mIndices;
			}
			CDatString Name;
			Name.Printf( (char*)"DELETE_ME_%s", Prims->GemItemGetName() );
			Prims->GemItemSetName( CGemRefString( *Name ) );
		}
		if( RGemTriLinks* Links = GlmCast<RGemTriLinks>( Attrs->AttrGetObject( Attrs->AttrFind( "TriLinks", 0 ), 0 ) ) )
		{
			if( RGemTriLinksData* Data = GlmCast<RGemTriLinksData>( Links->GemObjGetData( false ) ) )
			{
				mLevels.mData->mLinkPoints = Data->mPoints;
				mLevels.mData->mLinkEdges = Data->mEdges;
				mLevels.mData->mLinkTris = Data->mTris;
				mLevels.mData->mLinkConnects = Data->mConnects;
			}
			CDatString Name;
			Name.Printf( (char*)"DELETE_ME_%s", Links->GemItemGetName() );
			Links->GemItemSetName( CGemRefString( *Name ) );
		}
		static const char* const Old[] = { "TriPrims", "TriLinks", "TriCount", "VertexCount", "PointCount", "NormalCount" };
		for( GlmUnsignedLong i=0; i<6; i++ )
			if( GlmUnsignedLong Attr = Attrs->AttrFind( Old[i], 0 ) )
				Attrs->AttrRemove( Attr );
		GemModelDataObject( this )->GemObjSetModified();
		return true;
	}
	GlmUnsignedLong LevelCount = GemModelAttrInt( Attrs, "LevelCount" );
	if( LevelCount )
	{
		mLevels.Add( LevelCount );
		for( GlmUnsignedLong i=0; i<LevelCount; i++ )
		{
			CTriLevel& Level = mLevels.mData[i];
			Level.mIndex = i;
			File->FileRead( &GGemModelReadDword(), 4 );
			GlmUnsignedLong TriCount = GemModelReadDword( File );
			Level.mVertexCount = GemModelReadDword( File );
			Level.mPointCount = GemModelReadDword( File );
			Level.mNormalCount = GemModelReadDword( File );
			Level.mDetail = GemModelReadFloat( File, 0.f );
			GlmUnsignedLong BatchCount = GemModelReadDword( File );
			GlmUnsignedLong CommandCount = GemModelReadDword( File );
			GlmUnsignedLong IndexCount = GemModelReadDword( File );
			GlmUnsignedLong PointCount = GemModelReadDword( File );
			GlmUnsignedLong EdgeCount = GemModelReadDword( File );
			GlmUnsignedLong LinkTriCount = GemModelReadDword( File );
			GlmUnsignedLong ConnectCount = GemModelReadDword( File );
			Level.mPointEvalStyle = GemModelReadByte( File );
			Level.mNormalEvalStyle = GemModelReadByte( File );
			for( GlmUnsignedLong n=26; n; n-- )
				File->FileRead( &GGemModelReadByte(), 1 );
			if( TriCount )
			{
				Level.mTris.AddUninitialized( TriCount );
				File->FileRead( Level.mTris.mData, TriCount*sizeof(SEntModelTrisTri) );
			}
			if( BatchCount )
			{
				Level.mBatches.AddUninitialized( BatchCount );
				File->FileRead( Level.mBatches.mData, BatchCount*sizeof(SEntModelPrimsBatch) );
			}
			if( CommandCount )
			{
				Level.mCommands.AddUninitialized( CommandCount );
				File->FileRead( Level.mCommands.mData, CommandCount*sizeof(SEntModelPrimsCommand) );
			}
			if( IndexCount )
			{
				Level.mIndices.AddUninitialized( IndexCount );
				File->FileRead( Level.mIndices.mData, IndexCount*sizeof(unsigned short) );
			}
			if( PointCount )
			{
				Level.mLinkPoints.AddUninitialized( PointCount );
				File->FileRead( Level.mLinkPoints.mData, PointCount*sizeof(SEntModelLinksPoint) );
			}
			if( EdgeCount )
			{
				Level.mLinkEdges.AddUninitialized( EdgeCount );
				File->FileRead( Level.mLinkEdges.mData, EdgeCount*sizeof(SEntModelLinksEdge) );
			}
			if( LinkTriCount )
			{
				Level.mLinkTris.AddUninitialized( LinkTriCount );
				File->FileRead( Level.mLinkTris.mData, LinkTriCount*sizeof(SEntModelLinksTri) );
			}
			if( ConnectCount )
			{
				Level.mLinkConnects.AddUninitialized( ConnectCount );
				File->FileRead( Level.mLinkConnects.mData, ConnectCount*sizeof(unsigned short) );
			}
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x101057a0, "?GemObjDataLoad@RGemTrianglesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// Version 3 (see the top); the data has no names or objects in it. (Stock 0x10104560.)
bool RGemTrianglesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	GlmUnsignedLong LevelCount = GemModelAttrInt( Attrs, "LevelCount" );
	for( GlmUnsignedLong i=0; i<LevelCount; i++ )
	{
		CTriLevel& Level = mLevels.mData[i];
		GlmUnsignedLong Counts[] =
		{
			Level.mTris.mCount, Level.mTris.mCount, Level.mVertexCount, Level.mPointCount, Level.mNormalCount, 0,
			Level.mBatches.mCount, Level.mCommands.mCount, Level.mIndices.mCount, Level.mLinkPoints.mCount,
			Level.mLinkEdges.mCount, Level.mLinkTris.mCount, Level.mLinkConnects.mCount
		};
		for( GlmUnsignedLong k=0; k<13; k++ )
			File->FileWrite( k==5 ? (const void*)&Level.mDetail : (const void*)&Counts[k], 4 );
		unsigned char Byte = (unsigned char)Level.mPointEvalStyle;
		File->FileWrite( &Byte, 1 );
		Byte = (unsigned char)Level.mNormalEvalStyle;
		File->FileWrite( &Byte, 1 );
		for( GlmUnsignedLong n=26; n; n-- )
		{
			Byte = 0;
			File->FileWrite( &Byte, 1 );
		}
		if( Level.mTris.mCount )
			File->FileWrite( Level.mTris.mData, Level.mTris.mCount*sizeof(SEntModelTrisTri) );
		if( Level.mBatches.mCount )
			File->FileWrite( Level.mBatches.mData, Level.mBatches.mCount*sizeof(SEntModelPrimsBatch) );
		if( Level.mCommands.mCount )
			File->FileWrite( Level.mCommands.mData, Level.mCommands.mCount*sizeof(SEntModelPrimsCommand) );
		if( Level.mIndices.mCount )
			File->FileWrite( Level.mIndices.mData, Level.mIndices.mCount*sizeof(unsigned short) );
		if( Level.mLinkPoints.mCount )
			File->FileWrite( Level.mLinkPoints.mData, Level.mLinkPoints.mCount*sizeof(SEntModelLinksPoint) );
		if( Level.mLinkEdges.mCount )
			File->FileWrite( Level.mLinkEdges.mData, Level.mLinkEdges.mCount*sizeof(SEntModelLinksEdge) );
		if( Level.mLinkTris.mCount )
			File->FileWrite( Level.mLinkTris.mData, Level.mLinkTris.mCount*sizeof(SEntModelLinksTri) );
		if( Level.mLinkConnects.mCount )
			File->FileWrite( Level.mLinkConnects.mData, Level.mLinkConnects.mCount*sizeof(unsigned short) );
	}
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x10104560, "?GemObjDataSave@RGemTrianglesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemTriangles.
-----------------------------------------------------------------------------*/

RGemTrianglesBase::RGemTrianglesBase()
{
}

RGemTrianglesBase::~RGemTrianglesBase()
{
}

RGemTriangles::RGemTriangles()
{
}

// (Stock 0x10094750.)
RGemTriangles::~RGemTriangles()
{
}
GLM_HOOK_SYM( 0x10094750, "??1RGemTriangles@GLM@@UAE@XZ" )

// (Stock 0x10102630.)
void RGemTriangles::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemTriangles";
	StaticGetClass()->mDataClass = RGemTrianglesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x93;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Triangles";
	StaticGetClass()->mDescription = "These objects contain raw triangles which refer to a given material\nindex and three vertex indices.\n";
}
GLM_HOOK( 0x10102630, RGemTriangles::StaticClassInit )

// (Stock 0x100fce60.)
void RGemTriangles::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "LevelCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "MaterialCount", IGemAttrTable::ATTR_Int, 0x10 );
}
GLM_HOOK_SYM( 0x100fce60, "?GemObjInitAttributes@RGemTriangles@GLM@@UAEXXZ" )

// LevelCount is the data's. (Stock 0x101026a0.)
bool RGemTriangles::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	if( RGemTrianglesData* Data = GlmCast<RGemTrianglesData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "LevelCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mLevels.mCount );
	}
	return true;
}
GLM_HOOK_SYM( 0x101026a0, "?GemObjAttributeGet@RGemTriangles@GLM@@UAE_NK@Z" )

// (Stock 0x100fae50; the editor's, not reached.)
GlmUnsignedLong RGemTriangles::GemObjGetEditDialogClassCount()
{
	return 1;
}

// (Stock 0x100fae60.)
const char* RGemTriangles::GemObjGetEditDialogName( GlmUnsignedLong Index )
{
	return Index ? 0 : "Triangles";
}
GLM_HOOK_SYM( 0x100fae60, "?GemObjGetEditDialogName@RGemTriangles@GLM@@UAEPBDK@Z" )

// (Stock 0x10102710.)
GlmUnsignedLong RGemTriangles::TrisGetLevelCount()
{
	RGemTrianglesData* Data = GlmCast<RGemTrianglesData>( GemObjGetData( false ) );
	return Data ? Data->mLevels.mCount : 0;
}
GLM_HOOK_SYM( 0x10102710, "?TrisGetLevelCount@RGemTriangles@GLM@@UAEKXZ" )

// (Stock 0x10102730.)
IEntModelLevel* RGemTriangles::TrisGetLevel( GlmUnsignedLong Index )
{
	RGemTrianglesData* Data = GlmCast<RGemTrianglesData>( GemObjGetData( false ) );
	if( Data && Index<Data->mLevels.mCount )
		return &Data->mLevels.mData[Index];
	return 0;
}
GLM_HOOK_SYM( 0x10102730, "?TrisGetLevel@RGemTriangles@GLM@@UAEPAVIEntModelLevel@2@K@Z" )

// The last level whose detail is at least Detail; the first when none is. (Stock 0x10102770.)
IEntModelLevel* RGemTriangles::TrisGetLevelForDetail( float Detail )
{
	RGemTrianglesData* Data = GlmCast<RGemTrianglesData>( GemObjGetData( false ) );
	if( !Data || !Data->mLevels.mCount )
		return 0;
	CTriLevel* Found = 0;
	for( GlmUnsignedLong i=0; i<Data->mLevels.mCount; i++ )
		if( Detail<=Data->mLevels.mData[i].mDetail )	// (as the stock x87 compare: not taken when either is NaN)
			Found = &Data->mLevels.mData[i];
	return Found ? Found : Data->mLevels.mData;
}
GLM_HOOK_SYM( 0x10102770, "?TrisGetLevelForDetail@RGemTriangles@GLM@@UAEPAVIEntModelLevel@2@M@Z" )

/*-----------------------------------------------------------------------------
	RGemTriPrims and its data.
-----------------------------------------------------------------------------*/

RGemTriPrims::RGemTriPrims()
{
}

// (Stock 0x100fa840.)
RGemTriPrims::~RGemTriPrims()
{
}
GLM_HOOK_SYM( 0x100fa840, "??1RGemTriPrims@GLM@@UAE@XZ" )
GLM_HOOK( 0x100fa880, FModelDeleter<RGemTriPrims>::Delete )

// (Stock 0x10102860.)
RGemObjectClass* RGemTriPrims::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemTriPrims", RGemObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObject::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x10102860, RGemTriPrims::StaticGetClass )

// (Stock 0x101048e0.)
RClass* RGemTriPrims::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x101048e0, "?GetClass@RGemTriPrims@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100fbda0.)
RGemTriPrims* RGemTriPrims::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemTriPrims) );
	memset( Memory, 0, sizeof(RGemTriPrims) );
	return Memory ? GlmConstruct<RGemTriPrims>( Memory ) : 0;
}
GLM_HOOK( 0x100fbda0, RGemTriPrims::StaticNew )

// (Stock 0x101018f0.)
void RGemTriPrims::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemTriPrims";
	StaticGetClass()->mDataClass = RGemTriPrimsData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x94;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Triangle Rendering Primitives - OBSOLETE / DELETE IF INDICATED";
	StaticGetClass()->mDescription = "These objects contain triangle primitives sorted into material batches\nfor optimized rendering.  This information is typically generated from\nthe raw triangles of a Triangles object.\n";
}
GLM_HOOK( 0x101018f0, RGemTriPrims::StaticClassInit )

// (Stock 0x100fbe10.)
void RGemTriPrims::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "BatchCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "CommandCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "IndexCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100fbe10, "?GemObjInitAttributes@RGemTriPrims@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x10102a80.)
bool RGemTriPrims::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	if( RGemTriPrimsData* Data = GlmCast<RGemTriPrimsData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "BatchCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mBatches.mCount );
		else if( Attr==Attrs->AttrFind( "CommandCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mCommands.mCount );
		else if( Attr==Attrs->AttrFind( "IndexCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mIndices.mCount );
	}
	return true;
}
GLM_HOOK_SYM( 0x10102a80, "?GemObjAttributeGet@RGemTriPrims@GLM@@UAE_NK@Z" )

// (Stock 0x100fe600.)
RGemTriPrimsData::RGemTriPrimsData()
{
}
GLM_HOOK_SYM( 0x100fe600, "??0RGemTriPrimsData@GLM@@QAE@XZ" )

// (Stock 0x100fe670.)
RGemTriPrimsData::~RGemTriPrimsData()
{
}
GLM_HOOK_SYM( 0x100fe670, "??1RGemTriPrimsData@GLM@@UAE@XZ" )
GLM_HOOK( 0x100fe710, FModelDeleter<RGemTriPrimsData>::Delete )

// (Inline in StaticGetClass.)
void RGemTriPrimsData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}

// (Stock 0x10101890.)
RGemObjectDataClass* RGemTriPrimsData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemTriPrimsData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x10101890, RGemTriPrimsData::StaticGetClass )

// (Stock 0x101028b0.)
RClass* RGemTriPrimsData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x101028b0, "?GetClass@RGemTriPrimsData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100ffe00.)
RGemTriPrimsData* RGemTriPrimsData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemTriPrimsData) );
	memset( Memory, 0, sizeof(RGemTriPrimsData) );
	return Memory ? GlmConstruct<RGemTriPrimsData>( Memory ) : 0;
}
GLM_HOOK( 0x100ffe00, RGemTriPrimsData::StaticNew )

// BatchCount batches, CommandCount commands, IndexCount indices. (Stock 0x101028c0.)
bool RGemTriPrimsData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong BatchCount = GemModelAttrInt( Attrs, "BatchCount" );
	GlmUnsignedLong CommandCount = GemModelAttrInt( Attrs, "CommandCount" );
	GlmUnsignedLong IndexCount = GemModelAttrInt( Attrs, "IndexCount" );
	if( BatchCount )
	{
		mBatches.AddUninitialized( BatchCount );
		File->FileRead( mBatches.mData, BatchCount*sizeof(SEntModelPrimsBatch) );
	}
	if( CommandCount )
	{
		mCommands.AddUninitialized( CommandCount );
		File->FileRead( mCommands.mData, CommandCount*sizeof(SEntModelPrimsCommand) );
	}
	if( IndexCount )
	{
		mIndices.AddUninitialized( IndexCount );
		File->FileRead( mIndices.mData, IndexCount*sizeof(unsigned short) );
	}
	return true;
}
GLM_HOOK_SYM( 0x101028c0, "?GemObjDataLoad@RGemTriPrimsData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x101029c0.)
bool RGemTriPrimsData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong BatchCount = GemModelAttrInt( Attrs, "BatchCount" );
	GlmUnsignedLong CommandCount = GemModelAttrInt( Attrs, "CommandCount" );
	GlmUnsignedLong IndexCount = GemModelAttrInt( Attrs, "IndexCount" );
	if( BatchCount )
		File->FileWrite( mBatches.mData, BatchCount*sizeof(SEntModelPrimsBatch) );
	if( CommandCount )
		File->FileWrite( mCommands.mData, CommandCount*sizeof(SEntModelPrimsCommand) );
	if( IndexCount )
		File->FileWrite( mIndices.mData, IndexCount*sizeof(unsigned short) );
	return true;
}
GLM_HOOK_SYM( 0x101029c0, "?GemObjDataSave@RGemTriPrimsData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemTriLinks and its data.
-----------------------------------------------------------------------------*/

RGemTriLinks::RGemTriLinks()
{
}

// (Stock 0x100fa9b0.)
RGemTriLinks::~RGemTriLinks()
{
}
GLM_HOOK_SYM( 0x100fa9b0, "??1RGemTriLinks@GLM@@UAE@XZ" )
GLM_HOOK( 0x100fa9f0, FModelDeleter<RGemTriLinks>::Delete )

// (Stock 0x10102b20.)
RGemObjectClass* RGemTriLinks::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemTriLinks", RGemObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObject::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x10102b20, RGemTriLinks::StaticGetClass )

// (Stock 0x101048f0.)
RClass* RGemTriLinks::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x101048f0, "?GetClass@RGemTriLinks@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100fbf10.)
RGemTriLinks* RGemTriLinks::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemTriLinks) );
	memset( Memory, 0, sizeof(RGemTriLinks) );
	return Memory ? GlmConstruct<RGemTriLinks>( Memory ) : 0;
}
GLM_HOOK( 0x100fbf10, RGemTriLinks::StaticNew )

// (Stock 0x101019c0.)
void RGemTriLinks::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemTriLinks";
	StaticGetClass()->mDataClass = RGemTriLinksData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x95;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Triangle Adjacency Links - OBSOLETE / DELETE IF INDICATED";
	StaticGetClass()->mDescription = "These objects contain triangle adjacency information for a variety of\nuses.  The adjacency information identifies which vertices are connected\nto which triangles via shared edges, and so forth.  This information is\ntypically generated from the raw triangles of a Triangles object, along\nwith the point indices used by the vertices in a Vertices object.\n";
}
GLM_HOOK( 0x101019c0, RGemTriLinks::StaticClassInit )

// (Stock 0x100fbf80.)
void RGemTriLinks::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "PointCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "EdgeCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "TriCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "ConnectCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100fbf80, "?GemObjInitAttributes@RGemTriLinks@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x10102dc0.)
bool RGemTriLinks::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	if( RGemTriLinksData* Data = GlmCast<RGemTriLinksData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "PointCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mPoints.mCount );
		else if( Attr==Attrs->AttrFind( "EdgeCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mEdges.mCount );
		else if( Attr==Attrs->AttrFind( "TriCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mTris.mCount );
		else if( Attr==Attrs->AttrFind( "ConnectCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mConnects.mCount );
	}
	return true;
}
GLM_HOOK_SYM( 0x10102dc0, "?GemObjAttributeGet@RGemTriLinks@GLM@@UAE_NK@Z" )

// (Stock 0x100fe770.)
RGemTriLinksData::RGemTriLinksData()
{
}
GLM_HOOK_SYM( 0x100fe770, "??0RGemTriLinksData@GLM@@QAE@XZ" )

// (Stock 0x100fe7f0.)
RGemTriLinksData::~RGemTriLinksData()
{
}
GLM_HOOK_SYM( 0x100fe7f0, "??1RGemTriLinksData@GLM@@UAE@XZ" )
GLM_HOOK( 0x100fe8a0, FModelDeleter<RGemTriLinksData>::Delete )

// (Inline in StaticGetClass.)
void RGemTriLinksData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}

// (Stock 0x10101960.)
RGemObjectDataClass* RGemTriLinksData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemTriLinksData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x10101960, RGemTriLinksData::StaticGetClass )

// (Stock 0x10102b70.)
RClass* RGemTriLinksData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x10102b70, "?GetClass@RGemTriLinksData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100ffe60.)
RGemTriLinksData* RGemTriLinksData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemTriLinksData) );
	memset( Memory, 0, sizeof(RGemTriLinksData) );
	return Memory ? GlmConstruct<RGemTriLinksData>( Memory ) : 0;
}
GLM_HOOK( 0x100ffe60, RGemTriLinksData::StaticNew )

// PointCount points, EdgeCount edges, TriCount triangles, ConnectCount connects. (Stock 0x10102b80.)
bool RGemTriLinksData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong PointCount = GemModelAttrInt( Attrs, "PointCount" );
	GlmUnsignedLong EdgeCount = GemModelAttrInt( Attrs, "EdgeCount" );
	GlmUnsignedLong TriCount = GemModelAttrInt( Attrs, "TriCount" );
	GlmUnsignedLong ConnectCount = GemModelAttrInt( Attrs, "ConnectCount" );
	if( PointCount )
	{
		mPoints.AddUninitialized( PointCount );
		File->FileRead( mPoints.mData, PointCount*sizeof(SEntModelLinksPoint) );
	}
	if( EdgeCount )
	{
		mEdges.AddUninitialized( EdgeCount );
		File->FileRead( mEdges.mData, EdgeCount*sizeof(SEntModelLinksEdge) );
	}
	if( TriCount )
	{
		mTris.AddUninitialized( TriCount );
		File->FileRead( mTris.mData, TriCount*sizeof(SEntModelLinksTri) );
	}
	if( ConnectCount )
	{
		mConnects.AddUninitialized( ConnectCount );
		File->FileRead( mConnects.mData, ConnectCount*sizeof(unsigned short) );
	}
	return true;
}
GLM_HOOK_SYM( 0x10102b80, "?GemObjDataLoad@RGemTriLinksData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x10102cc0.)
bool RGemTriLinksData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong PointCount = GemModelAttrInt( Attrs, "PointCount" );
	GlmUnsignedLong EdgeCount = GemModelAttrInt( Attrs, "EdgeCount" );
	GlmUnsignedLong TriCount = GemModelAttrInt( Attrs, "TriCount" );
	GlmUnsignedLong ConnectCount = GemModelAttrInt( Attrs, "ConnectCount" );
	if( PointCount )
		File->FileWrite( mPoints.mData, PointCount*sizeof(SEntModelLinksPoint) );
	if( EdgeCount )
		File->FileWrite( mEdges.mData, EdgeCount*sizeof(SEntModelLinksEdge) );
	if( TriCount )
		File->FileWrite( mTris.mData, TriCount*sizeof(SEntModelLinksTri) );
	if( ConnectCount )
		File->FileWrite( mConnects.mData, ConnectCount*sizeof(unsigned short) );
	return true;
}
GLM_HOOK_SYM( 0x10102cc0, "?GemObjDataSave@RGemTriLinksData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemLodInfo and its data.
-----------------------------------------------------------------------------*/

RGemLodInfo::RGemLodInfo()
{
}

// (Stock 0x100fab20.)
RGemLodInfo::~RGemLodInfo()
{
}
GLM_HOOK_SYM( 0x100fab20, "??1RGemLodInfo@GLM@@UAE@XZ" )
GLM_HOOK( 0x100fab60, FModelDeleter<RGemLodInfo>::Delete )

// (Stock 0x10102e80.)
RGemObjectClass* RGemLodInfo::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemLodInfo", RGemObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObject::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x10102e80, RGemLodInfo::StaticGetClass )

// (Stock 0x10104900.)
RClass* RGemLodInfo::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x10104900, "?GetClass@RGemLodInfo@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100fc0d0.)
RGemLodInfo* RGemLodInfo::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemLodInfo) );
	memset( Memory, 0, sizeof(RGemLodInfo) );
	return Memory ? GlmConstruct<RGemLodInfo>( Memory ) : 0;
}
GLM_HOOK( 0x100fc0d0, RGemLodInfo::StaticNew )

// (Stock 0x10102510.)
void RGemLodInfo::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemLodInfo";
	StaticGetClass()->mDataClass = RGemLodInfoData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x9e;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Level-of-Detail Information";
	StaticGetClass()->mDescription = "These objects contain triangle Level-of-Detail (LOD) reduction information\nin the form of a \"progressive mesh\" capable of choosing its triangle count\nat will.  This data is constructed from the vertices and triangles used by a\nModel object.  Once the data is present, the LOD information can be used to\nreorder the vertices for LOD compatibility, and then create new reduced\ntriangle sets for lower detail levels.\n";
}
GLM_HOOK( 0x10102510, RGemLodInfo::StaticClassInit )

// (Stock 0x100fcc20.)
void RGemLodInfo::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "LodCollapseCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "LodTriCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "LodVertexCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "LodPointCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "LodNormalCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "SourceModel", IGemAttrTable::ATTR_Object, 0x10 );
}
GLM_HOOK_SYM( 0x100fcc20, "?GemObjInitAttributes@RGemLodInfo@GLM@@UAEXXZ" )

// (Stock 0x10100970.)
RGemLodInfoData::RGemLodInfoData()
{
}
GLM_HOOK_SYM( 0x10100970, "??0RGemLodInfoData@GLM@@QAE@XZ" )

// (Stock 0x10100a50.)
RGemLodInfoData::~RGemLodInfoData()
{
}
GLM_HOOK_SYM( 0x10100a50, "??1RGemLodInfoData@GLM@@UAE@XZ" )
GLM_HOOK( 0x10100bd0, FModelDeleter<RGemLodInfoData>::Delete )

// (Stock 0x100fce00.)
void RGemLodInfoData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100fce00, RGemLodInfoData::StaticClassInit )

// (Stock 0x10101a30.)
RGemObjectDataClass* RGemLodInfoData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemLodInfoData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x10101a30, RGemLodInfoData::StaticGetClass )

// (Stock 0x10102ed0.)
RClass* RGemLodInfoData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x10102ed0, "?GetClass@RGemLodInfoData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x101017f0.)
RGemLodInfoData* RGemLodInfoData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemLodInfoData) );
	memset( Memory, 0, sizeof(RGemLodInfoData) );
	return Memory ? GlmConstruct<RGemLodInfoData>( Memory ) : 0;
}
GLM_HOOK( 0x101017f0, RGemLodInfoData::StaticNew )

//
// LodTriCount 8-byte records; LodCollapseCount collapses, each two arrays of dwords with their counts (the second
// first); LodVertexCount, LodPointCount, LodNormalCount dwords (the new order). (Stock 0x10103a60.)
//
bool RGemLodInfoData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong TriCount = GemModelAttrInt( Attrs, "LodTriCount" );
	GlmUnsignedLong CollapseCount = GemModelAttrInt( Attrs, "LodCollapseCount" );
	GlmUnsignedLong VertexCount = GemModelAttrInt( Attrs, "LodVertexCount" );
	GlmUnsignedLong PointCount = GemModelAttrInt( Attrs, "LodPointCount" );
	GlmUnsignedLong NormalCount = GemModelAttrInt( Attrs, "LodNormalCount" );
	if( TriCount )
	{
		mTris.AddUninitialized( TriCount );
		File->FileRead( mTris.mData, TriCount*8 );
	}
	if( CollapseCount )
	{
		mCollapses.Add( CollapseCount );
		for( GlmUnsignedLong i=0; i<CollapseCount; i++ )
		{
			SCollapse& Collapse = mCollapses.mData[i];
			if( File->FileRead( &GGemModelReadDword(), 4 ) )
				if( GlmUnsignedLong Count = GGemModelReadDword() )
				{
					Collapse.mRetailUnknown10.AddUninitialized( Count );
					File->FileRead( Collapse.mRetailUnknown10.mData, Count*4 );
				}
			if( File->FileRead( &GGemModelReadDword(), 4 ) )
				if( GlmUnsignedLong Count = GGemModelReadDword() )
				{
					Collapse.mRetailUnknown00.AddUninitialized( Count );
					File->FileRead( Collapse.mRetailUnknown00.mData, Count*4 );
				}
		}
	}
	if( VertexCount )
	{
		mReorder.mVertices.AddUninitialized( VertexCount );
		File->FileRead( mReorder.mVertices.mData, VertexCount*4 );
	}
	if( PointCount )
	{
		mReorder.mPoints.AddUninitialized( PointCount );
		File->FileRead( mReorder.mPoints.mData, PointCount*4 );
	}
	if( NormalCount )
	{
		mReorder.mNormals.AddUninitialized( NormalCount );
		File->FileRead( mReorder.mNormals.mData, NormalCount*4 );
	}
	return true;
}
GLM_HOOK_SYM( 0x10103a60, "?GemObjDataLoad@RGemLodInfoData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x10103c90.)
bool RGemLodInfoData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong TriCount = GemModelAttrInt( Attrs, "LodTriCount" );
	GlmUnsignedLong CollapseCount = GemModelAttrInt( Attrs, "LodCollapseCount" );
	GlmUnsignedLong VertexCount = GemModelAttrInt( Attrs, "LodVertexCount" );
	GlmUnsignedLong PointCount = GemModelAttrInt( Attrs, "LodPointCount" );
	GlmUnsignedLong NormalCount = GemModelAttrInt( Attrs, "LodNormalCount" );
	if( TriCount )
		File->FileWrite( mTris.mData, TriCount*8 );
	for( GlmUnsignedLong i=0; i<CollapseCount; i++ )
	{
		SCollapse& Collapse = mCollapses.mData[i];
		GlmUnsignedLong Count = Collapse.mRetailUnknown10.mCount;
		File->FileWrite( &Count, 4 );
		if( Count )
			File->FileWrite( Collapse.mRetailUnknown10.mData, Count*4 );
		Count = Collapse.mRetailUnknown00.mCount;
		File->FileWrite( &Count, 4 );
		if( Count )
			File->FileWrite( Collapse.mRetailUnknown00.mData, Count*4 );
	}
	if( VertexCount )
		File->FileWrite( mReorder.mVertices.mData, VertexCount*4 );
	if( PointCount )
		File->FileWrite( mReorder.mPoints.mData, PointCount*4 );
	if( NormalCount )
		File->FileWrite( mReorder.mNormals.mData, NormalCount*4 );
	return true;
}
GLM_HOOK_SYM( 0x10103c90, "?GemObjDataSave@RGemLodInfoData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
