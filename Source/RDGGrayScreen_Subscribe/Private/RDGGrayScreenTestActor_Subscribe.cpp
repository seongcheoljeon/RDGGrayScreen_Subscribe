#include "RDGGrayScreenTestActor_Subscribe.h"
#include "RDGGrayScreenSubsystem_Subscribe.h"
#include "RDGGrayScreenLog_Subscribe.h"


ARDGGrayScreenTestActor_Subscribe::ARDGGrayScreenTestActor_Subscribe()
{
	PrimaryActorTick.bCanEverTick = true;

}

void ARDGGrayScreenTestActor_Subscribe::BeginPlay()
{
	Super::BeginPlay();
	
	auto* subsystem = GetWorld()->GetSubsystem<URDGGrayScreenSubsystem_Subscribe>();
	if (subsystem && subsystem->GetExtension())
	{
		UE_LOG(LogRDGGrayScreen, Warning, TEXT("RDGGrayScreenTestActor: extension found!"));
	}
	else
	{
		UE_LOG(LogRDGGrayScreen, Error, TEXT("RDGGrayScreenTestActor: extension not found!"));
	}
}

void ARDGGrayScreenTestActor_Subscribe::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	auto* subsystem = GetWorld()->GetSubsystem<URDGGrayScreenSubsystem_Subscribe>();
	if (subsystem)
	{
		subsystem->SetParameters(this->_gray_screen, this->_gray_gamma);
	}

	static double last_logtime = 0.0;
	double curt_time = FPlatformTime::Seconds();
	if (curt_time - last_logtime > 1.0)
	{
		UE_LOG(LogRDGGrayScreen, Warning, TEXT("RDGGrayScreenTestActor [GT]: GrayScreen=%.3f, GrayGamma=%.3f"), this->_gray_screen, this->_gray_gamma);
		last_logtime = curt_time;
	}
}


