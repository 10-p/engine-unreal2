
static TArray<UDestroyOnDamage*> Instances;

UDestroyOnDamage();
void Destroy();
void Notify( FVector Origin, FLOAT DamageRadius, UClass* DamageType );

static void StaticNotify( ULevel* Level, FVector Origin, FLOAT DamageRadius, UClass* DamageType );

