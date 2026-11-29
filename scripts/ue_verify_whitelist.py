import unreal

for ext in ("unify", "fbx", "png", "jpg", "uasset", "bogus"):
    try:
        result = unreal.UnifyBlueprintLibrary.is_import_extension_allowed(ext)
        print("UE_ALLOW", ext, result)
    except Exception as exc:
        print("UE_ALLOW_ERR", ext, repr(exc))
