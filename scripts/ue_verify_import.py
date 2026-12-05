# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import unreal

tools = unreal.AssetToolsHelpers.get_asset_tools()
task = unreal.AssetImportTask()
task.filename = "F:/UNIFY/build/rigged.unify"
task.destination_path = "/Game"
task.destination_name = "UnifyRiggedTest"
task.automated = True
task.replace_existing = True
task.save = False

print("UE_IMPORT_FACTORIES", [f.get_name() for f in unreal.AssetToolsHelpers.get_asset_tools().get_all_import_factories()] if hasattr(unreal.AssetToolsHelpers.get_asset_tools(), "get_all_import_factories") else "n/a")

tools.import_asset_tasks([task])
print("UE_IMPORT_PATHS", task.imported_object_paths)
print("UE_IMPORT_OBJECT", unreal.EditorAssetLibrary.does_asset_exist("/Game/UnifyRiggedTest"))
