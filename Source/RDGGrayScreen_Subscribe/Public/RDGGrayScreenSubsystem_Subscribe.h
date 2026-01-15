// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RDGGrayScreenSubsystem_Subscribe.generated.h"

class FRDGGrayScreenExtension_Subscribe;


UCLASS()
class RDGGRAYSCREEN_SUBSCRIBE_API URDGGrayScreenSubsystem_Subscribe : public UWorldSubsystem
{
	GENERATED_BODY()
	
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

public:
	FRDGGrayScreenExtension_Subscribe* GetExtension() const;
	void SetParameters(float in_gray_screen, float in_gray_gamma);
	bool ShouldBeActiveThisFrame() const;
	void TransferStateToExension(FRDGGrayScreenExtension_Subscribe* extension);

private:
	TSharedPtr<FRDGGrayScreenExtension_Subscribe, ESPMode::ThreadSafe> _scene_view_extension = nullptr;
	float _gray_screen = 0.0f;
	float _gray_gamma = 1.0f;
	mutable FCriticalSection _parameter_mutex;
};
