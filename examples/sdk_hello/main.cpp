// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/sdk.h"
#include "my_mesh_adapter.h"
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cout << "usage: sdk_hello <input> <output>\n"
                  << "  input:  a .mymesh file (export) or .unify file (import)\n"
                  << "  output: a .unify file (export) or .mymesh file (import)\n";
        return 1;
    }

    auto pipe = unify::sdk::makeDefaultPipeline();
    pipe->addAdapter(std::make_shared<MyMeshAdapter>());

    std::string err;
    bool ok = pipe->convert(argv[1], argv[2], err);
    if (!ok) {
        std::cerr << "FAILED: " << err << "\n";
        return 1;
    }
    std::cout << "OK: " << argv[1] << " -> " << argv[2] << "\n";
    return 0;
}
