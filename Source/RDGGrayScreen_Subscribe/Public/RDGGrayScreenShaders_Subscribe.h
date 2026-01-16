#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"


class FRDGGrayScreenShaders_Subscribe : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FRDGGrayScreenShaders_Subscribe);
    SHADER_USE_PARAMETER_STRUCT(FRDGGrayScreenShaders_Subscribe, FGlobalShader);

    class FGammaEnabled : SHADER_PERMUTATION_BOOL("GAMMA_ENABLED");
    using FPermutationDomain = TShaderPermutationDomain<FGammaEnabled>;

    // shader parameters
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputTexture)
        SHADER_PARAMETER_SAMPLER(SamplerState, InputSampler)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputTexture)
        SHADER_PARAMETER(float, GrayScreen)
        SHADER_PARAMETER(float, GrayGamma)
        SHADER_PARAMETER(FVector2f, InputTextureSize)
    END_SHADER_PARAMETER_STRUCT()

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& parameters);

    static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& parameters, FShaderCompilerEnvironment& out_env);
};
