#include "headless/headless_cli.h"

namespace sm {
// M0: the headless run comes with the day loop (tasks/mvp). Until then it refuses with the argument error code.
int runHeadless(const std::vector<std::string>&, std::string& report) {
    report = "headless: not built yet";
    return 2;
}
}  // namespace sm
