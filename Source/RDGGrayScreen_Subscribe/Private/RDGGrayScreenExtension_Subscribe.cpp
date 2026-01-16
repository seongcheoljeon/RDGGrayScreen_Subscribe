#include "RDGGrayScreenExtension_Subscribe.h"
#include "RDGGrayScreenSubsystem_Subscribe.h"
#include "RDGGrayScreenShaders_Subscribe.h"
#include "RDGGrayScreenLog_Subscribe.h"
#include "SceneView.h"
#include "ScreenPass.h"
#include "RenderGraphBuilder.h"
#include "PostProcess/PostProcessMaterialInputs.h"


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
    check(::IsInRenderingThread());

    float local_gray_screen, local_gray_gamma;
    GetParameters(local_gray_screen, local_gray_gamma);

    FScreenPassTexture scene_color(inputs.GetInput(EPostProcessMaterialInput::SceneColor));

    if (!scene_color.IsValid())
    {
        UE_LOG(LogRDGGrayScreen, Error, TEXT("RDGGrayScreenExtension: SceneColor is invalid"));
        return scene_color;
    }

    FRDGTextureRef scene_color_texture = scene_color.Texture;
    FIntPoint texture_size = scene_color_texture->Desc.Extent;

    // compute shader를 위한 중간 텍스처 생성
    FRDGTextureDesc output_desc = scene_color_texture->Desc;
    output_desc.Flags |= TexCreate_UAV | TexCreate_ShaderResource;
    output_desc.ClearValue = FClearValueBinding::Black;
    FRDGTextureRef intermediate_texture = graph_builder.CreateTexture(output_desc, TEXT("RDGGrayScreenIntermediate"));

    // shader parameters
    FRDGGrayScreenShaders_Subscribe::FParameters* pass_parms = graph_builder.AllocParameters<FRDGGrayScreenShaders_Subscribe::FParameters>();
    pass_parms->InputTexture = scene_color_texture;
    pass_parms->InputSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    pass_parms->OutputTexture = graph_builder.CreateUAV(intermediate_texture);
    pass_parms->GrayScreen = local_gray_screen;
    pass_parms->GrayGamma = local_gray_gamma;
    pass_parms->InputTextureSize = FVector2f(texture_size.X, texture_size.Y);

    // shader permutation
    FRDGGrayScreenShaders_Subscribe::FPermutationDomain permutation_vector;
    bool is_gamma_enabled = !FMath::IsNearlyEqual(local_gray_gamma, 1.0f, KINDA_SMALL_NUMBER);
    permutation_vector.Set<FRDGGrayScreenShaders_Subscribe::FGammaEnabled>(is_gamma_enabled);

    FGlobalShaderMap* global_shader_map = GetGlobalShaderMap(view.FeatureLevel);
    TShaderMapRef<FRDGGrayScreenShaders_Subscribe> compute_shader(global_shader_map, permutation_vector);

    if (!compute_shader.IsValid())
    {
        UE_LOG(LogRDGGrayScreen, Error, TEXT("RDGGrayScreenExtension: Shader not found!"));
        return scene_color;
    }

    const int32 thread_grp_size = 8;
    FIntVector thread_grp_count(
        FMath::DivideAndRoundUp(texture_size.X, thread_grp_size)
        , FMath::DivideAndRoundUp(texture_size.Y, thread_grp_size)
        , 1);

    RDG_GPU_STAT_SCOPE(graph_builder, RDGGrayScreenEffect);

    FString event_name = FString::Printf(
        TEXT("RDGGrayScreenAfterTonemap(Screen=%.2f,Gamma=%.2f)")
        , local_gray_screen
        , local_gray_gamma);

    FComputeShaderUtils::AddPass(
        graph_builder
        , RDG_EVENT_NAME("%s",  * event_name)
        , ERDGPassFlags::Compute
        , compute_shader
        , pass_parms
        , thread_grp_count
    );

    FScreenPassTexture final_output;

    if (inputs.OverrideOutput.IsValid())
    {
        final_output = inputs.OverrideOutput;
        
        AddDrawTexturePass(
            graph_builder
            , view
            , intermediate_texture
            , final_output.Texture
            , final_output.ViewRect.Min
            , final_output.ViewRect.Max
            , scene_color.ViewRect.Min
            , scene_color.ViewRect.Max
        );
    }
    else
    {
        final_output = FScreenPassTexture(intermediate_texture, scene_color.ViewRect);
    }

    return final_output;
}
