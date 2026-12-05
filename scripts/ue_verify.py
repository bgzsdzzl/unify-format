# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
import unreal

path = "F:/UNIFY/build/rigged.unify"
try:
    result = unreal.UnifyBlueprintLibrary.parse_unify_file(path)
    print("UE_VERIFY_RESULT", result)
except Exception as exc:
    print("UE_VERIFY_FAILED", repr(exc))
