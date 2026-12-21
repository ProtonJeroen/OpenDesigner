// Standalone entry point; checker/core libraries come from the pinned Ubuntu build.
#include "clang-tidy/tool/ClangTidyMain.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/raw_ostream.h"

int main(int argc, const char **argv) {
    llvm::cl::AddExtraVersionPrinter([](llvm::raw_ostream &out) {
        out << "OpenDesigner backport: opendesigner-clang-tidy-18.1.3-nullguard1\n"
            << "Upstream: ba3447601c435bb2b24ad9e3c8d146c578f00568 (null guard only)\n";
    });
    return clang::tidy::clangTidyMain(argc, argv);
}
