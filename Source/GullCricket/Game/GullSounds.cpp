#include "Game/GullSounds.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

void UGullSounds::Load(UObject* InWorldContext)
{
	WorldContext = InWorldContext;
	for (const TCHAR* Name : { TEXT("BatClean"), TEXT("BatEdge"), TEXT("Bounce"), TEXT("Net"), TEXT("Stumps"), TEXT("Catch"), TEXT("Throw"), TEXT("Click"), TEXT("Coin"), TEXT("Applause"), TEXT("Crowd") })
	{
		Sounds.Add(Name, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/S_%s.S_%s"), Name, Name)));
	}
	if (USoundWave* Murmur = Cast<USoundWave>(Sounds.FindRef(TEXT("Crowd"))))
	{
		Murmur->bLooping = true;
	}
	SetEnabled(bEnabled);
}

void UGullSounds::SetEnabled(bool bOn)
{
	bEnabled = bOn;
	if (!bOn)
	{
		for (UAudioComponent* Playing : { Crowd.Get(), Applause.Get() })
		{
			if (Playing)
			{
				Playing->Stop();
			}
		}
		Crowd = nullptr;
		Applause = nullptr;
	}
	else if (!Crowd && WorldContext.IsValid())
	{
		if (USoundBase* Murmur = Sounds.FindRef(TEXT("Crowd")))
		{
			Crowd = UGameplayStatics::SpawnSound2D(WorldContext.Get(), Murmur, 0.16f, 0.95f, 0.f, nullptr, false, false);
		}
	}
}

void UGullSounds::Play(const TCHAR* Name, float Volume, float PitchSpread)
{
	USoundBase* Sound = Sounds.FindRef(Name);
	if (bEnabled && Sound && WorldContext.IsValid())
	{
		UGameplayStatics::PlaySound2D(WorldContext.Get(), Sound, Volume, 1.f + FMath::FRandRange(-PitchSpread, PitchSpread));
	}
}

void UGullSounds::Bat(bool bClean)
{
	Play(bClean ? TEXT("BatClean") : TEXT("BatEdge"), bClean ? 1.f : 0.7f);
}

void UGullSounds::Bounce(float Speed)
{
	Play(TEXT("Bounce"), FMath::Clamp(Speed / 2200.f, 0.08f, 0.8f), 0.1f);
}

void UGullSounds::Net()
{
	Play(TEXT("Net"), 0.8f, 0.1f);
}

void UGullSounds::Stumps()
{
	Play(TEXT("Stumps"));
}

void UGullSounds::Hands()
{
	Play(TEXT("Catch"), 0.7f);
}

void UGullSounds::Throw()
{
	Play(TEXT("Throw"), 0.5f);
}

void UGullSounds::Click()
{
	Play(TEXT("Click"), 0.5f, 0.f);
}

void UGullSounds::Coin()
{
	Play(TEXT("Coin"), 0.6f, 0.f);
}

void UGullSounds::Cheer(float Seconds, float Volume)
{
	USoundBase* Clapping = Sounds.FindRef(TEXT("Applause"));
	if (!bEnabled || !Clapping || !WorldContext.IsValid())
	{
		return;
	}
	if (Applause)
	{
		Applause->FadeOut(0.2f, 0.f);
	}
	// Start part way in, where the clapping is already going.
	Applause = UGameplayStatics::SpawnSound2D(WorldContext.Get(), Clapping, Volume, 1.f, 2.f);
	if (Applause)
	{
		Applause->FadeOut(Seconds, 0.f);
	}
}
