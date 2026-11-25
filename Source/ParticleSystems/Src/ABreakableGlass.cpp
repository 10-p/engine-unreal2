#include "ParticleSystems.h"

/*-----------------------------------------------------------------------------
	The breaking glass of the retail Unreal II: GlassMover, the pane, and
	BreakableGlass, the particle generator that turns the pane's polygons
	into falling shards. XMP has neither; this is written from the stock
	ParticleSystems.dll.
-----------------------------------------------------------------------------*/

//------------------------------------------------------------------------------
void ABreakableGlass::Init( AGlassMover* M )
{
	guard(ABreakableGlass::Init);
	NOTE(debugf(TEXT("(%s)ABreakableGlass::Init( %s )"), GetFullName(), M ? M->GetFullName() : TEXT("None") ));

	if( !M || !M->Brush || !M->Brush->Polys )
		return;

	s_Mover				= M;
	MaxDepth			= M->MaxDepth;
	StasisTimeFactor	= M->StasisTimeFactor;
	MaxStasisTime		= M->MaxStasisTime;
	TriangulateProb		= M->TriangulateProb;
	MinBreakSizeSq		= M->MinBreakSizeSq;
	Radius				= M->Radius;
	for( INT i=0; i<ARRAY_COUNT(NearDistSquared); i++ )
		NearDistSquared[i] = s_Mover->NearDistSquared[i];

	TriTemp		= CastChecked<UTriangleParticleTemplate>(StaticConstructObject( UTriangleParticleTemplate::StaticClass(), this ));
	PointTemp	= CastChecked<UPointParticleTemplate>(StaticConstructObject( UPointParticleTemplate::StaticClass(), this ));

	UPerParticleGravity*	Gravity			= CastChecked<UPerParticleGravity>(StaticConstructObject( UPerParticleGravity::StaticClass(), this ));
	UGeometryCollider*		Collider		= CastChecked<UGeometryCollider>(StaticConstructObject( UGeometryCollider::StaticClass(), this ));
	UGlassCollider*			GlassCollider	= CastChecked<UGlassCollider>(StaticConstructObject( UGlassCollider::StaticClass(), this ));
	UFadeOutForce*			Fade			= CastChecked<UFadeOutForce>(StaticConstructObject( UFadeOutForce::StaticClass(), this ));
	UTriangleForce*			TriForce		= NULL;

	AddTemplate( TriTemp );
	AddTemplate( PointTemp );

	AddForce( Gravity );

	Collider->AddTemplate( PointTemp );
	AddForce( Collider );

	Fade->AddTemplate( TriTemp );
	AddForce( Fade );

	// The triangle force (the template adds it) stays off while the shards are made.
	for( INT i=0; i<Forces.Num(); i++ )
	{
		if( Forces(i)->IsA(UTriangleForce::StaticClass()) )
		{
			TriForce = Cast<UTriangleForce>(Forces(i));
			RemoveForce( TriForce );
			TriForce->RemoveTemplate( TriTemp, 0 );
			break;
		}
	}

	TriTemp->InitialRadius		= FRange(Radius,Radius);
	TriTemp->InitialAlpha		= FRange(0.3f,0.3f);
	TriTemp->InitialEnergy		= FRange(0.f,5.f);
	TriTemp->bEqualateral		= false;
	TriTemp->InitialLifeSpan	= FRange(3.f,4.f);

	PointTemp->Color			= FColor(255,255,255,255);
	PointTemp->InitialLifeSpan	= FRange(2.5f,3.5f);

	Collider->Elasticity		= FRange(0.7f,0.85f);
	Gravity->Gravity			= FRange(900.f,1100.f);
	Fade->FadeTime				= FRange(1.f,1.f);

	// Shards from every visible polygon of the pane.
	UModel* Brush = M->Brush;
	Coords = M->ToWorld();
	for( INT i=0; i<Brush->Polys->Element.Num(); i++ )
	{
		FPoly& Poly = Brush->Polys->Element(i);
		if( !(Poly.PolyFlags & PF_Invisible) )
			TriangulatePoly( Poly.Vertex, Poly.NumVertices, MaxDepth );
	}

	TriForce->AddTemplate( TriTemp );
	AddForce( TriForce );

	GlassCollider->AddTemplate( TriTemp );
	if( TriTemp->AdditionalParticles )
		GlassCollider->AddTemplate( TriTemp->AdditionalParticles );
	AddForce( GlassCollider );

	// The pane itself goes to its second key (out of the way).
	M->SetLocation( M->KeyPos[1] );

	unguard;
}

//------------------------------------------------------------------------------
void ABreakableGlass::CreateShard( FVector& A, FVector& B, FVector& C )
{
	guard(ABreakableGlass::CreateShard);

	UTriangleParticle* Shard = ParticleCastChecked<UTriangleParticle>(TriTemp->GetParticle());
	Shard->Location		= A;
	Shard->P1->Location	= B;
	Shard->P2->Location	= C;

	Shard->StasisTimer		+= CalcStasisTime( Shard );
	Shard->P1->StasisTimer	+= CalcStasisTime( Shard );
	Shard->P2->StasisTimer	+= CalcStasisTime( Shard );

	// Glass dust.
	for( INT i=0; i<5; i++ )
	{
		UPointParticle* Dust = ParticleCastChecked<UPointParticle>(PointTemp->GetParticle());
		FLOAT Pct = appFrand();
		Dust->Location = A + (B - A) * Pct + (C - A) * (1.f - Pct);
		Dust->Velocity = VRand() * 5.f;
	}

	unguard;
}

//------------------------------------------------------------------------------
void ABreakableGlass::Triangulate( FVector& A, FVector& B, FVector& C, INT Depth )
{
	guard(ABreakableGlass::Triangulate);

	FVector Center = (A + B + C) / 3.f;
	if( !NearHitLocation( Center, Depth ) )
	{
		CreateShard( A, B, C );
		return;
	}

	if( Depth!=1 && appFrand() < TriangulateProb )
		Triangulate1( A, B, C, Depth );
	else
		Triangulate2( A, B, C, Depth );

	unguard;
}

//------------------------------------------------------------------------------
void ABreakableGlass::Triangulate1( FVector& A, FVector& B, FVector& C, INT Depth )
{
	guard(ABreakableGlass::Triangulate1);

	FVector Center = (A + B + C) / 3.f;

	if( --Depth < 1 )
	{
		CreateShard( Center, A, B );
		CreateShard( Center, B, C );
		CreateShard( Center, C, A );
	}
	else
	{
		Triangulate( Center, A, B, Depth );
		Triangulate( Center, B, C, Depth );
		Triangulate( Center, C, A, Depth );
	}

	unguard;
}

//------------------------------------------------------------------------------
void ABreakableGlass::Triangulate2( FVector& A, FVector& B, FVector& C, INT Depth )
{
	guard(ABreakableGlass::Triangulate2);

	FVector AB = (A + B) / 2.f;
	FVector BC = (B + C) / 2.f;
	FVector CA = (A + C) / 2.f;

	if( --Depth < 1 )
	{
		CreateShard( A, AB, CA );
		CreateShard( B, BC, AB );
		CreateShard( C, CA, BC );
		CreateShard( AB, BC, CA );
	}
	else
	{
		Triangulate( A, AB, CA, Depth );
		Triangulate( B, BC, AB, Depth );
		Triangulate( C, CA, BC, Depth );
		Triangulate( AB, BC, CA, Depth );
	}

	unguard;
}

//------------------------------------------------------------------------------
void ABreakableGlass::TriangulatePoly( FVector* Pts, INT NumPts, INT Depth )
{
	guard(ABreakableGlass::TriangulatePoly);

	static FVector Verts[32];

	for( INT i=0; i<NumPts; i++ )
		Verts[i] = Pts[i].TransformPointBy( Coords );

	for( INT i=2; i<NumPts; i++ )
		Triangulate2( Verts[0], Verts[i-1], Verts[i], Depth );

	unguard;
}

//------------------------------------------------------------------------------
// One triangle of TriangulatePlane's tiling.
static void PlaneShard( ABreakableGlass* Glass, const FVector& A, const FVector& B, const FVector& C )
{
	UTriangleParticle* Shard = ParticleCastChecked<UTriangleParticle>(Glass->TriTemp->GetParticle());

	Shard->Velocity		= FVector(0,0,0);
	Shard->P1->Velocity	= FVector(0,0,0);
	Shard->P2->Velocity	= FVector(0,0,0);

	Shard->Location		= A;
	Shard->P1->Location	= B;
	Shard->P2->Location	= C;

	Shard->StasisTimer		+= Glass->CalcStasisTime( Shard );
	Shard->P1->StasisTimer	+= Shard->StasisTimer;
	Shard->P2->StasisTimer	+= Shard->StasisTimer;
}

//------------------------------------------------------------------------------
// Tiles the four-sided pane Pts with triangles of side Radius*sqrt(3). (Nothing in the stock DLL calls this.)
void ABreakableGlass::TriangulatePlane( FVector* Pts )
{
	guard(ABreakableGlass::TriangulatePlane);

	FLOAT Height	= Radius * 1.5f;
	FLOAT Width		= Radius * appSqrt(3.0);

	FVector P0 = Pts[0].TransformPointBy( Coords );
	FVector P1 = Pts[1].TransformPointBy( Coords );
	FVector P2 = Pts[2].TransformPointBy( Coords );
	FVector P3 = Pts[3].TransformPointBy( Coords );

	FVector AcrossAll	= P1 - P0;
	FVector UpAll		= P3 - P0;

	INT NumAcross	= (INT)(AcrossAll.Size() / Width);
	INT NumUp		= (INT)(UpAll.Size() / Height);

	FVector Across	= AcrossAll.SafeNormal() * Width;
	FVector Up		= UpAll.SafeNormal() * Height;

	FVector HalfAcross	= Across / 2.f;
	FVector HalfUp		= Up / 2.f;

	// Centre the tiling on the pane.
	FVector AcrossOffset	= ((AcrossAll - Across * NumAcross) + HalfAcross) / 2.f;
	FVector UpOffset		= (UpAll - Up * NumUp) / 2.f;

	UBOOL bEven = 0;
	FVector RowStart = P0 + AcrossOffset + UpOffset;
	for( INT iUp=0; iUp<NumUp; iUp++ )
	{
		bEven = !bEven;
		FVector P = RowStart;
		for( INT iAcross=0; iAcross<NumAcross; iAcross++ )
		{
			if( !bEven )
			{
				PlaneShard( this, P + Up, P + HalfAcross, P - HalfAcross );
				PlaneShard( this, P + HalfAcross, P + Up, P + Up + Across );
			}
			else
			{
				PlaneShard( this, P, P + Up + HalfAcross, P + Up - HalfAcross );
				PlaneShard( this, P, P + Across, P + HalfAcross + Up );
			}
			P += Across;
		}
		RowStart += Up;
	}

	unguard;
}

//------------------------------------------------------------------------------
// A shard that hit something breaks once more, if it is big enough. (GlassCollider's script has the call in
// comments: "Doesn't seem to be working correctly.")
void ABreakableGlass::CollisionNotify( UTriangleParticle* Particle, FVector HitLocation, FVector HitNormal )
{
	guard(ABreakableGlass::CollisionNotify);

	FLOAT Side1Sq = (Particle->P1->Location - Particle->Location).SizeSquared();
	FLOAT Side2Sq = (Particle->P2->Location - Particle->Location).SizeSquared();

	if( Side1Sq > MinBreakSizeSq && Side2Sq > MinBreakSizeSq )
	{
		UTriangleForce* TriForce = NULL;
		for( INT i=0; i<Forces.Num(); i++ )
		{
			if( Forces(i)->IsA(UTriangleForce::StaticClass()) )
			{
				TriForce = Cast<UTriangleForce>(Forces(i));
				RemoveForce( TriForce );
				TriForce->RemoveTemplate( TriTemp, 0 );
				break;
			}
		}

		Triangulate1( Particle->Location, Particle->P1->Location, Particle->P2->Location, 1 );

		Particle->LifeSpan		= 0.f;
		Particle->P1->LifeSpan	= 0.f;
		Particle->P2->LifeSpan	= 0.f;

		TriForce->AddTemplate( TriTemp );
		AddForce( TriForce );
	}

	unguard;
}

//------------------------------------------------------------------------------
void ABreakableGlass::execInit( FFrame& Stack, RESULT_DECL )
{
	guard(ABreakableGlass::execInit);

	P_GET_OBJECT(AGlassMover,M);
	P_FINISH;

	Init( M );

	unguardexec;
}

IMPLEMENT_CLASS(ABreakableGlass);

// The retail AMover does not override AddMyMarker (the stock Engine.dll exports none: its table has AActor's
// there), but Engine's AMover.h declares XMP's override, so AGlassMover's table asks for a function Engine.dll
// does not have. It gets AActor's, as in the stock DLL.
// !!Take this out when AMover.h leaves AddMyMarker out of the retail build.
// (Retail/AMover.h, which the retail build reads, no longer declares it: the name is probably asked for by nothing.)
#if U2_STOCK_ABI
#pragma comment(linker, "/alternatename:?AddMyMarker@AMover@@UAEXPAVAActor@@@Z=?AddMyMarker@AActor@@UAEXPAV1@@Z")
#endif
IMPLEMENT_CLASS(AGlassMover);
IMPLEMENT_CLASS(AGlassFog);
IMPLEMENT_CLASS(UGlassCollider);
