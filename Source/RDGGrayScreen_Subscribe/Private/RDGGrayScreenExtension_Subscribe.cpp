#include "RDGGrayScreenExtension_Subscribe.h"
#include "URDGGrayScreenSubsystem_Subscribe.h"


FRDGGrayScreenExtension_Subscribe::FRDGGrayScreenExtension_Subscribe(const FAutoRegister& auto_register, UWorld* in_world, URDGGrayScreenSubsystem_Subscribe* in_subsystem)
    : FWorldSceneViewExtension(auto_register, in_world), _world_subsystem(in_subsystem)
{
}

void FRDGGrayScreenExtension_Subscribe::BeginRenderViewFamily(FSceneViewFamily& InViewFamily)
{
    if (::IsValid(_world_subsystem))
    {
        _world_subsystem->TransferStateToExension(this);
    }
}

// Custom Post-Processing이 렌더링 파이프라인의 어느 시점에 실행될 지 결정
// 렌더링 순서: BeforeDOF -> AfterDOF -> TranslucencyAfterDOF -> SSRInput -> ReplacingTonemapper -> MotionBlur -> Tonemap -> FXAA -> SMAA -> VisualizeDepthOfField
void FRDGGrayScreenExtension_Subscribe::SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& InView, FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
    // 톤 매핑 이후 패스에 구독
    if (EPostProcessingPass::Tonemap == Pass)
    {
        float local_gray_screen, local_gray_gamma;
        GetParameters(local_gray_screen, local_gray_gamma);

        if (!FMath::IsNearlyZero(local_gray_screen))
        {
            InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateRaw(
                this, &FRDGGrayScreenExtension_Subscribe::_PostTonemapCallback_RenderThread
            ));
        }
    }
}

bool FRDGGrayScreenExtension_Subscribe::IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const
{
    if (::IsValid(_world_subsystem))
    {
        return _world_subsystem->ShouldBeActiveThisFrame();
    }

    return false;
}

void FRDGGrayScreenExtension_Subscribe::SetParameters(float in_gray_screen, float in_gray_gamma)
{
    check(::IsInRenderingThread());
    FScopeLock lock_(&_parameter_mutex);
    _gray_screen = in_gray_screen;
    _gray_gamma = in_gray_gamma;
}

void FRDGGrayScreenExtension_Subscribe::GetParameters(float& out_gray_screen, float& out_gray_gamma) const
{
    check(::IsInRenderingThread());
    FScopeLock lock_(&_parameter_mutex);
    out_gray_screen = _gray_screen;
    out_gray_gamma = _gray_gamma;
}

FScreenPassTexture FRDGGrayScreenExtension_Subscribe::_PostTonemapCallback_RenderThread(FRDGBuilder& graph_builder, const FSceneView& view, const FPostProcessMaterialInputs& inputs)
{

}
