// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#include "AssetZooCameraRig.h"
#include "Components/SplineComponent.h"
#include "CineCameraComponent.h"
#include "Engine/World.h"

AAssetZooCameraRig::AAssetZooCameraRig()
{
	PrimaryActorTick.bCanEverTick = false;

	SplineComponent = CreateDefaultSubobject<USplineComponent>(TEXT("SplineComponent"));
	RootComponent = SplineComponent;

	CineCameraComponent = CreateDefaultSubobject<UCineCameraComponent>(TEXT("CineCameraComponent"));
	CineCameraComponent->SetupAttachment(RootComponent);

	bUseManualSpline = false;
	CameraPosition = 0.f;
	CameraOffsetZ = 100.f;
	bFlipRail = true;
	RailOffsetY = 0.f;
	CameraPitch = -10.f;

	bOrientToRail = false;
	if (CineCameraComponent)
	{
		CineCameraComponent->SetCurrentFocalLength(22.f);
		CineCameraComponent->SetCurrentAperture(4.f);
	}
}

void AAssetZooCameraRig::SetRailEndpoints(const FVector& InStart, const FVector& InEnd)
{
	RailStart = InStart;
	RailEnd = InEnd;

	if (!bUseManualSpline && SplineComponent)
	{
		SplineComponent->ClearSplinePoints();
		SplineComponent->AddSplinePoint(RailStart, ESplineCoordinateSpace::World, false);
		SplineComponent->AddSplinePoint(RailEnd, ESplineCoordinateSpace::World, false);
		SplineComponent->UpdateSpline();
	}

	UpdateCameraPosition();
}

FVector AAssetZooCameraRig::GetCameraLocation() const
{
	if (!SplineComponent) return FVector::ZeroVector;

	const int32 NumPoints = SplineComponent->GetNumberOfSplinePoints();
	if (NumPoints < 2) return FVector::ZeroVector;

	const float InputKey = FMath::Clamp(CameraPosition, 0.f, 1.f) * (NumPoints - 1);
	return SplineComponent->GetLocationAtSplineInputKey(InputKey, ESplineCoordinateSpace::World);
}

void AAssetZooCameraRig::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (!bUseManualSpline)
	{
		FVector RealStart = RailStart;
		FVector RealEnd = RailEnd;

		if (bFlipRail)
		{
			RealStart = RailEnd;
			RealEnd = RailStart;
		}

		const float BuiltInFrontBias = -500.f;
		RealStart.Y += RailOffsetY + BuiltInFrontBias;
		RealEnd.Y += RailOffsetY + BuiltInFrontBias;

		if (SplineComponent)
		{
			SplineComponent->ClearSplinePoints();
			SplineComponent->AddSplinePoint(RealStart, ESplineCoordinateSpace::World, false);
			SplineComponent->AddSplinePoint(RealEnd, ESplineCoordinateSpace::World, false);
			SplineComponent->UpdateSpline();
		}
	}

	UpdateCameraPosition();
}

void AAssetZooCameraRig::UpdateCameraPosition()
{
	if (!SplineComponent || !CineCameraComponent) return;

	const int32 NumPoints = SplineComponent->GetNumberOfSplinePoints();
	if (NumPoints < 2) return;

	const float InputKey = FMath::Clamp(CameraPosition, 0.f, 1.f) * (NumPoints - 1);

	FVector CamLoc = SplineComponent->GetLocationAtSplineInputKey(InputKey, ESplineCoordinateSpace::World);
	CamLoc.Z += CameraOffsetZ;
	CineCameraComponent->SetWorldLocation(CamLoc);

	if (bOrientToRail)
	{
		const FVector Dir = SplineComponent->GetDirectionAtSplineInputKey(InputKey, ESplineCoordinateSpace::World);
		FRotator Rot = Dir.Rotation();
		Rot.Pitch += CameraPitch;
		CineCameraComponent->SetWorldRotation(Rot);
	}
	else
	{
		FRotator BaseRot(0.f, 90.f, 0.f);
		FRotator FinalRot(BaseRot.Pitch + CameraPitch, BaseRot.Yaw, BaseRot.Roll);
		CineCameraComponent->SetWorldRotation(FinalRot);
	}
}