// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AssetZooCameraRig.generated.h"

class USplineComponent;
class UCineCameraComponent;

UCLASS(BlueprintType, Blueprintable)
class AAssetZooCameraRig : public AActor
{
	GENERATED_BODY()

public:
	AAssetZooCameraRig();

	/** Sets the rail endpoints. (start => CameraPosition=0, end => CameraPosition=1) */
	UFUNCTION(BlueprintCallable, Category = "Camera Rig")
	void SetRailEndpoints(const FVector& InStart, const FVector& InEnd);

	/** Returns the world location along the spline at the current CameraPosition [0..1]. */
	UFUNCTION(BlueprintCallable, Category = "Camera Rig")
	FVector GetCameraLocation() const;

	/** [0..1] param for camera along the rail. 0 => Start, 1 => End. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (ClampMin = "0.0", ClampMax = "1.0", DisplayPriority = 1), Interp)
	float CameraPosition;

	/** How high above the spline to place the camera (in cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (DisplayPriority = 1), Interp)
	float CameraOffsetZ;

	/**
	 * Additional Y offset applied to the entire rail if bUseManualSpline=false.
	 * (shifts the 2 points in OnConstruction)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (DisplayPriority = 1), Interp)
	float RailOffsetY;

	/** Additional pitch angle (degrees) for the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (DisplayPriority = 1), Interp)
	float CameraPitch;

	/** If true, camera faces along the spline direction; otherwise uses fixed +Y yaw. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (DisplayPriority = 1), Interp)
	bool bOrientToRail = true;

	/** If true, we swap Start/End in OnConstruction so the camera is reversed. (Only if bUseManualSpline=false) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (DisplayPriority = 1), Interp)
	bool bFlipRail;

	/** If false, OnConstruction uses exactly two points (RailStart/RailEnd). If true, user can manually edit the spline. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Rig", meta = (DisplayPriority = 1), Interp)
	bool bUseManualSpline;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera Rig")
	UCineCameraComponent* CineCameraComponent;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera Rig")
	USplineComponent* SplineComponent;

	FVector RailStart;
	FVector RailEnd;

private:
	void UpdateCameraPosition();
};