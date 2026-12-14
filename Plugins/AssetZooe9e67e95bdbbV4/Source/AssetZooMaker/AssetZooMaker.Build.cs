// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

using UnrealBuildTool;
public class AssetZooMaker : ModuleRules
{
    public AssetZooMaker(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core","CoreUObject","Engine",
            "Slate","SlateCore",
            "UnrealEd","LevelEditor",
            "ToolMenus","AssetRegistry","ContentBrowser",
            "Projects","DeveloperSettings",
            "CinematicCamera"
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "InputCore","EditorFramework","EditorStyle"
        });
    }
}
