#pragma once
#include <string>
#ifndef SUPER_REPO_DIR
#error "SUPER_REPO_DIR must be defined by the test build (scripts/test-linux.sh, tests/run.ps1)"
#endif
namespace sm::test {
inline std::string repoDir() { return SUPER_REPO_DIR; }
inline std::string assetsDir() { return std::string(SUPER_REPO_DIR) + "/assets"; }
}
