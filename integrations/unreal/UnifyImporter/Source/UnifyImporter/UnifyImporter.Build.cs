// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: MIT
using UnrealBuildTool;
using System.IO;

public class UnifyImporter : ModuleRules
{
    public UnifyImporter(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "EditorFramework", "Slate", "SlateCore", "AssetTools" });

        // In-tree public-domain LZMA SDK (UNIFY per-section lossless compression; kCompressionLZMA=1)
        string LzmaDir = Path.Combine(ModuleDirectory, "ThirdParty", "Lzma", "C");
        PublicIncludePaths.Add(LzmaDir);
        CppCompileFiles.Add(Path.Combine(LzmaDir, "LzmaLib.c"));
        CppCompileFiles.Add(Path.Combine(LzmaDir, "LzmaDec.c"));
        CppCompileFiles.Add(Path.Combine(LzmaDir, "7zCrc.c"));
        CppCompileFiles.Add(Path.Combine(LzmaDir, "7zCrcOpt.c"));
        CppCompileFiles.Add(Path.Combine(LzmaDir, "Alloc.c"));
        CppCompileFiles.Add(Path.Combine(LzmaDir, "CpuArch.c"));
    }
}
