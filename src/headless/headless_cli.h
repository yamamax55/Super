#pragma once
// --headless (docs/detail-build-test.md section 5.3): runs the days without a window or Direct3D. args are the command line
// arguments after the executable's name (UTF-8). Returns the exit code (0, 2, 12) and writes its report line to out.
#include <string>
#include <vector>

namespace sm {
int runHeadless(const std::vector<std::string>& args, std::string& report);
}
