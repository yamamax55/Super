// The precompiled header of the game's own translation units (tests/run.ps1, build-app.ps1, scripts/pch.ps1).
// Forced into every unit with /FI, so no source includes it. Only the standard library and vendor/json.hpp: headers
// that do not change with the game's code (a repository header here would rebuild everything when it changes).
// Chosen by how many units include them (tasks/build-speed/progress.md). No <windows.h> (NOMINMAX and its macros).
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
#include "vendor/json.hpp"
