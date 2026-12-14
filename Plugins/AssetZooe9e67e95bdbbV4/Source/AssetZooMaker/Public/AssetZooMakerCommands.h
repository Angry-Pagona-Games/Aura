// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "AssetZooMakerStyle.h"

class FAssetZooMakerCommands : public TCommands<FAssetZooMakerCommands>
{
public:

	FAssetZooMakerCommands()
		: TCommands<FAssetZooMakerCommands>(
			TEXT("AssetZooMaker"),
			NSLOCTEXT("Contexts", "AssetZooMaker", "AssetZooMaker Plugin"),
			NAME_None, FAssetZooMakerStyle::GetStyleSetName())
	{
	}

	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > OpenPluginWindow;
	TSharedPtr<FUICommandInfo> RegenerateAssetZoo;
};