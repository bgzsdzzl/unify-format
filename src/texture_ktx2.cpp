// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <fstream>
#include <iterator>
#include <string>

namespace unify {

#ifdef _WIN32

static std::wstring widen(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w(size_t(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

static std::string envUtf8(const char* name) {
    DWORD n = GetEnvironmentVariableA(name, nullptr, 0);
    if (n == 0) return std::string();
    std::string s(n, '\0');
    GetEnvironmentVariableA(name, &s[0], n);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

static bool runProcess(const std::wstring& exe, const std::wstring& args) {
    std::wstring cmd = L"\"" + exe + L"\" " + args;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok) return false;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0;
}

bool compressTextureToKTX2(const std::vector<uint8_t>& src,
                           const std::string& srcExt,
                           std::vector<uint8_t>& out) {
    std::string toolPath = envUtf8("UNIFY_TOKTX");
    if (toolPath.empty()) return false;
    std::wstring exe = widen(toolPath);
    if (exe.empty()) return false;

    wchar_t tempRoot[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, tempRoot)) return false;
    std::wstring dir = std::wstring(tempRoot) + L"unify_ktx_" + std::to_wstring(GetTickCount64());
    if (!CreateDirectoryW(dir.c_str(), nullptr)) return false;

    std::string ext = srcExt.empty() ? ".png" : srcExt;
    std::wstring inFile = dir + L"\\in" + widen(ext);
    std::wstring outFile = dir + L"\\out.ktx2";

    bool ok = false;
    {
        std::ofstream f(inFile, std::ios::binary);
        if (f) {
            f.write(reinterpret_cast<const char*>(src.data()), std::streamsize(src.size()));
            ok = bool(f);
        }
    }
    if (ok) {
        std::wstring args = L"--t2 --encode etc1s --clevel 1 --qlevel 128 \"" +
                            outFile + L"\" \"" + inFile + L"\"";
        ok = runProcess(exe, args);
    }
    if (ok) {
        std::ifstream f(outFile, std::ios::binary);
        if (f) {
            out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
            ok = !out.empty();
        } else {
            ok = false;
        }
    }

    DeleteFileW(inFile.c_str());
    DeleteFileW(outFile.c_str());
    RemoveDirectoryW(dir.c_str());
    return ok;
}

#else

bool compressTextureToKTX2(const std::vector<uint8_t>&, const std::string&, std::vector<uint8_t>&) {
    return false;
}

#endif

} // namespace unify
