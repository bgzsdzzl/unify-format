// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UnifyAsset.generated.h"

/** Raw UNIFY asset: stores parsed manifest, shader sources and structural counts. */
UCLASS(BlueprintType)
class UNIFYIMPORTER_API UUnifyAsset : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UNIFY")
    FString ManifestText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UNIFY")
    TArray<FString> ShaderSources;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UNIFY")
    int32 GeometryBytes = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UNIFY")
    int32 JointCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UNIFY")
    int32 AnimationCount = 0;
};
