// The glass a GlassMover breaks into (retail Unreal II only: XMP has no BreakableGlass).
// Written from the stock ParticleSystems.dll.

void Init( AGlassMover* M );

// Whether P is near where the glass was hit, for a triangle Depth levels from the last, and how long a shard
// stays in the pane. (Inline, as in the retail game: its DLL exports their function names' texts. Their bodies
// are at the end of UnParticles.h, where UParticle is known.)
inline bool NearHitLocation( FVector& P, INT Depth );
inline FLOAT CalcStasisTime( UParticle* Particle );

// Split the triangle A,B,C: around its centre (1), by the middles of its sides (2), or as chance has it.
void Triangulate( FVector& A, FVector& B, FVector& C, INT Depth );
void Triangulate1( FVector& A, FVector& B, FVector& C, INT Depth );
void Triangulate2( FVector& A, FVector& B, FVector& C, INT Depth );
void TriangulatePoly( FVector* Pts, INT NumPts, INT Depth );
void TriangulatePlane( FVector* Pts );
void CreateShard( FVector& A, FVector& B, FVector& C );

void CollisionNotify( class UTriangleParticle* Particle, FVector HitLocation, FVector HitNormal );
