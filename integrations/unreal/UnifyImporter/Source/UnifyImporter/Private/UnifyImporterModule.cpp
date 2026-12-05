// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: MIT
#include "Modules/ModuleManager.h"

class FUnifyImporterModule : public IModuleInterface
{
public:
    virtual void StartupModule() override {}
    virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FUnifyImporterModule, UnifyImporter)
