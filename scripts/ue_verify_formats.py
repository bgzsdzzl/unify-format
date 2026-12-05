# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import unreal

try:
    f = unreal.UnifyImportFactory()
    print("UE_FACTORY_FORMATS", f.get_editor_property("formats"))
    print("UE_FACTORY_SUPPORTED", f.get_editor_property("supported_class"))
except Exception as exc:
    print("UE_FACTORY_ERR", repr(exc))

try:
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    print("UE_TOOLS_METHODS", [m for m in dir(tools) if "import" in m.lower() or "format" in m.lower()])
except Exception as exc:
    print("UE_TOOLS_ERR", repr(exc))
