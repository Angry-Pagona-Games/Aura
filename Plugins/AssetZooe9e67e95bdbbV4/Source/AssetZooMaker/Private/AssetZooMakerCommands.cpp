// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#include "AssetZooMakerCommands.h"

#define LOCTEXT_NAMESPACE "FAssetZooMakerModule"

void FAssetZooMakerCommands::RegisterCommands()
{
	UI_COMMAND(OpenPluginWindow, "AssetZooMaker", "Bring up AssetZooMaker window", EUserInterfaceActionType::Button, FInputChord());
	UI_COMMAND(RegenerateAssetZoo, "Regenerate Current Asset Zoo", "Recreate the current Asset Zoo", EUserInterfaceActionType::Button, FInputChord(EKeys::R, EModifierKey::Control | EModifierKey::Shift));
}

#undef LOCTEXT_NAMESPACE