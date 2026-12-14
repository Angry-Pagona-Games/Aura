// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AssetZooMakerSettings.generated.h"

UENUM(BlueprintType)
enum class EMeshAlignmentMethod : uint8
{
	PivotPoint    UMETA(DisplayName = "Pivot Point"),
	BoundingBox   UMETA(DisplayName = "Bounding Box Center")
};

UENUM(BlueprintType)
enum class EForceMeshRotation : uint8
{
	Default UMETA(DisplayName = "Default (No Rotation)"),
	PlusX   UMETA(DisplayName = "+X"),
	MinusX  UMETA(DisplayName = "-X"),
	PlusY   UMETA(DisplayName = "+Y"),
	MinusY  UMETA(DisplayName = "-Y")
};

USTRUCT(BlueprintType)
struct FAssetZooGroupDef
{
	GENERATED_BODY()

	/** Group display name (unique). */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping")
	FString Name;

	/** Extra spacing between rows inside this group (cm). */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping", meta = (ClampMin = "0.0"))
	float RowPadding = 250.0f;

	/** If true, items in this group may rotate 90 degrees (around Z) during packing to reduce row width. */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping")
	bool bAutoRotateForPacking = false;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Asset Zoo Maker"))
class UAssetZooMakerSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** If true, we will group meshes by user-defined groups in CustomGroupNames. */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping")
	bool bUseGrouping = false;

	UPROPERTY(Config, EditAnywhere, Category = "Grouping", meta = (EditCondition = "bUseGrouping", EditConditionHides))
	bool bSpawnGroupLabels = true;

	/** If true (and grouping is enabled), all meshes of a group are parented to its label actor.
	*  Then you can select the label and move/rotate the entire group at once.
	*/
	UPROPERTY(Config, EditAnywhere, Category = "Grouping", meta = (EditCondition = "bUseGrouping", EditConditionHides))
	bool bParentActorsToGroupLabel = true;

	/** When grouping is enabled, align all groups so their front edge (and labels) sit on the same Y depth. */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping", meta = (EditCondition = "bUseGrouping", EditConditionHides))
	bool bAlignGroupsAtFrontEdge = true;

	/** Customize group label scale. (Default is 300.0) */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping", meta = (ClampMin = "0.0", EditCondition = "bUseGrouping", EditConditionHides))
	float GroupLabelScale = 300.0f;

	/** Groups with optional per-group layout (single source of truth). */
	UPROPERTY(Config, EditAnywhere, Category = "Grouping", meta = (EditCondition = "bUseGrouping", EditConditionHides))
	TArray<FAssetZooGroupDef> GroupDefinitions;

	TArray<FString> GetGroupNamesArray() const
	{
		TArray<FString> Out;
		Out.Reserve(GroupDefinitions.Num());
		for (const FAssetZooGroupDef& D : GroupDefinitions) { Out.Add(D.Name); }
		return Out;
	}

	float GetRowPaddingForGroup(const FString& GroupName) const
	{
		for (const FAssetZooGroupDef& D : GroupDefinitions)
		{
			if (D.Name.Equals(GroupName, ESearchCase::CaseSensitive))
			{
				return D.RowPadding;
			}
		}
		return 0.0f;
	}

	bool GetAutoRotateForGroup(const FString& GroupName) const
	{
		for (const FAssetZooGroupDef& D : GroupDefinitions)
		{
			if (D.Name.Equals(GroupName, ESearchCase::CaseSensitive))
			{
				return D.bAutoRotateForPacking;
			}
		}
		return true;
	}

	/**
	 * Split meshes that have Nanite enabled into a separate "(Nanite)" group.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Nanite")
	bool bSeparateNaniteMeshes = false;

	/**
	 * Spacing between different groups (Nanite vs Non-Nanite, or multiple user groups).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (ClampMin = "0.0"))
	float GroupPadding = 250.f;

	/**
	* Choose how to align meshes in rows:
	* - **Bounding Box Center:** (default) Uses the center of the mesh's bounding box (X & Y),
	*   which can help when meshes have their pivot in an unusual location.
	* - **Pivot Point:** Uses each mesh's origin/pivot.
	*/
	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	EMeshAlignmentMethod MeshAlignment = EMeshAlignmentMethod::BoundingBox;

	/**
	* Extra horizontal padding (X axis) to be added to the ground plane.
	* Default is 400.0.
	*/
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (ClampMin = "0.0"))
	float GroundPlanePaddingX = 400.0f;

	/**
	 * Extra vertical padding (Y axis) to be added to the ground plane.
	 * Default is 200.0.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (ClampMin = "0.0"))
	float GroundPlanePaddingY = 200.0f;

	/**
	* Lifts spawned meshes above the ground plane (in cm). Best used for planes to avoid z fighting.
	* Default: 1.0 cm.
	*/
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (ClampMin = "0.0"))
	float SetZOffset = 1.0f;

	/**
	* Target maximum row width (in cm) for packing items within a group.
	* 0 = Auto (computed from total area of the group's meshes).
	*/
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (ClampMin = "0.0"))
	float MaxGroupRowWidth = 0.0f;

	/**
	 * Extra (Global) spacing between rows (in cm).
	 * Disabled in UI while 'Use Grouping' is enabled to avoid conflicts.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Layout",
		meta = (ClampMin = "0.0", EditCondition = "!bUseGrouping", DisplayName = "Row Padding (Ungrouped)"))
	float PerRowExtraPadding = 250.0f;

	/** Allow 90 degree auto-rotation for tighter packing when GROUPING is DISABLED. */
	UPROPERTY(Config, EditAnywhere, Category = "Layout",
		meta = (EditCondition = "!bUseGrouping", DisplayName = "Auto-Rotate For Packing (Ungrouped)"))
	bool bUngroupedAutoRotateForPacking = false;

	UPROPERTY(
		Config, EditAnywhere, Category = "Layout",
		meta = (ClampMin = "0.0", ClampMax = "1.0",
			ToolTip = "If an item's width is greater than (Threshold * TargetRowWidth) and we're not at the start of a row, we force a new row so large pieces stay in the back. 0.0 disables; 0.6 means \"if item uses >60% of row width, push to next row.\"")
	)
	float BigItemNewRowThreshold = 0.6f;

	/**
	 * If a user wants to force a certain orientation for all meshes (+X, -X, etc.).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Orientation")
	EForceMeshRotation ForceRotationMode = EForceMeshRotation::Default;

	/**
	* If true, include skeletal meshes in the Asset Zoo.
	*/
	UPROPERTY(Config, EditAnywhere, Category = "Mesh Inclusion")
	bool bIncludeSkeletalMeshes = false;

	/** If true, spawn a camera system (rail plus cine camera) along the ground plane. */
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	bool bSpawnCameraSystem = false;

	/** Hotkey for regenerating the Asset Zoo (default: Ctrl+Shift+R) */
	UPROPERTY(Config, EditAnywhere, Category = "Hotkeys", meta = (DisplayName = "Regenerate Asset Zoo Hotkey"))
	FInputChord RegenerateHotkey = FInputChord(EKeys::R, EModifierKey::Control | EModifierKey::Shift);

	static const UAssetZooMakerSettings* Get()
	{
		return GetDefault<UAssetZooMakerSettings>();
	}

	virtual FName GetCategoryName() const override { return FName("Plugins"); }
	virtual FName GetSectionName() const override { return FName("Asset Zoo Maker"); }
	virtual void PostInitProperties() override;

#if WITH_EDITOR

	virtual void PreEditChange(FProperty* PropertyAboutToChange) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

private:
	TArray<FString> PreviousGroupNames;

#endif
};