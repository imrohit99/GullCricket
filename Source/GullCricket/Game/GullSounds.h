#pragma once

#include "CoreMinimal.h"
#include "Rules/DeliveryTypes.h"
#include "UObject/Object.h"
#include "GullSounds.generated.h"

class UAudioComponent;
class USoundBase;

/** Every sound in the game, and when to play it. */
UCLASS()
class GULLCRICKET_API UGullSounds : public UObject
{
	GENERATED_BODY()

public:
	void Load(UObject* InWorldContext);

	/** Starts or stops everything. */
	void SetEnabled(bool bOn);
	bool IsEnabled() const { return bEnabled; }

	void Bat(bool bClean);
	void Bounce(float Speed);
	void Net();
	void Stumps();
	void Hands();
	void Throw();
	void Click();
	void Coin();

	/** Clapping that lasts this long and then fades. */
	void Cheer(float Seconds, float Volume);

private:
	void Play(const TCHAR* Name, float Volume = 1.f, float PitchSpread = 0.06f);

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<USoundBase>> Sounds;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Crowd;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Applause;

	TWeakObjectPtr<UObject> WorldContext;
	bool bEnabled = true;
};
