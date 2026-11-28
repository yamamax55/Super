// The crash records' folder and its upkeep (tasks/steam-ready-code stage 1; tasks/steam-release/gap-list.md G1).
// Plain files only, so the tests build it; the handler that writes the records is crash_handler.cpp (the executable only).
//
//   <folder>\crash-YYYYMMDD-HHMMSS-<pid>.dmp   one minidump per crash
//   <folder>\crash.log                         one line per crash
#pragma once

#include <filesystem>

namespace sm {

constexpr int kCrashDumpsKept=10;
constexpr int kCrashLogLinesKept=200;

// %LOCALAPPDATA%\Super\logs. Not created here (the handler makes it when it has something to write); empty when the
// variable is not set.
std::filesystem::path crashLogFolder();

// Keeps the newest keepDumps crash-*.dmp (the name carries the time, so the order of the names is the order of the crashes)
// and the last keepLines lines of crash.log; no other file is touched, and a folder that does not exist stays that way.
// Returns the number of dumps removed.
int pruneCrashLogs(const std::filesystem::path& folder,int keepDumps=kCrashDumpsKept,int keepLines=kCrashLogLinesKept);

}  // namespace sm
