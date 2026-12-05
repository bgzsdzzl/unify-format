// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "UnifyImportFactory.h"
#include "UnifyAsset.h"
#include "UnifyContainer.h"

#define LOCTEXT_NAMESPACE "FUnifyImporterModule"

UUnifyImportFactory::UUnifyImportFactory()
{
    bEditorImport = true;
    bText = false;
    SupportedClass = UUnifyAsset::StaticClass();
    Formats.Add(TEXT("unify;UNIFY Unified Asset"));
}

UObject* UUnifyImportFactory::FactoryCreateFile(
    UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags,
    const FString& Filename, const TCHAR* Parms, FFeedbackContext* Warn,
    bool& bOutOperationCanceled)
{
    UnifyContainer::FParsed Parsed = UnifyContainer::Parse(Filename);
    if (!Parsed.bOk)
    {
        UE_LOG(LogTemp, Error, TEXT("UNIFY import failed: %s"), *Parsed.Error);
        return nullptr;
    }

    const TArray<uint8>* Manifest = Parsed.Sections.Find(1);
    if (!Manifest)
    {
        UE_LOG(LogTemp, Error, TEXT("UNIFY import failed: missing manifest section"));
        return nullptr;
    }

    UUnifyAsset* Asset = NewObject<UUnifyAsset>(InParent, InName, Flags);
    Asset->ManifestText = UnifyContainer::ToString(*Manifest);

    const TArray<uint8>* Geometry = Parsed.Sections.Find(2);
    Asset->GeometryBytes = Geometry ? Geometry->Num() : 0;

    // Count joints / animations from the text manifest.
    int32 JointLines = 0, AnimLines = 0;
    TArray<FString> Lines;
    Asset->ManifestText.ParseIntoArrayLines(Lines, true);
    for (const FString& Line : Lines)
    {
        const FString T = Line.TrimStartAndEnd();
        if (T.StartsWith(TEXT("joint:"))) ++JointLines;
        if (T.StartsWith(TEXT("animation:"))) ++AnimLines;
    }
    Asset->JointCount = JointLines;
    Asset->AnimationCount = AnimLines;

    // Material section: magic + count, then name/source/shaderSource strings.
    const TArray<uint8>* Mat = Parsed.Sections.Find(3);
    if (Mat && Mat->Num() >= 8)
    {
        int32 Off = 8;
        bool bOk = true;
        uint32 Count = UnifyContainer::Rd32(Mat->GetData() + 4);
        for (uint32 i = 0; i < Count && bOk; ++i)
        {
            UnifyContainer::ReadStr(Mat->GetData(), Off, bOk); // name
            UnifyContainer::ReadStr(Mat->GetData(), Off, bOk); // source
            FString Source = UnifyContainer::ReadStr(Mat->GetData(), Off, bOk);
            if (bOk && !Source.IsEmpty()) Asset->ShaderSources.Add(Source);
            // Skip params and textures.
            uint32 PC = UnifyContainer::Rd32(Mat->GetData() + Off); Off += 4;
            for (uint32 p = 0; p < PC && bOk; ++p)
            {
                UnifyContainer::ReadStr(Mat->GetData(), Off, bOk);
                uint8 Type = Mat->GetData()[Off++];
                int32 Floats = (Type >= 1 && Type <= 4) ? Type : 0;
                Off += Floats * 4;
                if (Type == 5) Off += 4;
                if (Type == 6) Off += 1;
            }
            uint32 TC = UnifyContainer::Rd32(Mat->GetData() + Off); Off += 4;
            for (uint32 t = 0; t < TC && bOk; ++t)
            {
                UnifyContainer::ReadStr(Mat->GetData(), Off, bOk);
                UnifyContainer::ReadStr(Mat->GetData(), Off, bOk);
                Off += 4;
            }
        }
    }

    return Asset;
}

#undef LOCTEXT_NAMESPACE
