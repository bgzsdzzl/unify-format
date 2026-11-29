import unreal

path = "F:/UNIFY/build/rigged.unify"
try:
    result = unreal.UnifyBlueprintLibrary.parse_unify_file(path)
    print("UE_VERIFY_RESULT", result)
except Exception as exc:
    print("UE_VERIFY_FAILED", repr(exc))
