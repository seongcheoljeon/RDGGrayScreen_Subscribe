#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"

class URDGGrayScreenSubsystem_Subscribe;


class FRDGGrayScreenExtension_Subscribe : public FWorldSceneViewExtension
{
public:
	FRDGGrayScreenExtension_Subscribe(const FAutoRegister& auto_register, UWorld* in_world, URDGGrayScreenSubsystem_Subscribe* in_subsystem);
	virtual ~FRDGGrayScreenExtension_Subscribe() = default;

public:
	virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {};
	virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override {};
	virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override;
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& InView, FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled) override;

protected:
	virtual bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override;

public:
	void SetParameters(float in_gray_screen, float in_gray_gamma);
	void GetParameters(float& out_gray_screen, float& out_gray_gamma) const;

private:
	FScreenPassTexture _PostTonemapCallback_RenderThread(FRDGBuilder& graph_builder, const FSceneView& view, const FPostProcessMaterialInputs& inputs);

private:
	float _gray_screen = 0.0f;
	float _gray_gamma = 1.0f;
	mutable FCriticalSection _parameter_mutex;
	URDGGrayScreenSubsystem_Subscribe* _world_subsystem = nullptr;
};
