#include "Modules/ModuleManager.h"

class FUnifyImporterModule : public IModuleInterface
{
public:
    virtual void StartupModule() override {}
    virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FUnifyImporterModule, UnifyImporter)
