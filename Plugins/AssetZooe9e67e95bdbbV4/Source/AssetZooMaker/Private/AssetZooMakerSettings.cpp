// Copyright (c) 2025 Vherb Media LLC. All Rights Reserved.

#include "AssetZooMakerSettings.h"
#include "AssetZooMaker.h"
#include "Modules/ModuleManager.h" 
#include "Misc/MessageDialog.h"
#include "UObject/UnrealType.h"
#include "Misc/ConfigCacheIni.h"

#if WITH_EDITOR

static void ExtractNames(const TArray<FAssetZooGroupDef>& In, TArray<FString>& Out)
{
	Out.Reset(In.Num());
	for (const FAssetZooGroupDef& D : In) { Out.Add(D.Name); }
}

void UAssetZooMakerSettings::PreEditChange(FProperty* PropertyAboutToChange)
{
	Super::PreEditChange(PropertyAboutToChange);

	if (PropertyAboutToChange &&
		PropertyAboutToChange->GetFName() == GET_MEMBER_NAME_CHECKED(UAssetZooMakerSettings, GroupDefinitions))
	{
		ExtractNames(GroupDefinitions, PreviousGroupNames);
	}
}

void UAssetZooMakerSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    if (!PropertyChangedEvent.Property) return;

    const FName PropertyName = PropertyChangedEvent.Property->GetFName();

    if (PropertyName == GET_MEMBER_NAME_CHECKED(UAssetZooMakerSettings, GroupDefinitions))
    {
        TArray<FString> NewNames;
        for (const FAssetZooGroupDef& D : GroupDefinitions) { NewNames.Add(D.Name); }

        if (NewNames.Num() == PreviousGroupNames.Num())
        {
            int32 DiffCount = 0;
            FString OldName, NewName;
            for (int32 i = 0; i < NewNames.Num(); ++i)
            {
                if (!NewNames[i].Equals(PreviousGroupNames[i], ESearchCase::CaseSensitive))
                {
                    DiffCount++;
                    OldName = PreviousGroupNames[i];
                    NewName = NewNames[i];
                    if (DiffCount > 1) break;
                }
            }

            if (DiffCount == 1 && !OldName.IsEmpty() && !NewName.IsEmpty())
            {
                if (FAssetZooMakerModule* Module = FModuleManager::GetModulePtr<FAssetZooMakerModule>("AssetZooMaker"))
                {
                    Module->RenameGroupInConfig(OldName, NewName);
                }
            }
        }

        PreviousGroupNames = NewNames;
    }
}
#endif

void UAssetZooMakerSettings::PostInitProperties()
{
	Super::PostInitProperties();

	if (GroupDefinitions.Num() == 0)
	{
		{
			TArray<FString> OldNames;
			GConfig->GetArray(
				TEXT("/Script/AssetZooMaker.AssetZooMakerSettings"),
				TEXT("CustomGroupNames"),
				OldNames,
				GEditorPerProjectIni
			);
			for (const FString& N : OldNames)
			{
				FAssetZooGroupDef Def;
				Def.Name = N;
				Def.RowPadding = 250.f;
				GroupDefinitions.Add(Def);
			}
		}

		{
			TArray<FString> OldOverrides;
			GConfig->GetArray(
				TEXT("/Script/AssetZooMaker.AssetZooMakerSettings"),
				TEXT("GroupLayoutOverrides"),
				OldOverrides,
				GEditorPerProjectIni
			);

			for (const FString& Line : OldOverrides)
			{
				FString GName;
				float Padding = 0.f;
				if (FParse::Value(*Line, TEXT("GroupName="), GName, /*bQuoted=*/true))
				{
					FString PaddingStr;
					if (FParse::Value(*Line, TEXT("RowPadding="), PaddingStr))
					{
						Padding = FCString::Atof(*PaddingStr);
					}

					bool bFound = false;
					for (FAssetZooGroupDef& D : GroupDefinitions)
					{
						if (D.Name.Equals(GName, ESearchCase::CaseSensitive))
						{
							D.RowPadding = Padding;
							bFound = true;
							break;
						}
					}
					if (!bFound)
					{
						FAssetZooGroupDef Def;
						Def.Name = GName;
						Def.RowPadding = Padding;
						GroupDefinitions.Add(Def);
					}
				}
			}
		}

		if (GroupDefinitions.Num() > 0)
		{
			SaveConfig();
			GConfig->Flush(false, GEditorPerProjectIni);
		}
	}
}