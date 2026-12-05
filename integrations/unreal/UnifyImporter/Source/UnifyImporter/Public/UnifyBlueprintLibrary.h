// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UnifyBlueprintLibrary.generated.h"

UCLASS()
class UNIFYIMPORTER_API UUnifyBlueprintLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Parse a .unify file and return a human-readable summary. */
    UFUNCTION(BlueprintCallable, Category = "UNIFY")
    static bool ParseUnifyFile(const FString& Path, FString& OutSummary, FString& OutError);

    /** Diagnostic: is the given extension allowed by UE's import whitelist? */
    UFUNCTION(BlueprintCallable, Category = "UNIFY")
    static bool IsImportExtensionAllowed(const FString& Extension);

    /** Diagnostic: dump the file-type filter string UE builds for the Import dialog. */
    UFUNCTION(BlueprintCallable, Category = "UNIFY")
    static FString GetImportFileTypes();
};
