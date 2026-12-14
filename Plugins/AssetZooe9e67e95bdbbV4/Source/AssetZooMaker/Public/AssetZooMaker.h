// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "AssetZooCameraRig.h"
#include "AssetRegistry/AssetData.h"

class FAssetZooMakerModule : public IModuleInterface
{
public:
	bool IsOmittedAsset(const FString& AssetPath) const;
	bool AreAllSelectedAssetsOmitted(const TArray<struct FAssetData>& SelectedAssets) const;

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	void LoadOmittedMeshes();
	void OmitAsset(const FString& AssetPath);
	void ReaddOmittedAsset(const FString& AssetPath);
	void LoadAssignedGroups();
	void AssignAssetToGroup(const FString& AssetPath, const FString& GroupName);
	void RenameGroupInConfig(const FString& OldName, const FString& NewName);
	void CreateAssetZoo(bool bWithLighting);
	void OnRegenerateCurrentZooClicked();

private:
	void RegisterMenus();
	void RegisterMenusImpl();
	void PopulateAssetZooMakerSubMenu(class UToolMenu* InMenu);
	void OnCreateAssetZooClicked();
	void OnCreateAssetZooPlusLightingClicked();
	void RemoveAllZooActors();

private:
	TSet<FString> OmittedAssetPaths;
	TMap<FString, FString> AssignedGroupMap;
	TSharedPtr<FUICommandList> PluginCommands;
};