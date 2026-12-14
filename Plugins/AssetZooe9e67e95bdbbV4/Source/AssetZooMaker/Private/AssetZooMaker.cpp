// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#include "AssetZooMaker.h"
#include "AssetZooMakerSettings.h"
#include "AssetZooMakerMenus.h"

// Editor & Menu includes
#include "ToolMenus.h"
#include "ToolMenu.h"
#include "ToolMenuSection.h"
#include "ToolMenuEntry.h"
#include "LevelEditor.h"
#include "Editor.h"

// Asset Registry
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TextRenderActor.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "ScopedTransaction.h"
#include "Algo/Reverse.h"

//Hotkey Commands
#include "AssetZooMakerCommands.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/InputBindingManager.h"

// Lights
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"

// Restoring Defaults
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Misc/ConfigCacheIni.h"

// Camera
#include "CineCameraActor.h"
#include "CineCameraComponent.h"

#define LOCTEXT_NAMESPACE "FAssetZooMakerModule"

static bool AZM_IsNaniteEnabled(const UStaticMesh* SM)
{
	if (!SM) return false;
#if (ENGINE_MAJOR_VERSION > 5) || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 2)
	return SM->IsNaniteEnabled();
#else
	return SM->NaniteSettings.bEnabled;
#endif
}

static void ResetAssetZooMakerSettingsToDefaults()
{
	UAssetZooMakerSettings* Settings = GetMutableDefault<UAssetZooMakerSettings>();
	if (!Settings) return;

	Settings->bUseGrouping = false;
	Settings->bSpawnGroupLabels = true;
	Settings->bAlignGroupsAtFrontEdge = true;
	Settings->GroupLabelScale = 300.0f;
	Settings->bParentActorsToGroupLabel = true;
	Settings->GroupDefinitions.Empty();
	Settings->bSeparateNaniteMeshes = false;
	Settings->GroupPadding = 250.0f;
	Settings->MeshAlignment = EMeshAlignmentMethod::BoundingBox;
	Settings->GroundPlanePaddingX = 400.0f;
	Settings->GroundPlanePaddingY = 200.0f;
	Settings->SetZOffset = 1.0f;
	Settings->MaxGroupRowWidth = 0.0f;
	Settings->PerRowExtraPadding = 250.0f;
	Settings->BigItemNewRowThreshold = 0.6f;
	Settings->bUngroupedAutoRotateForPacking = false;
	Settings->ForceRotationMode = EForceMeshRotation::Default;
	Settings->bIncludeSkeletalMeshes = false;
	Settings->bSpawnCameraSystem = false;
	Settings->RegenerateHotkey = FInputChord(EKeys::R, EModifierKey::Control | EModifierKey::Shift);

	Settings->SaveConfig();
	GConfig->Flush(false);

#if WITH_EDITOR
	FPropertyEditorModule& PropModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropModule.NotifyCustomizationModuleChanged();
	Settings->PostEditChange();
#endif

	UE_LOG(LogTemp, Log, TEXT("Asset Zoo Maker: Settings reset to plugin defaults."));
}

void FAssetZooMakerModule::StartupModule()
{
	LoadOmittedMeshes();
	LoadAssignedGroups();
	FAssetZooMakerMenus::Register();
	FAssetZooMakerMenus::RegisterActorContextMenu();
	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAssetZooMakerModule::RegisterMenus)
	);

	FAssetZooMakerCommands::Register();

	PluginCommands = MakeShareable(new FUICommandList);
	PluginCommands->MapAction(
		FAssetZooMakerCommands::Get().RegenerateAssetZoo,
		FExecuteAction::CreateRaw(this, &FAssetZooMakerModule::OnRegenerateCurrentZooClicked)
	);

	{
		FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor");
		LevelEditorModule.GetGlobalLevelEditorActions()->Append(PluginCommands.ToSharedRef());
	}
}

void FAssetZooMakerModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	FAssetZooMakerMenus::Unregister();
}

void FAssetZooMakerModule::LoadOmittedMeshes()
{
	OmittedAssetPaths.Empty();

	TArray<FString> OmittedLines;
	GConfig->GetArray(
		TEXT("/Script/AssetZooMaker.AssetZooOmitted"),
		TEXT("Omitted"),
		OmittedLines,
		GEditorPerProjectIni
	);
	for (const FString& Path : OmittedLines)
	{
		OmittedAssetPaths.Add(Path);
	}
	UE_LOG(LogTemp, Log, TEXT("Loaded %d omitted assets."), OmittedAssetPaths.Num());
}

bool FAssetZooMakerModule::AreAllSelectedAssetsOmitted(const TArray<FAssetData>& SelectedAssets) const
{
	if (SelectedAssets.Num() == 0) return false;
	for (const FAssetData& AD : SelectedAssets)
	{
		FString Path = AD.GetObjectPathString();
		if (!OmittedAssetPaths.Contains(Path))
		{
			return false;
		}
	}
	return true;
}

void FAssetZooMakerModule::OmitAsset(const FString& AssetPath)
{
	if (!OmittedAssetPaths.Contains(AssetPath))
	{
		OmittedAssetPaths.Add(AssetPath);
		TArray<FString> OmittedLines;
		GConfig->GetArray(
			TEXT("/Script/AssetZooMaker.AssetZooOmitted"),
			TEXT("Omitted"),
			OmittedLines,
			GEditorPerProjectIni
		);
		if (!OmittedLines.Contains(AssetPath))
		{
			OmittedLines.Add(AssetPath);
			GConfig->SetArray(
				TEXT("/Script/AssetZooMaker.AssetZooOmitted"),
				TEXT("Omitted"),
				OmittedLines,
				GEditorPerProjectIni
			);
			GConfig->Flush(false, GEditorPerProjectIni);
		}
	}
}

void FAssetZooMakerModule::ReaddOmittedAsset(const FString& AssetPath)
{
	if (OmittedAssetPaths.Contains(AssetPath))
	{
		OmittedAssetPaths.Remove(AssetPath);

		TArray<FString> OmittedLines;
		GConfig->GetArray(
			TEXT("/Script/AssetZooMaker.AssetZooOmitted"),
			TEXT("Omitted"),
			OmittedLines,
			GEditorPerProjectIni
		);
		if (OmittedLines.Remove(AssetPath) > 0)
		{
			GConfig->SetArray(
				TEXT("/Script/AssetZooMaker.AssetZooOmitted"),
				TEXT("Omitted"),
				OmittedLines,
				GEditorPerProjectIni
			);
			GConfig->Flush(false, GEditorPerProjectIni);
		}
	}
}

bool FAssetZooMakerModule::IsOmittedAsset(const FString& AssetPath) const
{
	return OmittedAssetPaths.Contains(AssetPath);
}

void FAssetZooMakerModule::LoadAssignedGroups()
{
	AssignedGroupMap.Empty();

	TArray<FString> GroupLines;
	GConfig->GetArray(
		TEXT("/Script/AssetZooMaker.AssetZooGroups"),
		TEXT("Group"),
		GroupLines,
		GEditorPerProjectIni
	);

	for (const FString& Line : GroupLines)
	{
		FString AssetStr, NameStr;
		if (FParse::Value(*Line, TEXT("Asset="), AssetStr, true) &&
			FParse::Value(*Line, TEXT("Name="), NameStr, true))
		{
			AssignedGroupMap.Add(AssetStr, NameStr);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Loaded %d group assignments."), AssignedGroupMap.Num());
}

void FAssetZooMakerModule::AssignAssetToGroup(const FString& AssetPath, const FString& GroupName)
{
	TArray<FString> GroupLines;
	GConfig->GetArray(
		TEXT("/Script/AssetZooMaker.AssetZooGroups"),
		TEXT("Group"),
		GroupLines,
		GEditorPerProjectIni
	);

	for (int32 i = 0; i < GroupLines.Num(); i++)
	{
		if (GroupLines[i].Contains(FString::Printf(TEXT("Asset=\"%s\""), *AssetPath)))
		{
			GroupLines.RemoveAt(i);
			break;
		}
	}

	if (!GroupName.IsEmpty())
	{
		FString NewLine = FString::Printf(TEXT("(Asset=\"%s\",Name=\"%s\")"), *AssetPath, *GroupName);
		GroupLines.Add(NewLine);
	}

	GConfig->SetArray(
		TEXT("/Script/AssetZooMaker.AssetZooGroups"),
		TEXT("Group"),
		GroupLines,
		GEditorPerProjectIni
	);
	GConfig->Flush(false, GEditorPerProjectIni);

	if (GroupName.IsEmpty())
	{
		AssignedGroupMap.Remove(AssetPath);
	}
	else
	{
		AssignedGroupMap.Add(AssetPath, GroupName);
	}
	UE_LOG(LogTemp, Log, TEXT("Assigned %s to group '%s'."), *AssetPath, *GroupName);
}

void FAssetZooMakerModule::RenameGroupInConfig(const FString& OldName, const FString& NewName)
{
	TArray<FString> GroupLines;
	GConfig->GetArray(
		TEXT("/Script/AssetZooMaker.AssetZooGroups"),
		TEXT("Group"),
		GroupLines,
		GEditorPerProjectIni
	);

	bool bChanged = false;
	for (FString& Line : GroupLines)
	{
		FString AssetStr, AssignedName;
		if (FParse::Value(*Line, TEXT("Asset="), AssetStr, /*bQuoted=*/true) &&
			FParse::Value(*Line, TEXT("Name="), AssignedName, /*bQuoted=*/true))
		{
			if (AssignedName.Equals(OldName, ESearchCase::CaseSensitive))
			{
				Line = FString::Printf(TEXT("(Asset=\"%s\",Name=\"%s\")"), *AssetStr, *NewName);
				bChanged = true;
			}
		}
	}

	if (bChanged)
	{
		GConfig->SetArray(
			TEXT("/Script/AssetZooMaker.AssetZooGroups"),
			TEXT("Group"),
			GroupLines,
			GEditorPerProjectIni
		);
		GConfig->Flush(false, GEditorPerProjectIni);

		for (auto& Pair : AssignedGroupMap)
		{
			FString& GroupVal = Pair.Value;
			if (GroupVal.Equals(OldName, ESearchCase::CaseSensitive))
			{
				GroupVal = NewName;
			}
		}

		UE_LOG(LogTemp, Log, TEXT("Renamed group '%s' -> '%s' in config & memory."), *OldName, *NewName);
	}
}

void FAssetZooMakerModule::RegisterMenus()
{
	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAssetZooMakerModule::RegisterMenusImpl)
	);
}

void FAssetZooMakerModule::RegisterMenusImpl()
{
	UToolMenu* ToolsMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
	if (!ToolsMenu) return;

	FToolMenuSection& Section = ToolsMenu->AddSection(
		"AssetZooMakerSection",
		LOCTEXT("AssetZooMakerSection", "Asset Zoo Maker")
	);

	Section.AddSubMenu(
		"AssetZooMakerSubMenu",
		LOCTEXT("AssetZooMakerSubMenuLabel", "Asset Zoo Maker"),
		LOCTEXT("AssetZooMakerSubMenuTooltip", "Generate an Asset Zoo"),
		FNewToolMenuDelegate::CreateRaw(this, &FAssetZooMakerModule::PopulateAssetZooMakerSubMenu)
	);
}

void FAssetZooMakerModule::PopulateAssetZooMakerSubMenu(UToolMenu* InMenu)
{
	FToolMenuSection& SubMenuSection = InMenu->AddSection(
		"AssetZooMakerSubMenuSection",
		LOCTEXT("AssetZooMakerSubMenuSection", "Create Options")
	);

	SubMenuSection.AddMenuEntry(
		"CreateAssetZoo",
		LOCTEXT("CreateAssetZoo", "Create Asset Zoo"),
		LOCTEXT("CreateAssetZooTooltip", "Generate an Asset Zoo of all static meshes in /Game, except those omitted."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateRaw(this, &FAssetZooMakerModule::OnCreateAssetZooClicked))
	);

	SubMenuSection.AddMenuEntry(
		"CreateAssetZooPlusLighting",
		LOCTEXT("CreateAssetZooPlusLighting", "Create Asset Zoo + Lighting"),
		LOCTEXT("CreateAssetZooPlusLightingTooltip", "Generate an Asset Zoo with a movable directional light, skylight, etc."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateRaw(this, &FAssetZooMakerModule::OnCreateAssetZooPlusLightingClicked))
	);

	SubMenuSection.AddMenuEntry(
		"RegenerateAssetZoo",
		LOCTEXT("RegenerateAssetZoo", "Regenerate Current Asset Zoo"),
		LOCTEXT("RegenerateAssetZooTooltip", "Destroy the previously spawned Asset Zoo actors, then re-create them with updated settings."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateRaw(this, &FAssetZooMakerModule::OnRegenerateCurrentZooClicked))
	);

	{
		FToolMenuSection& ResetSection = InMenu->AddSection(
			"AssetZooMakerResetDefaultsSection",
			LOCTEXT("AssetZooMakerResetDefaultsSection", "Settings")
		);

		ResetSection.AddMenuEntry(
			"ResetSettingsToDefaults",
			LOCTEXT("ResetSettingsToDefaults", "Restore Settings to Defaults"),
			LOCTEXT("ResetSettingsToDefaultsTooltip", "Reset all Asset Zoo Maker settings to the plugin's compiled defaults."),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateStatic(&ResetAssetZooMakerSettingsToDefaults))
		);
	}
}

void FAssetZooMakerModule::OnCreateAssetZooClicked()
{
	if (!GEditor) return;

	EAppReturnType::Type ReturnType = FMessageDialog::Open(
		EAppMsgType::OkCancel,
		LOCTEXT("ConfirmAssetZooCreation", "Add Asset Zoo to current level?")
	);

	if (ReturnType == EAppReturnType::Ok)
	{
		if (!GEditor) return;

		const FScopedTransaction Transaction(
			NSLOCTEXT("AssetZooMakerModule", "CreateAssetZoo", "Create Asset Zoo")
		);

		UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
		if (!EditorWorld) return;

		EditorWorld->Modify();

		CreateAssetZoo(false);
	}
}

void FAssetZooMakerModule::OnCreateAssetZooPlusLightingClicked()
{
	EAppReturnType::Type ReturnType = FMessageDialog::Open(
		EAppMsgType::OkCancel,
		LOCTEXT("ConfirmAssetZooCreationLighting", "Add Asset Zoo to current level?")
	);

	if (ReturnType == EAppReturnType::Ok)
	{
		if (!GEditor) return;

		const FScopedTransaction Transaction(
			NSLOCTEXT("AssetZooMakerModule", "CreateAssetZooLighting", "Create Asset Zoo + Lighting")
		);

		UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
		if (!EditorWorld) return;

		EditorWorld->Modify();

		CreateAssetZoo(true);
	}
}

void FAssetZooMakerModule::OnRegenerateCurrentZooClicked()
{
	if (!GEditor) return;
	UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
	if (!EditorWorld) return;

	bool bFoundAssetZoo = false;
	for (TActorIterator<AActor> It(EditorWorld); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor && Actor->Tags.Contains("AssetZooActor"))
		{
			bFoundAssetZoo = true;
			break;
		}
	}

	if (!bFoundAssetZoo)
	{
		FMessageDialog::Open(
			EAppMsgType::Ok,
			NSLOCTEXT("AssetZooMakerModule", "NoAssetZooFound", "Please create an Asset Zoo first.")
		);
		return;
	}

	const FScopedTransaction Transaction(
		NSLOCTEXT("AssetZooMakerModule", "RegenerateZoo", "Regenerate Current Asset Zoo")
	);

	EditorWorld->Modify();

	RemoveAllZooActors();

	CreateAssetZoo(false);

	GEditor->SelectNone(true, true, false);
	GEditor->NoteSelectionChange();
}

void FAssetZooMakerModule::RemoveAllZooActors()
{
	if (!GEditor) return;
	UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
	if (!EditorWorld) return;

	TArray<AActor*> ActorsToRemove;
	for (TActorIterator<AActor> It(EditorWorld); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor && Actor->Tags.Contains("AssetZooActor"))
		{
			ActorsToRemove.Add(Actor);
		}
	}

	for (AActor* Actor : ActorsToRemove)
	{
		Actor->Modify();

		EditorWorld->DestroyActor(Actor);
	}

	EditorWorld->MarkPackageDirty();
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS, true);
}

void FAssetZooMakerModule::CreateAssetZoo(bool bWithLighting)
{
	LoadOmittedMeshes();
	LoadAssignedGroups();

	if (!GEditor) return;
	UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
	if (!EditorWorld) return;

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	FARFilter Filter;
	Filter.ClassPaths.Add(UStaticMesh::StaticClass()->GetClassPathName());
	Filter.PackagePaths.Add("/Game");
	Filter.bRecursivePaths = true;

	TArray<FAssetData> FoundAssets;
	AssetRegistryModule.Get().GetAssets(Filter, FoundAssets);

	if (FoundAssets.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("No static meshes found in /Game!"));
		return;
	}

	struct FMeshInfo
	{
		bool bIsSkeletal = false;
		UStaticMesh* StaticMeshPtr = nullptr;
		USkeletalMesh* SkeletalMeshPtr = nullptr;
		float Volume;
		FBox  BBox;
		FString AssetPath;
	};

	TArray<FMeshInfo> AllMeshes;
	AllMeshes.Reserve(FoundAssets.Num());

	for (FAssetData& AD : FoundAssets)
	{
		FString AssetPath = AD.GetObjectPathString();
		if (IsOmittedAsset(AssetPath))
		{
			UE_LOG(LogTemp, Log, TEXT("Skipping omitted mesh: %s"), *AssetPath);
			continue;
		}

		if (UStaticMesh* SM = Cast<UStaticMesh>(AD.GetAsset()))
		{
			FBox LocalBox = SM->GetBoundingBox();
			FVector Extent = LocalBox.GetExtent();

			const float MinDim = 1.f;
			Extent.X = FMath::Max(Extent.X, MinDim);
			Extent.Y = FMath::Max(Extent.Y, MinDim);
			Extent.Z = FMath::Max(Extent.Z, MinDim);

			float Volume = (Extent.X * 2.f) * (Extent.Y * 2.f) * (Extent.Z * 2.f);

			FMeshInfo Info;
			Info.bIsSkeletal = false;
			Info.StaticMeshPtr = SM;
			Info.SkeletalMeshPtr = nullptr;
			Info.Volume = Volume;
			Info.BBox = LocalBox;
			Info.AssetPath = AssetPath;
			AllMeshes.Add(Info);
		}
	}

	const UAssetZooMakerSettings* Settings = UAssetZooMakerSettings::Get();
	if (Settings->bIncludeSkeletalMeshes)
	{
		FARFilter SkelFilter;
		SkelFilter.ClassPaths.Add(USkeletalMesh::StaticClass()->GetClassPathName());
		SkelFilter.PackagePaths.Add("/Game");
		SkelFilter.bRecursivePaths = true;

		TArray<FAssetData> FoundSkeletalAssets;
		AssetRegistryModule.Get().GetAssets(SkelFilter, FoundSkeletalAssets);

		for (FAssetData& AD : FoundSkeletalAssets)
		{
			FString AssetPath = AD.GetObjectPathString();
			if (IsOmittedAsset(AssetPath))
			{
				UE_LOG(LogTemp, Log, TEXT("Skipping omitted skeletal mesh: %s"), *AssetPath);
				continue;
			}
			if (USkeletalMesh* SK = Cast<USkeletalMesh>(AD.GetAsset()))
			{
				FBoxSphereBounds Bounds = SK->GetBounds();
				FBox BBox(Bounds.Origin - Bounds.BoxExtent, Bounds.Origin + Bounds.BoxExtent);
				FVector Extent = BBox.GetExtent();
				const float MinDim = 1.f;
				Extent.X = FMath::Max(Extent.X, MinDim);
				Extent.Y = FMath::Max(Extent.Y, MinDim);
				Extent.Z = FMath::Max(Extent.Z, MinDim);
				float Volume = (Extent.X * 2.f) * (Extent.Y * 2.f) * (Extent.Z * 2.f);

				FMeshInfo Info;
				Info.bIsSkeletal = true;
				Info.StaticMeshPtr = nullptr;
				Info.SkeletalMeshPtr = SK;
				Info.Volume = Volume;
				Info.BBox = BBox;
				Info.AssetPath = AssetPath;
				AllMeshes.Add(Info);
			}
		}
	}

	if (AllMeshes.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("All found meshes were omitted or invalid."));
		return;
	}

	TArray<FMeshInfo> SkeletalMeshes;
	for (int32 i = AllMeshes.Num() - 1; i >= 0; i--)
	{
		if (AllMeshes[i].bIsSkeletal)
		{
			SkeletalMeshes.Add(AllMeshes[i]);
			AllMeshes.RemoveAt(i);
		}
	}

	bool bUseGroups = Settings->bUseGrouping;
	bool bSeparateNanite = Settings->bSeparateNaniteMeshes;
	float GroupPaddingVal = Settings->GroupPadding;
	EForceMeshRotation RotMode = Settings->ForceRotationMode;
	EMeshAlignmentMethod AlignmentMethod = Settings->MeshAlignment;

	auto GetForcedRotation = [&](EForceMeshRotation Mode) -> FRotator
		{
			switch (Mode)
			{
			case EForceMeshRotation::PlusX:   return FRotator(0, 0, 0);
			case EForceMeshRotation::MinusX:  return FRotator(0, 180, 0);
			case EForceMeshRotation::PlusY:   return FRotator(0, 90, 0);
			case EForceMeshRotation::MinusY:  return FRotator(0, -90, 0);
			case EForceMeshRotation::Default:
			default:                          return FRotator(0, 180, 0);
			}
		};
	FRotator ForcedRot = GetForcedRotation(RotMode);

	auto ComputeRotatedBoxXY = [](const FBox& Box, const FRotator& Rot, FVector2D& OutCenterXY, FVector2D& OutHalfSizeXY)
		{
			TArray<FVector> Pts;
			Pts.Reserve(4);
			Pts.Add(FVector(Box.Min.X, Box.Min.Y, 0.f));
			Pts.Add(FVector(Box.Min.X, Box.Max.Y, 0.f));
			Pts.Add(FVector(Box.Max.X, Box.Min.Y, 0.f));
			Pts.Add(FVector(Box.Max.X, Box.Max.Y, 0.f));

			const FRotationMatrix R(Rot);

			FVector2D NewMin(FLT_MAX, FLT_MAX);
			FVector2D NewMax(-FLT_MAX, -FLT_MAX);

			for (FVector Pt : Pts)
			{
				Pt = R.TransformVector(Pt);
				NewMin.X = FMath::Min(NewMin.X, Pt.X);
				NewMin.Y = FMath::Min(NewMin.Y, Pt.Y);
				NewMax.X = FMath::Max(NewMax.X, Pt.X);
				NewMax.Y = FMath::Max(NewMax.Y, Pt.Y);
			}

			OutCenterXY = FVector2D((NewMin.X + NewMax.X) * 0.5f, (NewMin.Y + NewMax.Y) * 0.5f);
			OutHalfSizeXY = FVector2D((NewMax.X - NewMin.X) * 0.5f, (NewMax.Y - NewMin.Y) * 0.5f);
		};

	TMap<FString, TArray<FMeshInfo>> GroupedMeshes;

	if (bUseGroups && Settings->GetGroupNamesArray().Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Asset Zoo Maker: bUseGrouping is enabled but no GroupDefinitions are defined. Falling back to 'Ungrouped'."));
	}

	if (bUseGroups && AssignedGroupMap.Num() > 0)
	{
		const TArray<FString> ValidNames = Settings->GetGroupNamesArray();

		TMap<FString, TArray<FMeshInfo>> BaseGroups;
		for (FMeshInfo& MI : AllMeshes)
		{
			FString* FoundGroup = AssignedGroupMap.Find(MI.AssetPath);
			if (FoundGroup && ValidNames.Contains(*FoundGroup))
			{
				BaseGroups.FindOrAdd(*FoundGroup).Add(MI);
			}
			else
			{
				BaseGroups.FindOrAdd(TEXT("Ungrouped")).Add(MI);
			}
		}
		for (auto& Pair : BaseGroups)
		{
			FString GroupName = Pair.Key;
			TArray<FMeshInfo>& MeshList = Pair.Value;
			if (bSeparateNanite)
			{
				TArray<FMeshInfo> NaniteList;
				TArray<FMeshInfo> NonNaniteList;
				for (FMeshInfo& M : MeshList)
				{
					if (!M.bIsSkeletal && AZM_IsNaniteEnabled(M.StaticMeshPtr))
					{
						NaniteList.Add(M);
					}
					else
					{
						NonNaniteList.Add(M);
					}
				}
				if (NonNaniteList.Num() > 0)
				{
					GroupedMeshes.FindOrAdd(GroupName) = NonNaniteList;
				}
				if (NaniteList.Num() > 0)
				{
					GroupedMeshes.FindOrAdd(GroupName + TEXT(" (Nanite)")) = NaniteList;
				}
			}
			else
			{
				GroupedMeshes.FindOrAdd(GroupName) = MeshList;
			}
		}
	}
	else
	{
		TArray<FMeshInfo> NaniteList;
		TArray<FMeshInfo> NonNaniteList;

		if (bSeparateNanite)
		{
			for (FMeshInfo& M : AllMeshes)
			{
				if (!M.bIsSkeletal && AZM_IsNaniteEnabled(M.StaticMeshPtr))
				{
					NaniteList.Add(M);
				}
				else
				{
					NonNaniteList.Add(M);
				}
			}
		}
		else
		{
			NonNaniteList = AllMeshes;
		}

		GroupedMeshes.FindOrAdd(TEXT("Ungrouped")) = NonNaniteList;
		if (NaniteList.Num() > 0)
		{
			GroupedMeshes.FindOrAdd(TEXT("Ungrouped (Nanite)")) = NaniteList;
		}
	}

	if (SkeletalMeshes.Num() > 0)
	{
		GroupedMeshes.FindOrAdd(TEXT("Skeletal Meshes")) = SkeletalMeshes;
	}

	auto SpawnGroupMultiRow = [&](const TArray<FMeshInfo>& Meshes, float StartX, float StartY, const FString& FolderName,
		float& OutMinX, float& OutMaxX, float& OutMinY, float& OutMaxY, TArray<AActor*>& OutSpawnedActors) -> int32
		{
			const FString& DisplayGroupName = FolderName;
			FString OptionsGroupName = FolderName;
			if (OptionsGroupName.EndsWith(TEXT(" (Nanite)")))
			{
				OptionsGroupName.LeftChopInline(9, EAllowShrinking::No);
			}

			OutMinX = FLT_MAX; OutMaxX = -FLT_MAX;
			OutMinY = FLT_MAX; OutMaxY = -FLT_MAX;

			const int32 Count = Meshes.Num();
			if (Count <= 0) return 0;

			const float DragonFist = 50.f;

			const bool bAllowRotateForThisGroup = UAssetZooMakerSettings::Get()->bUseGrouping
				? UAssetZooMakerSettings::Get()->GetAutoRotateForGroup(OptionsGroupName)
				: UAssetZooMakerSettings::Get()->bUngroupedAutoRotateForPacking;

			struct FItemDims
			{
				const FMeshInfo* MI;
				FVector2D CenterXY;
				FVector2D HalfXY;
				float W;
				float H;
				float YawOffsetDeg;
			};

			TArray<FItemDims> Dims;
			Dims.Reserve(Count);

			auto EvalRot = [&](const FMeshInfo& MI, const FRotator& Rot, FVector2D& OutCenterXY, FVector2D& OutHalfXY)
				{
					if (AlignmentMethod == EMeshAlignmentMethod::BoundingBox)
					{
						ComputeRotatedBoxXY(MI.BBox, Rot, OutCenterXY, OutHalfXY);
					}
					else
					{
						const FVector Ext = MI.BBox.GetExtent();
						OutHalfXY = FVector2D(Ext.X, Ext.Y);
						const FVector C = MI.BBox.GetCenter();
						OutCenterXY = FVector2D(C.X, C.Y);
					}
				};

			for (const FMeshInfo& MI : Meshes)
			{
				FVector2D C0, H0;
				const FRotator Rot0 = ForcedRot;
				EvalRot(MI, Rot0, C0, H0);
				const float W0 = (H0.X * 2.f) + DragonFist;
				const float Ht0 = (H0.Y * 2.f) + DragonFist;

				FVector2D C1, H1;
				const FRotator Rot1 = ForcedRot + FRotator(0.f, 90.f, 0.f);
				EvalRot(MI, Rot1, C1, H1);
				const float W1 = (H1.X * 2.f) + DragonFist;
				const float Ht1 = (H1.Y * 2.f) + DragonFist;

				const bool bTryRotate = bAllowRotateForThisGroup && !MI.bIsSkeletal;

				FItemDims E;
				E.MI = &MI;

				if (bTryRotate && (W1 < W0 || (FMath::IsNearlyEqual(W1, W0) && Ht1 < Ht0)))
				{
					E.CenterXY = C1; E.HalfXY = H1; E.W = W1; E.H = Ht1; E.YawOffsetDeg = 90.f;
				}
				else
				{
					E.CenterXY = C0; E.HalfXY = H0; E.W = W0; E.H = Ht0; E.YawOffsetDeg = 0.f;
				}

				Dims.Add(E);
			}

			double TotalArea = 0.0;
			for (const FItemDims& E : Dims) { TotalArea += (double)E.W * (double)E.H; }

			float TargetRowWidth = Settings->MaxGroupRowWidth;
			if (TargetRowWidth <= 0.f)
			{
				TargetRowWidth = FMath::Sqrt((float)TotalArea);
				TargetRowWidth *= 1.15f;
				TargetRowWidth = FMath::Clamp(TargetRowWidth, 2000.f, 60000.f);
			}

			float RowGap = 0.f;
			if (Settings->bUseGrouping)
			{
				RowGap = Settings->GetRowPaddingForGroup(OptionsGroupName);
			}
			else
			{
				RowGap = Settings->PerRowExtraPadding;
			}

			Dims.Sort([](const FItemDims& A, const FItemDims& B)
				{
					const double AreaA = (double)A.W * (double)A.H;
					const double AreaB = (double)B.W * (double)B.H;
					return AreaA > AreaB;
				});

			float CurrentRowWidth = 0.f;
			float CurrentRowHeight = 0.f;
			float RowYAccum = 0.f;

			int32 Spawned = 0;

			for (const FItemDims& E : Dims)
			{
				const float BigThreshold = Settings->BigItemNewRowThreshold;
				const bool bTooWideForFront = (BigThreshold > 0.f) && (E.W > TargetRowWidth * BigThreshold);

				if ((CurrentRowWidth > 0.f && (CurrentRowWidth + E.W) > TargetRowWidth) ||
					(CurrentRowWidth > 0.f && bTooWideForFront))
				{
					RowYAccum += CurrentRowHeight + RowGap;
					CurrentRowWidth = 0.f;
					CurrentRowHeight = 0.f;
				}

				const float cellCenterX = CurrentRowWidth + (E.W * 0.5f);
				const float cellCenterY = RowYAccum + (E.H * 0.5f);

				const float worldX = StartX + cellCenterX;
				const float worldY = StartY - cellCenterY;

				const float zOffset = -E.MI->BBox.Min.Z + Settings->SetZOffset;
				FVector baseLoc(worldX, worldY, zOffset);
				FVector finalLoc = baseLoc;

				if (AlignmentMethod == EMeshAlignmentMethod::BoundingBox)
				{
					finalLoc.X -= E.CenterXY.X;
					finalLoc.Y -= E.CenterXY.Y;
				}

				const FRotator FinalRot = ForcedRot + FRotator(0.f, E.YawOffsetDeg, 0.f);
				if (E.MI->bIsSkeletal)
				{
					ASkeletalMeshActor* SkeletalActor = EditorWorld->SpawnActor<ASkeletalMeshActor>(finalLoc, FinalRot);
					if (SkeletalActor)
					{
						SkeletalActor->Modify();
						SkeletalActor->Tags.Add("AssetZooActor");
						SkeletalActor->GetSkeletalMeshComponent()->SetSkeletalMesh(E.MI->SkeletalMeshPtr);
						SkeletalActor->SetActorLabel(E.MI->SkeletalMeshPtr->GetName());
						SkeletalActor->SetFolderPath(FName(*FolderName));
						OutSpawnedActors.Add(SkeletalActor);

						if (bUseGroups && Settings->bParentActorsToGroupLabel)
						{
							if (USceneComponent* Root = SkeletalActor->GetRootComponent())
							{
								Root->SetMobility(EComponentMobility::Movable);
							}
						}

					}
				}
				else
				{
					AStaticMeshActor* Actor = EditorWorld->SpawnActor<AStaticMeshActor>(finalLoc, FinalRot);
					if (Actor)
					{
						Actor->Modify();
						Actor->Tags.Add("AssetZooActor");
						Actor->GetStaticMeshComponent()->SetStaticMesh(E.MI->StaticMeshPtr);
						Actor->SetActorLabel(E.MI->StaticMeshPtr->GetName());
						Actor->SetFolderPath(FName(*FolderName));
						OutSpawnedActors.Add(Actor);

						if (bUseGroups && Settings->bParentActorsToGroupLabel)
						{
							if (USceneComponent* Root = Actor->GetRootComponent())
							{
								Root->SetMobility(EComponentMobility::Movable);
							}
						}
					}
				}

				const float halfX = E.HalfXY.X + (DragonFist * 0.5f);
				const float halfY = E.HalfXY.Y + (DragonFist * 0.5f);
				const float localMinX = finalLoc.X - halfX;
				const float localMaxX = finalLoc.X + halfX;
				const float localMinY = finalLoc.Y - halfY;
				const float localMaxY = finalLoc.Y + halfY;

				OutMinX = FMath::Min(OutMinX, localMinX);
				OutMaxX = FMath::Max(OutMaxX, localMaxX);
				OutMinY = FMath::Min(OutMinY, localMinY);
				OutMaxY = FMath::Max(OutMaxY, localMaxY);

				CurrentRowWidth += E.W;
				CurrentRowHeight = FMath::Max(CurrentRowHeight, E.H);

				Spawned++;
			}
			return Spawned;
		};

	float GlobalMinX = FLT_MAX, GlobalMaxX = -FLT_MAX;
	float GlobalMinY = FLT_MAX, GlobalMaxY = -FLT_MAX;

	auto CombineBounds = [&](float inMinX, float inMaxX, float inMinY, float inMaxY)
		{
			GlobalMinX = FMath::Min(GlobalMinX, inMinX);
			GlobalMaxX = FMath::Max(GlobalMaxX, inMaxX);
			GlobalMinY = FMath::Min(GlobalMinY, inMinY);
			GlobalMaxY = FMath::Max(GlobalMaxY, inMaxY);
		};

	TArray<FString> GroupKeys;
	GroupedMeshes.GetKeys(GroupKeys);
	GroupKeys.Sort();
	Algo::Reverse(GroupKeys);
	if (GroupKeys.Remove(TEXT("Ungrouped")) > 0)
	{
		GroupKeys.Add(TEXT("Ungrouped"));
	}

	float StartX = 0.f;
	int32 TotalSpawned = 0;

	bool bWantsFrontAlign = bUseGroups ? Settings->bAlignGroupsAtFrontEdge : true;
	bool bHasFrontLine = false;
	float TargetFrontMinY = 0.f;

	for (const FString& GroupName : GroupKeys)
	{
		TArray<FMeshInfo>& MeshArray = GroupedMeshes[GroupName];
		MeshArray.Sort([](const FMeshInfo& A, const FMeshInfo& B) { return A.Volume > B.Volume; });

		const float StartXReserved = StartX;

		float MinX, MaxX, MinY, MaxY;
		TArray<AActor*> SpawnedThisGroup;
		int32 Count = SpawnGroupMultiRow(MeshArray, StartX, 0.f, GroupName, MinX, MaxX, MinY, MaxY, SpawnedThisGroup);
		TotalSpawned += Count;

		if (Count > 0)
		{
			if (bWantsFrontAlign)
			{
				if (!bHasFrontLine)
				{
					TargetFrontMinY = MinY;
					bHasFrontLine = true;
				}
				else
				{
					const float DeltaY = TargetFrontMinY - MinY;
					if (!FMath::IsNearlyZero(DeltaY))
					{
						for (AActor* A : SpawnedThisGroup)
						{
							if (A) { A->AddActorWorldOffset(FVector(0.f, DeltaY, 0.f)); }
						}
						MinY += DeltaY;
						MaxY += DeltaY;
					}
				}
			}

			bool bShouldLabelThisGroup = false;
			if (bUseGroups && Settings->bSpawnGroupLabels) { bShouldLabelThisGroup = true; }
			else if (!bUseGroups && bSeparateNanite) { bShouldLabelThisGroup = true; }

			ATextRenderActor* LabelActor = nullptr;
			if (bShouldLabelThisGroup)
			{
				const float LabelX = (MinX + MaxX) * 0.5f;
				const float LabelY = MinY - 400.f;
				const float LabelZ = 10.f;

				const FRotator TextRotation(90.f, -90.f, 0.f);
				LabelActor = EditorWorld->SpawnActor<ATextRenderActor>(FVector(LabelX, LabelY, LabelZ), TextRotation);
				if (LabelActor)
				{
					LabelActor->Tags.Add("AssetZooActor");
					UTextRenderComponent* TR = LabelActor->GetTextRender();
					TR->SetText(FText::FromString(GroupName));
					TR->SetHorizontalAlignment(EHTA_Center);
					TR->SetWorldSize(Settings->GroupLabelScale);
					LabelActor->SetFolderPath(FName(*GroupName));

					TR->RecreateRenderState_Concurrent();
					FVector Origin, BoxExtent;
					LabelActor->GetActorBounds(false, Origin, BoxExtent);

					const float LabelMinX = Origin.X - BoxExtent.X;
					const float LabelMaxX = Origin.X + BoxExtent.X;
					const float LabelMinY = Origin.Y - BoxExtent.Y;
					const float LabelMaxY = Origin.Y + BoxExtent.Y;

					MinX = FMath::Min(MinX, LabelMinX);
					MaxX = FMath::Max(MaxX, LabelMaxX);
					MinY = FMath::Min(MinY, LabelMinY);
					MaxY = FMath::Max(MaxY, LabelMaxY);
				}
			}

			if (MinX < StartXReserved)
			{
				const float ShiftX = StartXReserved - MinX;
				for (AActor* A : SpawnedThisGroup)
				{
					if (A) { A->AddActorWorldOffset(FVector(ShiftX, 0.f, 0.f)); }
				}
				if (LabelActor)
				{
					LabelActor->AddActorWorldOffset(FVector(ShiftX, 0.f, 0.f));
				}
				MinX += ShiftX;
				MaxX += ShiftX;
			}

			if (bUseGroups && Settings->bParentActorsToGroupLabel && LabelActor)
			{
				LabelActor->Tags.AddUnique("AssetZooGroupRoot");

				if (USceneComponent* ParentComp = LabelActor->GetRootComponent())
				{
					ParentComp->SetMobility(EComponentMobility::Movable);
				}
				LabelActor->Modify();
				{
					if (USceneComponent* ParentRoot = LabelActor->GetRootComponent())
					{
						ParentRoot->SetMobility(EComponentMobility::Movable);
					}
					LabelActor->SetFlags(RF_Transactional);
					LabelActor->Modify();

					for (AActor* Child : SpawnedThisGroup)
					{
						if (!Child || Child == LabelActor) continue;

						Child->SetFlags(RF_Transactional);
						Child->Modify();

						if (USceneComponent* ChildRoot = Child->GetRootComponent())
						{
							ChildRoot->SetMobility(EComponentMobility::Movable);

							if (USceneComponent* ParentRoot = LabelActor->GetRootComponent())
							{
								const FAttachmentTransformRules Rules(EAttachmentRule::KeepWorld, false);
								ChildRoot->AttachToComponent(ParentRoot, Rules, NAME_None);
							}
						}
					}
				}
			}

			CombineBounds(MinX, MaxX, MinY, MaxY);
			StartX = MaxX + GroupPaddingVal;
		}
	}

	if (TotalSpawned > 0)
	{
		float PlaneWidth = (GlobalMaxX - GlobalMinX) + Settings->GroundPlanePaddingX;
		float PlaneHeight = (GlobalMaxY - GlobalMinY) + Settings->GroundPlanePaddingY;
		float CenterX = (GlobalMinX + GlobalMaxX) * 0.5f;
		float CenterY = (GlobalMinY + GlobalMaxY) * 0.5f;

		UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		if (PlaneMesh)
		{
			AStaticMeshActor* Floor = EditorWorld->SpawnActor<AStaticMeshActor>(FVector(CenterX, CenterY, 0.f), FRotator::ZeroRotator);
			if (Floor)
			{
				Floor->Tags.Add("AssetZooActor");
				Floor->SetActorLabel(TEXT("AssetZooFloor"));
				Floor->GetStaticMeshComponent()->SetStaticMesh(PlaneMesh);

				float ScaleX = PlaneWidth / 100.f;
				float ScaleY = PlaneHeight / 100.f;
				Floor->SetActorScale3D(FVector(ScaleX, ScaleY, 1.f));

				Floor->SetFolderPath(FName(TEXT("AssetZoo")));

				static const TCHAR* GridMatPath = TEXT("/AssetZooMaker/Materials/M_Grid.M_Grid");
				UMaterialInterface* GridMat = LoadObject<UMaterialInterface>(nullptr, GridMatPath);
				if (GridMat)
				{
					Floor->GetStaticMeshComponent()->SetMaterial(0, GridMat);
				}
			}
		}
		if (Settings->bSpawnCameraSystem)
		{
			FVector RailStart(GlobalMinX, GlobalMinY - 500.f, 300.f);
			FVector RailEnd(GlobalMaxX, GlobalMinY - 500.f, 300.f);

			AAssetZooCameraRig* CameraRig = EditorWorld->SpawnActor<AAssetZooCameraRig>(RailStart, FRotator::ZeroRotator);
			if (CameraRig)
			{
				CameraRig->Tags.Add("AssetZooActor");
				CameraRig->SetActorLabel(TEXT("AssetZooCameraRig"));
				CameraRig->bUseManualSpline = false;
				CameraRig->bFlipRail = true;
				CameraRig->SetRailEndpoints(RailStart, RailEnd);
				CameraRig->bOrientToRail = false;
				CameraRig->CameraOffsetZ = 100.f;
				CameraRig->CameraPitch = -10.f;
				CameraRig->CameraPosition = 0.f;
				CameraRig->RailOffsetY = 0.f;

				if (CameraRig->CineCameraComponent)
				{
					CameraRig->CineCameraComponent->SetCurrentFocalLength(22.f);
					CameraRig->CineCameraComponent->SetCurrentAperture(4.f);
				}

				CameraRig->RerunConstructionScripts();
			}
		}
	}

	if (bWithLighting)
	{
		ADirectionalLight* DirLight = EditorWorld->SpawnActor<ADirectionalLight>(
			FVector(0, 0, 0),
			FRotator(-90.f, -60.f, 90.f)
		);
		if (DirLight)
		{
			if (USceneComponent* RootC = DirLight->GetRootComponent())
			{
				RootC->SetMobility(EComponentMobility::Movable);
			}
			if (UDirectionalLightComponent* DirC = Cast<UDirectionalLightComponent>(DirLight->GetLightComponent()))
			{
				DirC->SetMobility(EComponentMobility::Movable);
				DirC->SetIntensity(2.f);
			}
			DirLight->SetFolderPath(FName(TEXT("Lighting")));
		}

		ASkyLight* SkyLight = EditorWorld->SpawnActor<ASkyLight>(FVector(0, 0, 0), FRotator::ZeroRotator);
		if (SkyLight)
		{
			if (USceneComponent* RootC = SkyLight->GetRootComponent())
			{
				RootC->SetMobility(EComponentMobility::Movable);
			}
			if (USkyLightComponent* SkyC = SkyLight->GetLightComponent())
			{
				SkyC->SetMobility(EComponentMobility::Movable);
				SkyC->bRealTimeCapture = false;
			}
			SkyLight->SetFolderPath(FName(TEXT("Lighting")));
		}

		AActor* SkyAtmosphere = EditorWorld->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (SkyAtmosphere)
		{
			SkyAtmosphere->SetFolderPath(FName(TEXT("Lighting")));
		}

		APostProcessVolume* PPVol = EditorWorld->SpawnActor<APostProcessVolume>(FVector(0, 0, 0), FRotator::ZeroRotator);
		if (PPVol)
		{
			PPVol->bUnbound = true;
			PPVol->Settings.bOverride_AutoExposureMethod = true;
			PPVol->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
			PPVol->Settings.bOverride_AutoExposureBias = true;
			PPVol->Settings.AutoExposureBias = 13.0f;
			PPVol->SetFolderPath(FName(TEXT("Lighting")));
		}
	}

	UE_LOG(LogTemp, Log, TEXT("Asset Zoo creation complete! Spawned %d meshes."), TotalSpawned);
}

#undef LOCTEXT_NAMESPACE
IMPLEMENT_MODULE(FAssetZooMakerModule, AssetZooMaker)