// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#include "AssetZooMakerMenus.h"

#include "ToolMenus.h"
#include "ToolMenu.h"
#include "ToolMenuSection.h"
#include "ToolMenuEntry.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "AssetRegistry/AssetData.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "AssetZooMaker.h"
#include "AssetZooMakerSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"

#define LOCTEXT_NAMESPACE "FAssetZooMakerMenus"

static UStaticMesh* FindStaticMeshInActor(AActor* Actor)
{
	if (!Actor) return nullptr;

	if (AStaticMeshActor* SMActor = Cast<AStaticMeshActor>(Actor))
	{
		if (SMActor->GetStaticMeshComponent())
		{
			return SMActor->GetStaticMeshComponent()->GetStaticMesh();
		}
		return nullptr;
	}

	if (UStaticMeshComponent* SMC = Actor->FindComponentByClass<UStaticMeshComponent>())
	{
		return SMC->GetStaticMesh();
	}
	return nullptr;
}

static void RegenerateCurrentZoo()
{
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		Module->OnRegenerateCurrentZooClicked();
	}
}

void FAssetZooMakerMenus::Register()
{
	if (UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("ContentBrowser.AssetContextMenu.StaticMesh"))
	{
		FToolMenuSection& Section = Menu->AddSection(
			"AssetZooMakerSection",
			LOCTEXT("AssetZooMakerSectionLabel", "Asset Zoo Maker")
		);

		Section.AddSubMenu(
			"AssetZooMakerSubMenu",
			LOCTEXT("AssetZooMakerSubMenuLabel", "Asset Zoo Maker"),
			LOCTEXT("AssetZooMakerSubMenuTooltip", "Omit, Re-add, Assign Groups, or Regenerate the Zoo."),
			FNewToolMenuDelegate::CreateStatic(&FAssetZooMakerMenus::MakeAssetZooMakerSubMenu)
		);
	}
}

void FAssetZooMakerMenus::Unregister()
{
	// Saving for later.
}

void FAssetZooMakerMenus::RegisterActorContextMenu()
{
	if (UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.ActorContextMenu"))
	{
		FToolMenuSection& Section = Menu->AddSection(
			"AssetZooMakerActorSection",
			LOCTEXT("AssetZooMakerActorSectionLabel", "Asset Zoo Maker")
		);

		Section.AddSubMenu(
			"AssetZooMakerActorSubMenu",
			LOCTEXT("AssetZooMakerActorSubMenuLabel", "Asset Zoo Maker"),
			LOCTEXT("AssetZooMakerActorSubMenuTooltip", "Omit/Re-add, Assign Groups, or Regenerate the Zoo for selected Actors."),
			FNewToolMenuDelegate::CreateStatic(&FAssetZooMakerMenus::MakeActorContextSubMenu)
		);
	}
}

void FAssetZooMakerMenus::UnregisterActorContextMenu()
{
	// Saving for later.
}

void FAssetZooMakerMenus::MakeAssetZooMakerSubMenu(UToolMenu* InMenu)
{
	TArray<FAssetData> SelectedAssets;
	{
		FContentBrowserModule& CBModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		CBModule.Get().GetSelectedAssets(SelectedAssets);
	}

	bool bAllOmitted = false;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		bAllOmitted = Module->AreAllSelectedAssetsOmitted(SelectedAssets);
	}

	FToolMenuSection& OmitSection = InMenu->AddSection(
		"AssetZooMakerOmitSection",
		LOCTEXT("AssetZooMakerOmitHeading", "Omit / Re-Add")
	);

	if (SelectedAssets.Num() > 0)
	{
		if (bAllOmitted)
		{
			OmitSection.AddMenuEntry(
				"ReaddToZoo",
				LOCTEXT("ReaddToZooLabel", "Re-add to Zoo"),
				LOCTEXT("ReaddToZooTooltip", "These selected meshes are omitted; re-add them."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::ReaddSelectedAssets))
			);
		}
		else
		{
			OmitSection.AddMenuEntry(
				"OmitFromZoo",
				LOCTEXT("OmitFromZooLabel", "Omit from Zoo"),
				LOCTEXT("OmitFromZooTooltip", "Omit these selected meshes from the zoo."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::OmitSelectedAssets))
			);
		}
	}
	else
	{
		OmitSection.AddMenuEntry(
			NAME_None,
			LOCTEXT("NoSelectionLabel", "No Static Mesh Selected"),
			FText::GetEmpty(),
			FSlateIcon(),
			FUIAction(),
			EUserInterfaceActionType::None
		);
	}

	FToolMenuSection& GroupSection = InMenu->AddSection(
		"AssetZooMakerGroupSection",
		LOCTEXT("AssetZooMakerGroupHeading", "Assign to Group")
	);
	MakeAssignGroupEntries(GroupSection);

	FToolMenuSection& RegenerateSection = InMenu->AddSection(
		"AssetZooMakerRegenerateSection",
		LOCTEXT("AssetZooMakerRegenerateSection", "Regenerate")
	);
	RegenerateSection.AddMenuEntry(
		"RegenerateAssetZoo",
		LOCTEXT("RegenerateAssetZoo", "Regenerate Current Asset Zoo"),
		LOCTEXT("RegenerateAssetZooTooltip", "Destroy the previously spawned Asset Zoo actors, then re-create them with updated settings."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateStatic(&RegenerateCurrentZoo))
	);
}

void FAssetZooMakerMenus::OmitSelectedAssets()
{
	TArray<FAssetData> SelectedAssets;
	{
		FContentBrowserModule& CBModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		CBModule.Get().GetSelectedAssets(SelectedAssets);
	}
	if (SelectedAssets.Num() == 0) return;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		for (const FAssetData& AD : SelectedAssets)
		{
			FString Path = AD.GetObjectPathString();
			Module->OmitAsset(Path);
		}
	}
}

void FAssetZooMakerMenus::ReaddSelectedAssets()
{
	TArray<FAssetData> SelectedAssets;
	{
		FContentBrowserModule& CBModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		CBModule.Get().GetSelectedAssets(SelectedAssets);
	}
	if (SelectedAssets.Num() == 0) return;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		for (const FAssetData& AD : SelectedAssets)
		{
			FString Path = AD.GetObjectPathString();
			Module->ReaddOmittedAsset(Path);
		}
	}
}

void FAssetZooMakerMenus::MakeAssignGroupEntries(FToolMenuSection& Section)
{
	const UAssetZooMakerSettings* Settings = UAssetZooMakerSettings::Get();
	const TArray<FString> Names = Settings->GetGroupNamesArray();
	if (!Settings->bUseGrouping || Names.Num() == 0)
	{
		Section.AddMenuEntry(
			NAME_None,
			LOCTEXT("NoGroupsDefinedLabel", "No Groups Defined"),
			LOCTEXT("NoGroupsDefinedTooltip", "Enable 'Use Mesh Grouping' and add group names in Project Settings."),
			FSlateIcon(),
			FUIAction(),
			EUserInterfaceActionType::None
		);
		return;
	}
	for (const FString& G : Names)
	{
		FText DisplayName = FText::FromString(G);
		Section.AddMenuEntry(
			FName(*G),
			DisplayName,
			FText::Format(LOCTEXT("AssignGroupTooltip", "Assign selected meshes to group '{0}'"), DisplayName),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::AssignSelectedAssetsToGroup, G))
		);
	}
	Section.AddMenuEntry(
		"RemoveGroupAssignment",
		LOCTEXT("RemoveGroupAssignmentLabel", "Remove from Group"),
		LOCTEXT("RemoveGroupAssignmentTooltip", "Unassign these meshes from any group."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::AssignSelectedAssetsToGroup, FString()))
	);
}

void FAssetZooMakerMenus::AssignSelectedAssetsToGroup(const FString GroupName)
{
	TArray<FAssetData> SelectedAssets;
	{
		FContentBrowserModule& CBModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		CBModule.Get().GetSelectedAssets(SelectedAssets);
	}
	if (SelectedAssets.Num() == 0) return;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		for (const FAssetData& AD : SelectedAssets)
		{
			FString Path = AD.GetObjectPathString();
			Module->AssignAssetToGroup(Path, GroupName);
		}
	}
}

void FAssetZooMakerMenus::MakeActorContextSubMenu(UToolMenu* InMenu)
{
	TArray<AActor*> SelectedActors = GetSelectedLevelActors();

	bool bAllOmitted = false;
	if (SelectedActors.Num() > 0)
	{
		if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
		{
			int32 OmittedCount = 0;
			for (AActor* Actor : SelectedActors)
			{
				if (UStaticMesh* SM = FindStaticMeshInActor(Actor))
				{
					FString Path = SM->GetPathName();
					if (Module->IsOmittedAsset(Path))
					{
						OmittedCount++;
					}
				}
			}
			bAllOmitted = (OmittedCount == SelectedActors.Num());
		}
	}

	FToolMenuSection& OmitSection = InMenu->AddSection(
		"AssetZooMakerActorOmitSection",
		LOCTEXT("AssetZooMakerActorOmitHeading", "Omit / Re-Add")
	);

	if (SelectedActors.Num() > 0)
	{
		if (bAllOmitted)
		{
			OmitSection.AddMenuEntry(
				"ReaddToZoo_Actor",
				LOCTEXT("ReaddToZooActorLabel", "Re-add to Zoo"),
				LOCTEXT("ReaddToZooActorTooltip", "Re-add these Actors' meshes to the zoo."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::ReaddSelectedActors_Actor))
			);
		}
		else
		{
			OmitSection.AddMenuEntry(
				"OmitFromZoo_Actor",
				LOCTEXT("OmitFromZooActorLabel", "Omit from Zoo"),
				LOCTEXT("OmitFromZooActorTooltip", "Omit these Actors' meshes from the zoo."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::OmitSelectedActors_Actor))
			);
		}
	}
	else
	{
		OmitSection.AddMenuEntry(
			NAME_None,
			LOCTEXT("NoActorSelectedLabel", "No Actor Selected"),
			FText::GetEmpty(),
			FSlateIcon(),
			FUIAction(),
			EUserInterfaceActionType::None
		);
	}

	FToolMenuSection& GroupSection = InMenu->AddSection(
		"AssetZooMakerActorGroupSection",
		LOCTEXT("AssetZooMakerActorGroupHeading", "Assign to Group")
	);
	MakeActorAssignGroupEntries(GroupSection);

	FToolMenuSection& RegenerateActorSection = InMenu->AddSection(
		"AssetZooMakerActorRegenerateSection",
		LOCTEXT("AssetZooMakerActorRegenerateSection", "Regenerate")
	);
	RegenerateActorSection.AddMenuEntry(
		"RegenerateAssetZoo_Actor",
		LOCTEXT("RegenerateAssetZooActor", "Regenerate Current Asset Zoo"),
		LOCTEXT("RegenerateAssetZooActorTooltip", "Destroy the previously spawned Asset Zoo actors, then re-create them with updated settings."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateStatic(&RegenerateCurrentZoo))
	);
}

void FAssetZooMakerMenus::OmitSelectedActors_Actor()
{
	TArray<AActor*> SelectedActors = GetSelectedLevelActors();
	if (SelectedActors.Num() == 0) return;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		for (AActor* Actor : SelectedActors)
		{
			if (UStaticMesh* SM = FindStaticMeshInActor(Actor))
			{
				FString Path = SM->GetPathName();
				Module->OmitAsset(Path);
			}
		}
	}
}

void FAssetZooMakerMenus::ReaddSelectedActors_Actor()
{
	TArray<AActor*> SelectedActors = GetSelectedLevelActors();
	if (SelectedActors.Num() == 0) return;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		for (AActor* Actor : SelectedActors)
		{
			if (UStaticMesh* SM = FindStaticMeshInActor(Actor))
			{
				FString Path = SM->GetPathName();
				Module->ReaddOmittedAsset(Path);
			}
		}
	}
}

void FAssetZooMakerMenus::MakeActorAssignGroupEntries(FToolMenuSection& Section)
{
	const UAssetZooMakerSettings* Settings = UAssetZooMakerSettings::Get();
	const TArray<FString> Names = Settings->GetGroupNamesArray();

	if (!Settings->bUseGrouping || Names.Num() == 0)
	{
		Section.AddMenuEntry(
			NAME_None,
			LOCTEXT("NoGroupsDefinedLabelActor", "No Groups Defined"),
			LOCTEXT("NoGroupsDefinedTooltipActor", "Enable 'Use Mesh Grouping' and add group names in Project Settings."),
			FSlateIcon(),
			FUIAction(),
			EUserInterfaceActionType::None
		);
		return;
	}

	for (const FString& G : Names)
	{
		const FText DisplayName = FText::FromString(G);
		Section.AddMenuEntry(
			FName(*G),
			DisplayName,
			FText::Format(LOCTEXT("AssignActorGroupTooltip", "Assign these Actors' meshes to group '{0}'"), DisplayName),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::AssignSelectedActorsToGroup, G))
		);
	}

	Section.AddMenuEntry(
		"RemoveActorGroupAssignment",
		LOCTEXT("RemoveActorGroupAssignmentLabel", "Remove from Group"),
		LOCTEXT("RemoveActorGroupAssignmentTooltip", "Unassign these Actors' meshes from any group."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateStatic(&FAssetZooMakerMenus::AssignSelectedActorsToGroup, FString()))
	);
}

void FAssetZooMakerMenus::AssignSelectedActorsToGroup(const FString GroupName)
{
	TArray<AActor*> SelectedActors = GetSelectedLevelActors();
	if (SelectedActors.Num() == 0) return;
	if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
	{
		for (AActor* Actor : SelectedActors)
		{
			if (UStaticMesh* SM = FindStaticMeshInActor(Actor))
			{
				FString Path = SM->GetPathName();
				Module->AssignAssetToGroup(Path, GroupName);
			}
		}
	}
}

TArray<AActor*> FAssetZooMakerMenus::GetSelectedLevelActors()
{
	TArray<AActor*> Result;
	USelection* SelectionSet = GEditor->GetSelectedActors();
	if (SelectionSet)
	{
		for (FSelectionIterator It(*SelectionSet); It; ++It)
		{
			if (AActor* Actor = Cast<AActor>(*It))
			{
				Result.Add(Actor);
			}
		}
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE