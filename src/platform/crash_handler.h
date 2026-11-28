// The executable's crash record (tasks/steam-ready-code stage 1; tasks/steam-release/gap-list.md G1): on an exception nobody
// caught, an abort (std::terminate included), a CRT invalid parameter or a pure call, it writes a minidump and one line into
// the folder (crash_log.h names and prunes the files), tells the player where when asked to, and ends the process with a
// non-zero code. The executable only (build-app.ps1); no game rule lives here.
#pragma once

#include <filesystem>
#include <string>

namespace sm {

// folder: where the records go (made when there is something to write); an empty one installs nothing.
// notice: a message box with the folder after the records are written (the game's window; never a capture or a headless run,
//         which a script waits on).
// mode: a short word for the line (window, --capture-ui, --headless ...).
void installCrashHandler(const std::filesystem::path& folder,bool notice,const std::wstring& mode);

// `--crash-test <kind>`: av (a write through a null pointer), throw (a C++ exception nobody catches), abort, terminate (an
// exception out of another thread), stack (a stack
// overflow). Returns only for an unknown kind.
void crashForTest(const std::wstring& kind);

}  // namespace sm
