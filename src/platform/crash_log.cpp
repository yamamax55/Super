#include "crash_log.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace sm {
namespace {

bool isCrashDump(const std::filesystem::path& file) {
    const std::wstring name=file.filename().wstring();
    return name.size()>10 && name.compare(0,6,L"crash-")==0 && file.extension()==L".dmp";
}

void trimLog(const std::filesystem::path& file,int keepLines) {
    std::vector<std::string> lines;
    {
        std::ifstream in(file,std::ios::binary);
        if(!in) return;
        for(std::string line;std::getline(in,line);) lines.push_back(line);
    }
    if(lines.size()<=static_cast<std::size_t>(keepLines)) return;
    // Written beside the log and renamed over it, so a failure half way leaves the old log.
    const std::filesystem::path next=std::filesystem::path(file).concat(L".tmp");
    {
        std::ofstream out(next,std::ios::binary|std::ios::trunc);
        if(!out) return;
        for(std::size_t i=lines.size()-static_cast<std::size_t>(keepLines);i<lines.size();++i) out<<lines[i]<<'\n';
        if(!out) return;
    }
    std::error_code error;
    std::filesystem::rename(next,file,error);
    if(error) std::filesystem::remove(next,error);
}

}  // namespace

std::filesystem::path crashLogFolder() {
    wchar_t* root=nullptr;
    std::size_t length=0;
    if(_wdupenv_s(&root,&length,L"LOCALAPPDATA")!=0 || !root || !*root) {
        std::free(root);
        return {};
    }
    const std::filesystem::path folder=std::filesystem::path(root)/L"Super"/L"logs";
    std::free(root);
    return folder;
}

int pruneCrashLogs(const std::filesystem::path& folder,int keepDumps,int keepLines) {
    std::error_code error;
    if(folder.empty() || !std::filesystem::is_directory(folder,error)) return 0;
    keepDumps=std::max(keepDumps,0);
    keepLines=std::max(keepLines,0);
    std::vector<std::filesystem::path> dumps;
    for(std::filesystem::directory_iterator it(folder,error),end;!error && it!=end;it.increment(error))
        if(it->is_regular_file(error) && isCrashDump(it->path())) dumps.push_back(it->path());
    std::sort(dumps.begin(),dumps.end(),[](const auto& a,const auto& b) { return a.filename().wstring()>b.filename().wstring(); });
    int removed=0;
    for(std::size_t i=static_cast<std::size_t>(keepDumps);i<dumps.size();++i)
        if(std::filesystem::remove(dumps[i],error)) ++removed;
    trimLog(folder/L"crash.log",keepLines);
    return removed;
}

}  // namespace sm
