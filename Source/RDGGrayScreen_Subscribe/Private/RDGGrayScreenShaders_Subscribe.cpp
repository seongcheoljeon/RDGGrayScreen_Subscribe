#include "RDGGrayScreenShaders_Subscribe.h"
#include "ShaderCompilerCore.h"


IMPLEMENT_GLOBAL_SHADER(FRDGGrayScreenShaders_Subscribe, "/Plugin/RDGGrayScreen_Subscribe/Private/GrayScreen.usf", "MainPS", SF_Compute);


bool FRDGGrayScreenShaders_Subscribe::ShouldCompilePermutation(const FGlobalShaderPermutationParameters& parameters)
{
    return true;
}

void FRDGGrayScreenShaders_Subscribe::ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& parameters, FShaderCompilerEnvironment& out_env)
{
    FGlobalShader::ModifyCompilationEnvironment(parameters, out_env);
    out_env.CompilerFlags.Add(CFLAG_StandardOptimization);
    FPermutationDomain permutation_vector(parameters.PermutationId);
    if (permutation_vector.Get<FGammaEnabled>())
    {
        out_env.SetDefine(TEXT("GAMMA_ENABLED"), 1);
    }
    else
    {
        out_env.SetDefine(TEXT("GAMMA_ENABLED"), 0);
    }
}
