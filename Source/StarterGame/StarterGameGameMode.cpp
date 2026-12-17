#include "StarterGameGameMode.h"

void AStarterGameGameMode::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogTemp, Display, TEXT("StarterGame is running"));
}
