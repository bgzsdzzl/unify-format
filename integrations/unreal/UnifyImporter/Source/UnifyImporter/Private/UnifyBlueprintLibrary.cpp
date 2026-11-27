#include "UnifyBlueprintLibrary.h"
#include "UnifyContainer.h"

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
        if (T.StartsWith(TEXT("material:"))) ++Materials;
    }

    OutSummary = FString::Printf(
        TEXT("UNIFY v1 — %s\nSections: %d\nGeometry: %d bytes\nMaterials: %d\nJoints: %d\nAnimations: %d\n\n%s"),
        *Name, Parsed.Sections.Num(),
        Parsed.Sections.Contains(2) ? Parsed.Sections[2].Num() : 0,
        Materials, Joints, Animations, *Text);
    OutError.Empty();
    return true;
}
