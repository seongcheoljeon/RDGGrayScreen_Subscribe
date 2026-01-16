# RDGGrayScreen_Subscribe Plugin

## 개요
UE5용 커스텀 포스트 프로세싱 플러그인으로, RDG (Render Dependency Graph)와 Compute Shader를 활용하여 화면에 Grayscale 효과를 적용합니다. `SubscribeToPostProcessingPass` 방식을 사용하여 톤맵 이후 렌더링 파이프라인에 통합됩니다.

**버전**: 1.0  
**작성자**: Seongcheol Jeon  
**타겟 엔진**: Unreal Engine 5.7+

---

## 플러그인 구조

```
RDGGrayScreen_Subscribe/
├── Source/RDGGrayScreen_Subscribe/
│   ├── Public/
│   │   ├── RDGGrayScreen_Subscribe.h          # 모듈 정의
│   │   ├── RDGGrayScreenExtension_Subscribe.h # SceneViewExtension 클래스
│   │   ├── RDGGrayScreenSubsystem_Subscribe.h # WorldSubsystem 클래스
│   │   ├── RDGGrayScreenShaders_Subscribe.h   # Global Compute Shader 정의
│   │   ├── RDGGrayScreenTestActor_Subscribe.h # 테스트용 Actor
│   │   └── RDGGrayScreenLog_Subscribe.h       # 로깅 카테고리
│   ├── Private/
│   │   ├── (위 헤더 파일들의 구현부)
│   └── RDGGrayScreen_Subscribe.Build.cs       # 빌드 설정
├── Shaders/Private/
│   └── GrayScreen.usf                         # Compute Shader 코드
└── RDGGrayScreen_Subscribe.uplugin            # 플러그인 메타데이터
```

---

## 핵심 아키텍처

### 1. WorldSubsystem 기반 파라미터 관리
```cpp
URDGGrayScreenSubsystem_Subscribe
```
- **역할**: 플러그인의 진입점, SceneViewExtension 생성 및 라이프사이클 관리
- **파라미터 관리**: `_gray_screen` (0.0~1.0), `_gray_gamma` (0.0~3.0)
- **Thread-safe**: `FCriticalSection`으로 Game Thread와 Render Thread 간 동기화

### 2. SceneViewExtension - Subscribe 방식
```cpp
FRDGGrayScreenExtension_Subscribe : public FWorldSceneViewExtension
```
- **핵심 메서드**: `SubscribeToPostProcessingPass(EPostProcessingPass::Tonemap, ...)`
- **렌더링 시점**: Tonemap Pass 완료 **직후**
- **조건부 실행**: `_gray_screen > 0.0` 일 때만 활성화

### 3. RDG Compute Shader
```cpp
FRDGGrayScreenShaders_Subscribe : public FGlobalShader
```
- **셰이더 타입**: Compute Shader (SF_Compute)
- **Thread Group**: 8×8×1
- **Permutation**: `GAMMA_ENABLED` (bool) - 감마 보정 ON/OFF

---

## 렌더링 파이프라인 통합

### Subscribe 방식 동작 흐름

```
BeginRenderViewFamily()
    └→ TransferStateToExension()  // GT → RT 파라미터 전송

SubscribeToPostProcessingPass(EPostProcessingPass::Tonemap, ...)
    └→ InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateRaw(...))

_PostTonemapCallback_RenderThread(FRDGBuilder&, ...)
    ├→ RDG Texture 생성 (TexCreate_UAV)
    ├→ Shader Parameters 설정
    ├→ Permutation 선택 (Gamma ON/OFF)
    ├→ FComputeShaderUtils::AddPass()
    └→ AddDrawTexturePass() (OverrideOutput 존재 시)
```

### 렌더링 Pass 순서
```
1. BasePass (Opaque Geometry)
2. Lighting
3. Translucency
4. [PrePostProcessPass_RenderThread 실행]  ← PrePostProcessPass 플러그인의 실행 시점
5. Depth of Field (DOF)
6. Motion Blur
7. Tonemap Pass
8. [RDGGrayScreenAfterTonemap 실행]  ← 이 플러그인의 실행 시점 (Tonemap 완료 직후)
9. FXAA
10. Post Process Materials
```

**핵심**:
- Tonemap Pass가 완료된 **직후**에 실행
- LDR(Low Dynamic Range) 상태의 이미지에 Grayscale 효과 적용

---

## 주요 구현 세부사항

### 1. Thread-Safe 파라미터 전송

**WorldSubsystem에서 Extension으로 파라미터 전송**
```cpp
void URDGGrayScreenSubsystem_Subscribe::TransferStateToExension(FRDGGrayScreenExtension_Subscribe* extension)
{
    float local_gray_screen, local_gray_gamma;
    {
        FScopeLock lock_(&_parameter_mutex);  // Critical Section
        local_gray_screen = _gray_screen;
        local_gray_gamma = _gray_gamma;
    }

    if (::IsInRenderingThread())
    {
        extension->SetParameters(local_gray_screen, local_gray_gamma);
    }
    else
    {
        ENQUEUE_RENDER_COMMAND(TransferRDGGrayScreenSubscribeState)(
            [extension, local_gray_screen, local_gray_gamma](FRHICommandListImmediate& rhi_cmd_list) -> void
            {
                extension->SetParameters(local_gray_screen, local_gray_gamma);
            });
    }
}
```

**특징**:
- Game Thread에서 파라미터 읽기 시 mutex lock
- Render Thread가 아닌 경우 `ENQUEUE_RENDER_COMMAND` 사용
- Extension 내부에서도 `FScopeLock`으로 읽기 보호

---

### 2. RDG 텍스처 생성 및 Compute Pass

**중간 텍스처 생성 (UAV 플래그 필수)**
```cpp
FRDGTextureDesc output_desc = scene_color_texture->Desc;
output_desc.Flags |= TexCreate_UAV | TexCreate_ShaderResource;
output_desc.ClearValue = FClearValueBinding::Black;
FRDGTextureRef intermediate_texture = graph_builder.CreateTexture(output_desc, TEXT("RDGGrayScreenIntermediate"));
```

**Compute Shader 실행**
```cpp
const int32 thread_grp_size = 8;
FIntVector thread_grp_count(
    FMath::DivideAndRoundUp(texture_size.X, thread_grp_size),
    FMath::DivideAndRoundUp(texture_size.Y, thread_grp_size),
    1
);

FComputeShaderUtils::AddPass(
    graph_builder,
    RDG_EVENT_NAME("%s", *event_name),
    ERDGPassFlags::Compute,
    compute_shader,
    pass_parms,
    thread_grp_count
);
```

---

### 3. Shader Permutation을 통한 조건부 컴파일

**C++ 측 Permutation 정의**
```cpp
class FGammaEnabled : SHADER_PERMUTATION_BOOL("GAMMA_ENABLED");
using FPermutationDomain = TShaderPermutationDomain<FGammaEnabled>;
```

**런타임 Permutation 선택**
```cpp
FRDGGrayScreenShaders_Subscribe::FPermutationDomain permutation_vector;
bool is_gamma_enabled = !FMath::IsNearlyEqual(local_gray_gamma, 1.0f, KINDA_SMALL_NUMBER);
permutation_vector.Set<FRDGGrayScreenShaders_Subscribe::FGammaEnabled>(is_gamma_enabled);
TShaderMapRef<FRDGGrayScreenShaders_Subscribe> compute_shader(global_shader_map, permutation_vector);
```

**USF 측 조건부 코드**
```hlsl
#if GAMMA_ENABLED
    float exposure = max(GrayGamma, 0.0);
    float3 gray_result = grayscale * exposure;
#else
    float3 gray_result = grayscale;
#endif
```

---

### 4. OverrideOutput 처리

**FPostProcessMaterialInputs에서 OverrideOutput 여부 확인**
```cpp
if (inputs.OverrideOutput.IsValid())
{
    final_output = inputs.OverrideOutput;
    
    // Compute Shader 결과를 OverrideOutput 텍스처로 복사
    AddDrawTexturePass(
        graph_builder,
        view,
        intermediate_texture,          // Source
        final_output.Texture,          // Destination
        final_output.ViewRect.Min,
        final_output.ViewRect.Max,
        scene_color.ViewRect.Min,
        scene_color.ViewRect.Max
    );
}
else
{
    // OverrideOutput이 없으면 intermediate_texture를 직접 반환
    final_output = FScreenPassTexture(intermediate_texture, scene_color.ViewRect);
}
```

---

## Compute Shader 구현

### GrayScreen.usf

**Grayscale 변환 공식**
```hlsl
float GetLuminance(float3 color)
{
    return dot(color, float3(0.299, 0.587, 0.114));  // ITU-R BT.601 계수
}
```

**메인 Compute Shader**
```hlsl
[numthreads(8, 8, 1)]
void MainPS(uint3 thread_id : SV_DispatchThreadID)
{
    uint2 pixel_pos = thread_id.xy;

    // Bounds check
    if(pixel_pos.x >= InputTextureSize.x || pixel_pos.y >= InputTextureSize.y)
        return;

    float2 uv = (float2(pixel_pos) + 0.5) / InputTextureSize;
    float4 origin_color = InputTexture.SampleLevel(InputSampler, uv, 0);
    
    float luminance = GetLuminance(origin_color.rgb);
    float3 grayscale = float3(luminance, luminance, luminance);
    
#if GAMMA_ENABLED
    float exposure = max(GrayGamma, 0.0);
    float3 gray_result = grayscale * exposure;
#else
    float3 gray_result = grayscale;
#endif

    float3 final_color = lerp(origin_color.rgb, gray_result, GrayScreen);
    OutputTexture[pixel_pos] = float4(final_color, origin_color.a);
}
```

---

## 빌드 설정

### RDGGrayScreen_Subscribe.Build.cs

**Renderer Private Path 접근**
```csharp
string renderer_private_path = Path.Combine(EngineDirectory, "Source/Runtime/Renderer");

PrivateIncludePaths.AddRange(new string[] {
    Path.Combine(renderer_private_path, "Private"),
    Path.Combine(renderer_private_path, "Internal"),
});
```

**종속 모듈**
- **Public**: Core, CoreUObject, Engine
- **Private**: RenderCore, Renderer, RHI, Projects

---

## 사용 방법

### 1. 플러그인 활성화
`.uplugin` 파일 또는 프로젝트 설정에서 플러그인 활성화

### 2. 테스트 Actor 배치
```cpp
ARDGGrayScreenTestActor_Subscribe
```
- **UPROPERTY**: `_gray_screen` (0.0~1.0), `_gray_gamma` (0.0~3.0)
- **Tick()**: 매 프레임 Subsystem에 파라미터 전송

### 3. 런타임 제어
```cpp
auto* subsystem = GetWorld()->GetSubsystem<URDGGrayScreenSubsystem_Subscribe>();
if (subsystem)
{
    subsystem->SetParameters(0.5f, 1.2f);  // 50% grayscale, gamma 1.2
}
```

---

## 핵심 기술 요약

| 항목 | 구현 방식 |
|------|-----------|
| **렌더링 통합** | `SubscribeToPostProcessingPass` (Tonemap 이후) |
| **Shader 타입** | Global Compute Shader (8×8 thread groups) |
| **RDG 사용** | `FRDGBuilder`, `FRDGTextureRef`, `FComputeShaderUtils::AddPass` |
| **Permutation** | `GAMMA_ENABLED` (bool) - 조건부 컴파일 |
| **Thread Safety** | `FCriticalSection` + `ENQUEUE_RENDER_COMMAND` |
| **파라미터 전송** | WorldSubsystem → SceneViewExtension (GT → RT) |

---

## Extension 방식 vs Subscribe 방식 비교

### Extension 방식 (FSceneViewExtensionBase)
- `PostProcessPassAfterTonemap()` 등 직접 오버라이드
- 특정 Pass에서 직접 호출됨
- Pass 내부에서 직접 렌더링 수행

### Subscribe 방식 (이 플러그인)
- `SubscribeToPostProcessingPass()` 오버라이드
- Delegate를 `InOutPassCallbacks`에 추가
- 렌더링 파이프라인이 Delegate 호출
- **장점**: 여러 Extension이 동일 Pass에 구독 가능, 실행 순서 제어 가능

---

## 주요 디버깅 포인트

### 1. Shader가 컴파일되지 않는 경우
```cpp
// FRDGGrayScreen_SubscribeModule::StartupModule() 확인
AddShaderSourceDirectoryMapping(TEXT("/Plugin/RDGGrayScreen_Subscribe"), plugin_shader_dir);
```

### 2. 화면에 효과가 나타나지 않는 경우
- `_gray_screen > 0.0` 확인
- `ShouldBeActiveThisFrame()` 반환값 확인
- `SubscribeToPostProcessingPass`에 Delegate 추가 여부 확인

### 3. Thread Safety 문제
- `FScopeLock` 사용 여부 확인
- `ENQUEUE_RENDER_COMMAND` 사용 확인
- `check(::IsInRenderingThread())` 어설션 확인

---

## 확장 가능성

### 1. 다른 Post-Processing Pass에 적용
```cpp
// BeforeDOF, AfterDOF, MotionBlur 등에서 실행 가능
if (EPostProcessingPass::BeforeDOF == Pass) { ... }
```

### 2. 추가 Shader Permutation
```cpp
class FUseCustomLuma : SHADER_PERMUTATION_BOOL("USE_CUSTOM_LUMA");
using FPermutationDomain = TShaderPermutationDomain<FGammaEnabled, FUseCustomLuma>;
```

### 3. Dynamic Parameter Buffer
```cpp
// Uniform Buffer 또는 Structured Buffer로 파라미터 확장
SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FMyParams>, ParamBuffer)
```

---

## 참고 자료

- **엔진 소스**: `Engine/Source/Runtime/Renderer/Private/PostProcess/`
- **SceneViewExtension**: `Engine/Source/Runtime/Engine/Public/SceneViewExtension.h`
- **RDG 문서**: `Engine/Source/Runtime/RenderCore/Public/RenderGraphBuilder.h`
- **Compute Shader**: `Engine/Shaders/Private/Common.ush`

---

## 라이센스 및 저작권
Copyright Epic Games, Inc. All Rights Reserved.  
Author: Seongcheol Jeon (https://github.com/seongcheoljeon)
