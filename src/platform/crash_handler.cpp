// tasks/steam-ready-code stage 1 (gap-list G1). What the handler may do after a crash is little: the heap and the loader
// may be broken and the stack may be used up, so everything it needs is made at install time (the paths in fixed buffers, the
// writer thread, dbghelp.dll already loaded) and the crashing thread only fills a few fields, wakes the writer and waits.
// The writer uses the Win32 file calls and StringCch* alone: no std::string, no filesystem, no allocation.
#include "crash_handler.h"

#include <windows.h>
#include <dbghelp.h>
#include <strsafe.h>

#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <thread>

namespace sm {
namespace {

// The paths without exception pointers (abort, invalid parameter, pure call) raise one of these to get a context.
constexpr DWORD kCodeAbort=0xE0000001, kCodeInvalidParameter=0xE0000002, kCodePureCall=0xE0000003;
constexpr UINT kExitAbort=3;              // what the CRT's abort exits with
constexpr DWORD kWriteTimeoutMs=20000;    // a writer that hangs (a held lock) does not keep a dead process alive

struct CrashState {
    wchar_t parent[600];   // made before the folder (%LOCALAPPDATA%\Super on a machine that never ran the game)
    wchar_t folder[600];
    wchar_t exeName[260];
    char mode[80];
    bool notice;
    decltype(&MiniDumpWriteDump) writeDump;
    HMODULE exe;
    DWORD exeSize;
    DWORD stamp;           // the executable's link time (there is no version number yet: gap-list B4)
    HANDLE request, written, done, thread;
    DWORD writerId;
    volatile LONG entered;
    // The crash: filled by the crashing thread before `request` is set.
    EXCEPTION_POINTERS* pointers;
    DWORD threadId;
    const char* kind;
};
CrashState g{};

void writeText(HANDLE file,const char* text) {
    DWORD done=0;
    WriteFile(file,text,static_cast<DWORD>(lstrlenA(text)),&done,nullptr);
}

const wchar_t* baseName(const wchar_t* path) {
    const wchar_t* name=path;
    for(const wchar_t* p=path;*p;++p)
        if(*p==L'\\' || *p==L'/') name=p+1;
    return name;
}

// The crash's call stack as offsets into the executable, innermost first (the frames of other modules are skipped): what the
// link map turns into function names when only the line reaches the developer. A stack too broken to walk gives what was
// found so far (the fault is caught here, not taken as a second crash). 16: an exception that ends in std::terminate has about
// ten frames of the C++ runtime (statically linked, so inside the executable) above the function that threw (the review, R4).
constexpr int kStackFrames=16;
int executableFrames(const CONTEXT* start,unsigned long long* offsets) {
    int count=0;
    __try {
        CONTEXT context=*start;
        const DWORD64 low=reinterpret_cast<DWORD64>(g.exe), high=low+g.exeSize;
        for(int depth=0;depth<96 && count<kStackFrames && context.Rip!=0;++depth) {
            if(context.Rip>=low && context.Rip<high) offsets[count++]=context.Rip-low;
            DWORD64 base=0;
            RUNTIME_FUNCTION* const function=RtlLookupFunctionEntry(context.Rip,&base,nullptr);
            if(!function) {   // a leaf function: the return address is on top of the stack
                context.Rip=*reinterpret_cast<const DWORD64*>(context.Rsp);
                context.Rsp+=8;
            } else {
                void* handlerData=nullptr;
                DWORD64 establisher=0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER,base,context.Rip,function,&context,&handlerData,&establisher,nullptr);
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
    }
    return count;
}

bool appendLog(const char* text) {
    wchar_t path[700];
    if(FAILED(StringCchPrintfW(path,ARRAYSIZE(path),L"%s\\crash.log",g.folder))) return false;
    const HANDLE file=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD done=0;
    const bool ok=WriteFile(file,text,static_cast<DWORD>(lstrlenA(text)),&done,nullptr)!=FALSE;
    CloseHandle(file);
    return ok;
}

DWORD WINAPI writerThread(void*) {
    WaitForSingleObject(g.request,INFINITE);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    CreateDirectoryW(g.parent,nullptr);
    CreateDirectoryW(g.folder,nullptr);

    // The dump's name goes into the line and the line is written first (the review, R2): writing the dump takes the process
    // heap, which the crashed thread may hold for ever, and a line without its dump still says where it happened.
    char dumpName[80]="none";
    if(g.writeDump)
        StringCchPrintfA(dumpName,ARRAYSIZE(dumpName),"crash-%04u%02u%02u-%02u%02u%02u-%lu.dmp",now.wYear,now.wMonth,now.wDay,
                         now.wHour,now.wMinute,now.wSecond,GetCurrentProcessId());

    // The line: where it happened as module+offset (the load address changes every run; the offset is what the link map lists).
    const EXCEPTION_RECORD* record=g.pointers?g.pointers->ExceptionRecord:nullptr;
    void* const address=record?record->ExceptionAddress:nullptr;
    MEMORY_BASIC_INFORMATION region{};
    HMODULE module=nullptr;
    if(address && VirtualQuery(address,&region,sizeof(region))!=0 && region.Type==MEM_IMAGE)
        module=static_cast<HMODULE>(region.AllocationBase);
    wchar_t modulePath[600];
    const wchar_t* moduleName=L"?";
    if(module && module==g.exe) moduleName=g.exeName;
    else if(module) {
        const DWORD length=GetModuleFileNameW(module,modulePath,ARRAYSIZE(modulePath));
        if(length>0 && length<ARRAYSIZE(modulePath)) moduleName=baseName(modulePath);
    }
    char moduleUtf8[300]="?";
    WideCharToMultiByte(CP_UTF8,0,moduleName,-1,moduleUtf8,sizeof(moduleUtf8),nullptr,nullptr);
    moduleUtf8[sizeof(moduleUtf8)-1]='\0';
    const unsigned long long offset=
        module?static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(address)-reinterpret_cast<std::uintptr_t>(module))
              :static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(address));
    char stack[kStackFrames*20+8]="";
    unsigned long long frames[kStackFrames];
    const int frameCount=g.pointers && g.pointers->ContextRecord?executableFrames(g.pointers->ContextRecord,frames):0;
    for(int i=0;i<frameCount;++i) {
        char one[24];
        StringCchPrintfA(one,ARRAYSIZE(one),i==0?"0x%llX":",0x%llX",frames[i]);
        StringCchCatA(stack,ARRAYSIZE(stack),one);
    }
    char line[1100];
    StringCchPrintfA(line,ARRAYSIZE(line),
                     "%04u-%02u-%02uT%02u:%02u:%02u kind=%s code=0x%08lX at=%s+0x%llX stack=%s thread=%lu mode=%s build=0x%08lX dump=%s\r\n",
                     now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,g.kind?g.kind:"?",
                     record?record->ExceptionCode:0ul,moduleUtf8,offset,frameCount?stack:"none",g.threadId,g.mode,g.stamp,dumpName);
    const bool logged=appendLog(line);
    // A run a script waits on: the same line on the standard output, with the folder.
    const HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE);
    if(!g.notice && out && out!=INVALID_HANDLE_VALUE) {
        char folderUtf8[1900]="";
        WideCharToMultiByte(CP_UTF8,0,g.folder,-1,folderUtf8,sizeof(folderUtf8),nullptr,nullptr);
        folderUtf8[sizeof(folderUtf8)-1]='\0';
        writeText(out,"CRASH: ");
        writeText(out,line);
        writeText(out,"CRASH RECORD: ");
        writeText(out,folderUtf8);
        writeText(out,"\r\n");
    }

    // The minidump (the stacks and the modules, no heap). One that could not be written is removed, and the log says so.
    bool dumped=false;
    wchar_t path[700];
    if(g.writeDump && SUCCEEDED(StringCchPrintfW(path,ARRAYSIZE(path),L"%s\\%hs",g.folder,dumpName))) {
        const HANDLE file=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION info{};
            info.ThreadId=g.threadId;
            info.ExceptionPointers=g.pointers;
            info.ClientPointers=FALSE;
            dumped=g.writeDump(GetCurrentProcess(),GetCurrentProcessId(),file,MiniDumpNormal,g.pointers?&info:nullptr,nullptr,
                               nullptr)!=FALSE;
            CloseHandle(file);
            if(!dumped) DeleteFileW(path);
        }
    }
    if(!dumped && g.writeDump) {
        char failed[160];
        StringCchPrintfA(failed,ARRAYSIZE(failed),"%04u-%02u-%02uT%02u:%02u:%02u dump-failed %s\r\n",now.wYear,now.wMonth,now.wDay,
                         now.wHour,now.wMinute,now.wSecond,dumpName);
        appendLog(failed);
    }
    SetEvent(g.written);
    if(g.notice) {
        wchar_t text[1000];
        if(logged || dumped)
            StringCchPrintfW(text,ARRAYSIZE(text),
                             L"予期しない問題が起きたため、ゲームを終了します。\n\n問題の記録を次のフォルダーに残しました。\n%s",g.folder);
        else StringCchCopyW(text,ARRAYSIZE(text),L"予期しない問題が起きたため、ゲームを終了します。\n\n問題の記録は残せませんでした。");
        MessageBoxW(nullptr,text,L"Super",MB_OK|MB_ICONERROR|MB_SETFOREGROUND|MB_TOPMOST);
    }
    SetEvent(g.done);
    return 0;
}

// On the crashing thread: hand the crash to the writer and wait for it (and for the player to close the notice).
void record(EXCEPTION_POINTERS* pointers,const char* kind) {
    if(InterlockedExchange(&g.entered,1)!=0) {
        // A second crash while the first is being written. The writer itself: nothing more can be recorded.
        if(GetCurrentThreadId()==g.writerId) TerminateProcess(GetCurrentProcess(),kExitAbort);
        Sleep(INFINITE);   // another thread: the first crash ends the process
    }
    g.pointers=pointers;
    g.threadId=GetCurrentThreadId();
    g.kind=kind;
    SetEvent(g.request);
    if(WaitForSingleObject(g.written,kWriteTimeoutMs)==WAIT_OBJECT_0 && g.notice) WaitForSingleObject(g.done,INFINITE);
}

LONG recordFilter(EXCEPTION_POINTERS* pointers,const char* kind) {
    record(pointers,kind);
    return EXCEPTION_EXECUTE_HANDLER;
}

LONG WINAPI onUnhandled(EXCEPTION_POINTERS* pointers) {
    record(pointers,"exception");
    TerminateProcess(GetCurrentProcess(),pointers->ExceptionRecord->ExceptionCode);
    return EXCEPTION_EXECUTE_HANDLER;
}

// No exception came with these, so one is raised here for the dump to have this thread's context.
void recordHere(const char* kind,DWORD code) {
    __try {
        RaiseException(code,EXCEPTION_NONCONTINUABLE,0,nullptr);
    } __except(recordFilter(GetExceptionInformation(),kind)) {
    }
    TerminateProcess(GetCurrentProcess(),kExitAbort);
}

void onAbort(int) { recordHere("abort",kCodeAbort); }
void onInvalidParameter(const wchar_t*,const wchar_t*,const wchar_t*,unsigned int,std::uintptr_t) {
    recordHere("invalid_parameter",kCodeInvalidParameter);
}
void onPureCall() { recordHere("purecall",kCodePureCall); }

// `--crash-test stack`: the condition and the volatile keep the compiler from seeing that this never returns.
int deepen(volatile int* depth) {
    volatile int pad[512];
    pad[0]=*depth+1;
    if(pad[0]<0) return 0;
    return deepen(pad)+pad[0];
}

}  // namespace

void installCrashHandler(const std::filesystem::path& folder,bool notice,const std::wstring& mode) {
    if(folder.empty() || g.thread) return;
    if(FAILED(StringCchCopyW(g.folder,ARRAYSIZE(g.folder),folder.wstring().c_str())) ||
       FAILED(StringCchCopyW(g.parent,ARRAYSIZE(g.parent),folder.parent_path().wstring().c_str())))
        return;
    wchar_t exePath[600];
    const DWORD length=GetModuleFileNameW(nullptr,exePath,ARRAYSIZE(exePath));
    StringCchCopyW(g.exeName,ARRAYSIZE(g.exeName),length>0 && length<ARRAYSIZE(exePath)?baseName(exePath):L"exe");
    WideCharToMultiByte(CP_UTF8,0,mode.c_str(),-1,g.mode,sizeof(g.mode),nullptr,nullptr);
    g.mode[sizeof(g.mode)-1]='\0';
    g.notice=notice;
    g.exe=GetModuleHandleW(nullptr);
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(g.exe);
    const auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const BYTE*>(g.exe)+dos->e_lfanew);
    g.stamp=nt->FileHeader.TimeDateStamp;
    g.exeSize=nt->OptionalHeader.SizeOfImage;
    // The system's dbghelp.dll, loaded now (not at the crash) and from System32 alone (never from beside the executable).
    if(const HMODULE dbghelp=LoadLibraryExW(L"dbghelp.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32))
        g.writeDump=reinterpret_cast<decltype(g.writeDump)>(reinterpret_cast<void*>(GetProcAddress(dbghelp,"MiniDumpWriteDump")));
    g.request=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    g.written=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    g.done=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!g.request || !g.written || !g.done) return;
    g.thread=CreateThread(nullptr,0,writerThread,nullptr,0,&g.writerId);
    if(!g.thread) return;
    ULONG guarantee=64*1024;   // room for the filter on this thread after a stack overflow
    SetThreadStackGuarantee(&guarantee);
    // Not chained to the filter that was there: the CRT's turns a C++ throw into terminate() and the throw's context is lost.
    SetUnhandledExceptionFilter(onUnhandled);
    // abort(): std::terminate (an exception out of a noexcept function or of a thread) ends there on every thread.
    std::signal(SIGABRT,onAbort);
    _set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
    _set_invalid_parameter_handler(onInvalidParameter);
    _set_purecall_handler(onPureCall);
}

void crashForTest(const std::wstring& kind) {
    if(kind==L"av") {
        volatile int* const nowhere=nullptr;
        *nowhere=1;
    } else if(kind==L"throw") {
        throw std::runtime_error("crash test");
    } else if(kind==L"abort") {
        std::abort();
    } else if(kind==L"terminate") {   // an exception out of another thread: std::terminate, then abort, on that thread
        std::thread([] { throw std::runtime_error("crash test"); }).join();
    } else if(kind==L"stack") {
        volatile int depth=0;
        depth=deepen(&depth);
    }
}

}  // namespace sm
