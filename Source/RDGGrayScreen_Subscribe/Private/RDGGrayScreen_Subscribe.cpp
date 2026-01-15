// Copyright Epic Games, Inc. All Rights Reserved.

#include "RDGGrayScreen_Subscribe.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "FRDGGrayScreen_SubscribeModule"


void FRDGGrayScreen_SubscribeModule::StartupModule()
{
	TSharedPtr<IPlugin> plugin = IPluginManager::Get().FindPlugin(TEXT("RDGGrayScreen_Subscribe"));
	if (plugin.IsValid())
	{
		FString plugin_shader_dir = FPaths::Combine(plugin->GetBaseDir(), TEXT("Shaders"));
		AddShaderSourceDirectoryMapping(TEXT("/Plugin/RDGGrayScreen_Subscribe"), plugin_shader_dir);
	}
}

void FRDGGrayScreen_SubscribeModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FRDGGrayScreen_SubscribeModule, RDGGrayScreen_Subscribe)
