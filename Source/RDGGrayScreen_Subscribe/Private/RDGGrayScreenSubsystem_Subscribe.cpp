// Fill out your copyright notice in the Description page of Project Settings.


#include "RDGGrayScreenSubsystem_Subscribe.h"
#include "RDGGrayScreenExtension_Subscribe.h"


void URDGGrayScreenSubsystem_Subscribe::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    _scene_view_extension = FSceneViewExtensions::NewExtension<FRDGGrayScreenExtension_Subscribe>(GetWorld(), this);
}

void URDGGrayScreenSubsystem_Subscribe::Deinitialize()
{
    if (_scene_view_extension.IsValid())
    {
        _scene_view_extension.Reset();
    }

    Super::Deinitialize();
}

FRDGGrayScreenExtension_Subscribe* URDGGrayScreenSubsystem_Subscribe::GetExtension() const
{
    return _scene_view_extension.Get();
}

void URDGGrayScreenSubsystem_Subscribe::SetParameters(float in_gray_screen, float in_gray_gamma)
{
    FScopeLock lock_(&_parameter_mutex);
    _gray_screen = in_gray_screen;
    _gray_gamma = in_gray_gamma;
}

bool URDGGrayScreenSubsystem_Subscribe::ShouldBeActiveThisFrame() const
{
    FScopeLock lock_(&_parameter_mutex);
    return _gray_screen > KINDA_SMALL_NUMBER;
}

void URDGGrayScreenSubsystem_Subscribe::TransferStateToExension(FRDGGrayScreenExtension_Subscribe* extension)
{
    if (nullptr == extension)
    {
        return;
    }

    float local_gray_screen, local_gray_gamma;
    {
        FScopeLock lock_(&_parameter_mutex);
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
