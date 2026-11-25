/*=============================================================================
	UnScriptedLight.cpp: the retail Unreal II's scripted lights (AScriptedLight,
	Legend's): a light whose brightness and colour follow a script of letters,
	each letter one of the 26 entries of ScriptedLightData. Written from the
	stock Engine.dll, where this file is the first one linked (0x10301000).
=============================================================================*/

#include "EnginePrivate.h"

IMPLEMENT_CLASS(AScriptedLight);

// Stock 0x10301000.
void AScriptedLight::SL_Reset()
{
	SL_Initialized = 0;
	SL_TweenColor = FVector(0.f,0.f,0.f);
	SL_BrightnessRate = 0.f;
	SL_Index = 0;
	SL_Duration = 0.f;
	SL_TweenTime = 0.f;
	SL_Countdown = 0.f;
	SL_TweenBrightness = 0.f;
	SL_DesiredBrightness = 0;
	SL_DesiredColor = FVector(0.f,0.f,0.f);
	SL_ColorRate = FVector(0.f,0.f,0.f);
}

// Stock 0x10301120: the entry a letter of the script names ('A' the first), the script read round and round.
INT AScriptedLight::GetIndexFromString( INT Index, const FString& Script )
{
	guard(AScriptedLight::GetIndexFromString);
	return (*Script)[Index % Script.Len()] - 'A';
	unguard;
}

// Stock 0x10301280: one step of the light's script. The script starts LightScriptTimeOffset seconds in; each
// entry tweens to its brightness and colour in TweenToTime and holds them for Duration. The ramp scripts play
// once first (LightScriptRampUp) or last (LightScriptRampDown, which turns the light off at its end). A change
// makes the light's render data be rebuilt.
void AScriptedLight::SL_Tick( FLOAT DeltaTime )
{
	guard(AScriptedLight::SL_Tick);
	if( LightType == LT_None )
		return;
	if( bReset )
	{
		SL_Reset();
		bReset = 0;
	}
	FString* Script = &LightScript;
	if( !LightScript.Len() )
		return;
	FLOAT Countdown = SL_Countdown - DeltaTime;
	SL_Countdown = Countdown;
	if( Countdown >= 0.f )
		return;

	if( !SL_Initialized )
	{
		SL_Countdown = LightScriptTimeOffset;
		if( SL_RampingUp && LightScriptRampUp.Len() <= SL_Index )
			SL_RampingUp = 0;
		if( !SL_RampingDown || SL_Index < LightScriptRampDown.Len() )
		{
			INT Pick = 0;
			if( SL_RampingUp )
				Script = &LightScriptRampUp;
			else if( SL_RampingDown )
				Script = &LightScriptRampDown;
			else if( bRandomizeScript )
				Pick = appRand();
			INT i = GetIndexFromString( Pick, *Script );
			// (26 is one past the table, as in the stock code.)
			if( i < 0 )
				i = 0;
			else if( i > 25 )
				i = 26;
			if( ScriptedLightData[i].TweenToTime == 0.f )
			{
				SL_TweenBrightness = ScriptedLightData[i].Brightness;
				SL_TweenColor = FGetHSV( ScriptedLightData[i].Hue, ScriptedLightData[i].Saturation, 255 );
				SL_DesiredBrightness = (BYTE)SL_TweenBrightness;
				FLOAT Brightness = SL_TweenBrightness * (1.f/255.f);
				SL_DesiredColor = SL_TweenColor;
				SL_Brightness = Brightness;
				ScaleGlow = Brightness;
				SL_Duration = ScriptedLightData[i].Duration;
				SL_Index++;
				SL_Color = SL_TweenColor;
				SL_Initialized = 1;
			}
			else
			{
				SL_TweenColor = SL_Color;
				SL_TweenBrightness = LightBrightness;
				SL_Initialized = 1;
			}
		}
		else
		{
			SL_RampingDown = 0;
			SL_Brightness = 0.f;
			ScaleGlow = 0.f;
		}
	}
	else
	{
		if( DeltaTime <= 0.f )
			SL_Color = SL_TweenColor;
		else
		{
			SL_Duration -= DeltaTime;
			if( SL_Duration <= 0.f )
			{
				INT Count = Script->Len();
				while( SL_Duration <= 0.f && Count-- > 0 )
				{
					if( SL_RampingUp && LightScriptRampUp.Len() <= SL_Index )
						SL_RampingUp = 0;
					if( SL_RampingDown && LightScriptRampDown.Len() <= SL_Index )
					{
						SL_RampingDown = 0;
						LightType = LT_None;
						SL_Brightness = 0.f;
						ScaleGlow = 0.f;
						goto Changed;
					}
					INT Pick;
					FString* Next;
					if( SL_RampingUp )
					{
						Pick = SL_Index++;
						Next = &LightScriptRampUp;
					}
					else if( SL_RampingDown )
					{
						Pick = SL_Index++;
						Next = &LightScriptRampDown;
					}
					else
					{
						if( bRandomizeScript )
							Pick = appRand();
						else
							Pick = SL_Index++;
						Next = &LightScript;
					}
					INT i = GetIndexFromString( Pick, *Next );
					if( i < 0 )
						i = 0;
					else if( i > 25 )
						i = 26;
					FScriptedLightInfo& Info = ScriptedLightData[i];
					SL_DesiredBrightness = Info.Brightness;
					SL_DesiredColor = FGetHSV( Info.Hue, Info.Saturation, 255 );
					SL_BrightnessRate = (Info.TweenToTime != 0.f) ? ((FLOAT)SL_DesiredBrightness - SL_TweenBrightness) / Info.TweenToTime : 0.f;
					SL_ColorRate = (Info.TweenToTime != 0.f) ? (SL_DesiredColor - SL_TweenColor) / Info.TweenToTime : FVector(0.f,0.f,0.f);
					SL_Duration += Info.TweenToTime + Info.Duration;
					SL_TweenTime = Info.TweenToTime;
					if( Info.TweenToTime + Info.Duration == 0.f )
					{
						SL_TweenColor = SL_DesiredColor;
						SL_TweenBrightness = SL_DesiredBrightness;
					}
				}
			}
			SL_TweenBrightness += DeltaTime * SL_BrightnessRate;
			SL_TweenColor.X += DeltaTime * SL_ColorRate.X;
			SL_TweenColor.Y += DeltaTime * SL_ColorRate.Y;
			SL_TweenColor.Z += DeltaTime * SL_ColorRate.Z;
			SL_TweenTime -= DeltaTime;
			if( SL_TweenTime <= 0.f )
			{
				SL_ColorRate = FVector(0.f,0.f,0.f);
				SL_TweenColor = SL_DesiredColor;
				SL_TweenBrightness = SL_DesiredBrightness;
				SL_BrightnessRate = 0.f;
			}
			SL_Color = SL_TweenColor;
		}
		FLOAT Brightness = SL_TweenBrightness * (1.f/255.f);
		SL_Brightness = Brightness;
		ScaleGlow = Brightness;
	}

Changed:
	if
	(	Abs(SL_Brightness - SL_LastBrightness) >= 1e-5f
	||	Abs(SL_Color.X - SL_LastColor.X) >= 1e-5f
	||	Abs(SL_Color.Y - SL_LastColor.Y) >= 1e-5f
	||	Abs(SL_Color.Z - SL_LastColor.Z) >= 1e-5f
	)
	{
		LightTag++;
		bLightChanged = 1;
	}
	SL_LastBrightness = SL_Brightness;
	SL_LastColor = SL_Color;
	unguard;
}
