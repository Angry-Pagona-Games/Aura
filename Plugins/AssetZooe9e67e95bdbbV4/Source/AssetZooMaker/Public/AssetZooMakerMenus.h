// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolMenuContext.h"

class FAssetZooMakerMenus
{
public:
	static void Register();
	static void Unregister();
	static void RegisterActorContextMenu();
	static void UnregisterActorContextMenu();

private:
	static void MakeAssetZooMakerSubMenu(class UToolMenu* InMenu);
	static void OmitSelectedAssets();
	static void ReaddSelectedAssets();
	static void MakeAssignGroupEntries(struct FToolMenuSection& Section);
	static void AssignSelectedAssetsToGroup(const FString GroupName);
	static void MakeActorContextSubMenu(class UToolMenu* InMenu);
	static void OmitSelectedActors_Actor();
	static void ReaddSelectedActors_Actor();
	static void MakeActorAssignGroupEntries(struct FToolMenuSection& Section);
	static void AssignSelectedActorsToGroup(const FString GroupName);

	static TArray<AActor*> GetSelectedLevelActors();
};