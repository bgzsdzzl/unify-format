// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "UnifyImportFactory.generated.h"

UCLASS()
class UNIFYIMPORTER_API UUnifyImportFactory : public UFactory
{
    GENERATED_BODY()

public:
    UUnifyImportFactory();

    virtual UObject* FactoryCreateFile(
        UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags,
        const FString& Filename, const TCHAR* Parms, FFeedbackContext* Warn,
        bool& bOutOperationCanceled) override;
};
