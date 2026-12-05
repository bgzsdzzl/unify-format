// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "UnifyBlueprintLibrary.h"
#include "UnifyContainer.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "ObjectTools.h"
#include "Factories/Factory.h"

bool UUnifyBlueprintLibrary::IsImportExtensionAllowed(const FString& Extension)
{
    return FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"))
        .Get().IsImportExtensionAllowed(Extension);
}

FString UUnifyBlueprintLibrary::GetImportFileTypes()
{
    TArray<UFactory*> Factories;
    for (TObjectIterator<UClass> It; It; ++It)
    {
        UClass* CurrentClass = *It;
        if (CurrentClass->IsChildOf(UFactory::StaticClass()) &&
            !CurrentClass->HasAnyClassFlags(CLASS_Abstract))
        {
            UFactory* Factory = Cast<UFactory>(CurrentClass->GetDefaultObject());
            if (Factory && Factory->bEditorImport) Factories.Add(Factory);
        }
    }

    FString FileTypes, AllExtensions;
    TMultiMap<uint32, UFactory*> FilterIndexToFactory;
    ObjectTools::GenerateFactoryFileExtensions(Factories, FileTypes, AllExtensions, FilterIndexToFactory);
    return FString::Printf(TEXT("FileTypes=%s\nAllExtensions=%s"), *FileTypes, *AllExtensions);
}

bool UUnifyBlueprintLibrary::ParseUnifyFile(const FString& Path, FString& OutSummary, FString& OutError)
{
    UnifyContainer::FParsed Parsed = UnifyContainer::Parse(Path);
    if (!Parsed.bOk)
    {
        OutError = Parsed.Error;
        OutSummary.Empty();
        return false;
    }

    const TArray<uint8>* Manifest = Parsed.Sections.Find(1);
    if (!Manifest) { OutError = TEXT("missing manifest"); return false; }

    const FString Text = UnifyContainer::ToString(*Manifest);
    TArray<FString> Lines;
    Text.ParseIntoArrayLines(Lines, true);

    int32 Joints = 0, Animations = 0, Materials = 0;
    FString Name;
    for (const FString& Line : Lines)
    {
        const FString T = Line.TrimStartAndEnd();
        if (T.StartsWith(TEXT("name:"))) { Name = T.Mid(5).TrimStartAndEnd().TrimQuotes(); }
        if (T.StartsWith(TEXT("joint:"))) ++Joints;
        if (T.StartsWith(TEXT("animation:"))) ++Animations;
        if (Line.StartsWith(TEXT("material:"))) ++Materials;
    }

    OutSummary = FString::Printf(
        TEXT("UNIFY v1 — %s\nSections: %d\nGeometry: %d bytes\nMaterials: %d\nJoints: %d\nAnimations: %d\n\n%s"),
        *Name, Parsed.Sections.Num(),
        Parsed.Sections.Contains(2) ? Parsed.Sections[2].Num() : 0,
        Materials, Joints, Animations, *Text);
    OutError.Empty();
    return true;
}
