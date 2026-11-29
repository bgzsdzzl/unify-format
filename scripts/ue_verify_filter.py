import unreal

result = unreal.UnifyBlueprintLibrary.get_import_file_types()
for line in result.splitlines():
    if "unify" in line.lower() or line.startswith("AllExtensions") or line.startswith("FileTypes"):
        print("UE_FILTER", line[:2000])
