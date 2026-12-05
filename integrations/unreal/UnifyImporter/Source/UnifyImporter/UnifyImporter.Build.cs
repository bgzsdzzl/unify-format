// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: MIT
using UnrealBuildTool;

public class UnifyImporter : ModuleRules
{
    public UnifyImporter(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "EditorFramework", "Slate", "SlateCore", "AssetTools" });
    }
}
