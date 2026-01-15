

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RDGGrayScreenTestActor_Subscribe.generated.h"

UCLASS()
class RDGGRAYSCREEN_SUBSCRIBE_API ARDGGrayScreenTestActor_Subscribe : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ARDGGrayScreenTestActor_Subscribe();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	
	
};
