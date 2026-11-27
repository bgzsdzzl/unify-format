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
};
