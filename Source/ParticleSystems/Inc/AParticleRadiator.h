
void ParticleTick( FLOAT DeltaSeconds, FVector& Location, FRotator& Rotation, FLOAT AdditionalStasisTime=0.f );

FLOAT GetVolume()
{
    UClient* C=GetLevel()->Engine->Client;
#if U2_RETAIL
    // (Stock 0x1000dc30: the density times the float 1/255, passed to appBlend as a float.)
    return C ? appBlend( MinVolume, Volume, PSRound( (FLOAT)(C->ParticleDensity) * (1.f/255.f) ) ) * VolumeScale : Volume;
#else
    return C ? appBlend( MinVolume, Volume, (FLOAT)(C->ParticleDensity) / 255.f ) * VolumeScale : Volume;
#endif
}

