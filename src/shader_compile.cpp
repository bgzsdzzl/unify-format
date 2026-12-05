// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/shader_compile.h"
#include "unify/unify.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#ifdef _WIN32
#  include <process.h>
#else
#  include <unistd.h>
#  include <sys/wait.h>
#endif

namespace unify {

namespace {

std::string dxcBinary(const std::string& explicitExe) {
    if (!explicitExe.empty()) return explicitExe;
    const char* env = std::getenv("UNIFY_DXC");
    if (env && *env) return env;
    return "dxc";
}
// Run external process directly (no shell quoting pitfalls). Returns exit code, 1 on spawn failure.
int runProcess(const std::string& exe, const std::vector<std::string>& args) {
    std::vector<const char*> argv;
    argv.push_back(exe.c_str());
    for (const auto& a : args) argv.push_back(a.c_str());
    argv.push_back(nullptr);
#ifdef _WIN32
    intptr_t rc = _spawnvp(_P_WAIT, exe.c_str(), argv.data());
    return rc == -1 ? 1 : int(rc);
#else
    pid_t pid = fork();
    if (pid == 0) {
        execvp(exe.c_str(), const_cast<char* const*>(argv.data()));
        _exit(127);
    }
    if (pid < 0) return 1;
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
#endif
}

int s_tempCounter = 0;

struct TempFile {
    std::filesystem::path path;
    explicit TempFile(const std::string& ext) {
        path = std::filesystem::temp_directory_path() /
               ("unify_shc_" + std::to_string(++s_tempCounter) + ext);
    }
    ~TempFile() { std::error_code ec; std::filesystem::remove(path, ec); }
};

bool readBinary(const std::filesystem::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

} // namespace

bool dxcAvailable(const std::string& dxcExe, std::string& err) {
    std::string d = dxcBinary(dxcExe);
    int rc = runProcess(d, { "--version" });
    if (rc != 0) { err = "DXC not found or failed: " + d; return false; }
    return true;
}

std::string makeCompileWrapper(const ShaderVariant& v) {
    std::string w = v.source;
    w += "\n// UNIFY optional offline compile wrapper (not stored in the asset)\n";
    w += "struct UNIFY_PSInput { float4 pos : SV_Position; };\n";
    w += "float4 UNIFY_PSMain(UNIFY_PSInput input) : SV_Target {\n";
    w += "    SurfaceData s = (SurfaceData)0;\n";
    w += "    s.BaseColor = float3(1.0,1.0,1.0); s.Roughness = 0.5; s.Metallic = 0.0;\n";
    w += "    s.Normal = float3(0.0,0.0,1.0); s.IOR = 1.5;\n";
    w += "    BSDF b;\n";
    w += "    EvaluateSurface(s, b);\n";
    w += "    return float4(b.Albedo, 1.0);\n";
    w += "}\n";
    return w;
}

bool compileVariantSPIRV(const ShaderVariant& v, const std::string& dxcExe,
                         std::vector<uint8_t>& out, std::string& err) {
    out.clear();
    std::string d = dxcBinary(dxcExe);

    TempFile srcFile(".hlsl"), spvFile(".spv");
    {
        std::ofstream f(srcFile.path, std::ios::binary);
        std::string w = makeCompileWrapper(v);
        f.write(w.data(), std::streamsize(w.size()));
        if (!f) { err = "failed to write temp shader"; return false; }
    }

    int rc = runProcess(d, { "-T", "ps_6_0", "-E", "UNIFY_PSMain",
                             srcFile.path.string(), "-Fo", spvFile.path.string(), "-spirv" });
    if (rc != 0) {
        err = "DXC compilation failed for variant '" + v.name + "' (exit " + std::to_string(rc) + ")";
        return false;
    }
    if (!readBinary(spvFile.path, out)) { err = "DXC produced no SPIR-V output"; return false; }
    return true;
}

bool checkVariantCompiles(const ShaderVariant& v, const std::string& dxcExe, std::string& err) {
    std::vector<uint8_t> spv;
    return compileVariantSPIRV(v, dxcExe, spv, err);
}

} // namespace unify
