#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"advapi32.lib")
constexpr WORD EmbeddedDllResource=101;
bool IsElevated() {
    HANDLE token{};
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) return false;
    TOKEN_ELEVATION elevation{}; DWORD size=sizeof(elevation);
    bool elevated=GetTokenInformation(token,TokenElevation,&elevation,size,&size)&&elevation.TokenIsElevated!=0;
    CloseHandle(token);
    return elevated;
}
// Wine (yaagl / CrossOver on macOS, plain Wine on Linux) has no UAC tokens, so
// the elevation check cannot pass there even though the same user owns both
// processes. Detect the Wine ntdll export instead of skipping the check on
// real Windows.
bool RunningUnderWine() {
    HMODULE ntdll=GetModuleHandleW(L"ntdll.dll");
    return ntdll&&GetProcAddress(ntdll,"wine_get_version")!=nullptr;
}

uintptr_t RemoteModule(DWORD pid,const wchar_t* name) {
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(s==INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W e{sizeof(e)}; uintptr_t result{};
    for(BOOL ok=Module32FirstW(s,&e);ok;ok=Module32NextW(s,&e))
        if(!_wcsicmp(e.szModule,name)) { result=reinterpret_cast<uintptr_t>(e.modBaseAddr); break; }
    CloseHandle(s); return result;
}
uintptr_t MappedImage(HANDLE process,const wchar_t* name) {
    // Before the initial loader has run, Toolhelp returns ERROR_PARTIAL_COPY.
    // Locate the already-mapped ntdll image without assuming equal ASLR bases.
    uintptr_t cursor=0; MEMORY_BASIC_INFORMATION info{}; void* previous{};
    while(VirtualQueryEx(process,reinterpret_cast<void*>(cursor),&info,sizeof(info))) {
        if(info.Type==MEM_IMAGE&&info.AllocationBase!=previous) {
            previous=info.AllocationBase; wchar_t mapped[32768]{};
            if(K32GetMappedFileNameW(process,info.AllocationBase,mapped,32768)) {
                auto leaf=wcsrchr(mapped,L'\\');
                if(leaf&&!_wcsicmp(leaf+1,name)) return reinterpret_cast<uintptr_t>(info.AllocationBase);
            }
        }
        uintptr_t next=reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
        if(next<=cursor) break; cursor=next;
    }
    return 0;
}
bool InitializeLoader(HANDLE process) {
    auto local=GetModuleHandleW(L"ntdll.dll"); auto exitThread=GetProcAddress(local,"RtlExitUserThread");
    uintptr_t remote=MappedImage(process,L"ntdll.dll"); if(!remote||!exitThread) return false;
    auto entry=remote+reinterpret_cast<uintptr_t>(exitThread)-reinterpret_cast<uintptr_t>(local);
    HANDLE thread=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(entry),nullptr,0,nullptr);
    if(!thread) return false;
    bool ok=WaitForSingleObject(thread,30000)==WAIT_OBJECT_0; CloseHandle(thread); return ok;
}
std::vector<DWORD> FindProcesses(const std::wstring& exeName) {
    std::vector<DWORD> result;
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(s==INVALID_HANDLE_VALUE) return result;
    PROCESSENTRY32W e{sizeof(e)};
    for(BOOL ok=Process32FirstW(s,&e);ok;ok=Process32NextW(s,&e))
        if(!_wcsicmp(e.szExeFile,exeName.c_str())) result.push_back(e.th32ProcessID);
    CloseHandle(s); return result;
}
bool QueryImagePath(DWORD pid,std::wstring& path) {
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!process) return false;
    wchar_t buffer[32768]{}; DWORD size=static_cast<DWORD>(std::size(buffer));
    bool ok=QueryFullProcessImageNameW(process,0,buffer,&size)!=0;
    CloseHandle(process);
    if(ok) path=buffer;
    return ok;
}
BOOL CALLBACK UnityWindowCallback(HWND window,LPARAM data) {
    auto search=reinterpret_cast<std::pair<DWORD,bool>*>(data);
    DWORD pid{}; GetWindowThreadProcessId(window,&pid);
    if(pid!=search->first||!IsWindowVisible(window)) return TRUE;
    wchar_t name[128]{}; GetClassNameW(window,name,128);
    if(!wcscmp(name,L"UnityWndClass")) { search->second=true; return FALSE; }
    return TRUE;
}
bool HasUnityWindow(DWORD pid) {
    std::pair<DWORD,bool> search{pid,false};
    EnumWindows(UnityWindowCallback,reinterpret_cast<LPARAM>(&search));
    return search.second;
}
bool PickGame(std::filesystem::path& game) {
    wchar_t file[32768]{};
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.hwndOwner=GetConsoleWindow();
    ofn.lpstrFilter=L"PetitPlanet.exe\0PetitPlanet.exe\0Executable (*.exe)\0*.exe\0\0";
    ofn.lpstrFile=file; ofn.nMaxFile=static_cast<DWORD>(std::size(file));
    ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    ofn.lpstrTitle=L"Select PetitPlanet.exe";
    if(!GetOpenFileNameW(&ofn)) return false;
    game=file; return true;
}
bool InjectDll(HANDLE process,DWORD pid,const std::filesystem::path& dll) {
    auto loader=GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"LoadLibraryW");
    if(!loader) { std::cerr<<"Unable to resolve LoadLibraryW.\n"; return false; }
    HMODULE owner{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(loader),&owner);
    wchar_t ownerPath[MAX_PATH]{}; GetModuleFileNameW(owner,ownerPath,MAX_PATH);
    uintptr_t remoteBase=RemoteModule(pid,std::filesystem::path(ownerPath).filename().c_str());
    if(!remoteBase) { std::cerr<<"Unable to locate loader module in target: "<<GetLastError()<<"\n"; return false; }
    auto path=dll.wstring(); SIZE_T bytes=(path.size()+1)*sizeof(wchar_t);
    void* remote=VirtualAllocEx(process,nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!remote) { std::cerr<<"VirtualAllocEx failed: "<<GetLastError()<<"\n"; return false; }
    if(!WriteProcessMemory(process,remote,path.c_str(),bytes,nullptr)) {
        std::cerr<<"WriteProcessMemory failed: "<<GetLastError()<<"\n";
        VirtualFreeEx(process,remote,0,MEM_RELEASE); return false;
    }
    uintptr_t entry=remoteBase+(reinterpret_cast<uintptr_t>(loader)-reinterpret_cast<uintptr_t>(owner));
    HANDLE thread=CreateRemoteThread(process,nullptr,0,reinterpret_cast<LPTHREAD_START_ROUTINE>(entry),remote,0,nullptr);
    if(!thread) {
        std::cerr<<"CreateRemoteThread failed: "<<GetLastError()<<"\n";
        VirtualFreeEx(process,remote,0,MEM_RELEASE); return false;
    }
    DWORD wait=WaitForSingleObject(thread,30000),result{};
    GetExitCodeThread(thread,&result); CloseHandle(thread);
    VirtualFreeEx(process,remote,0,MEM_RELEASE);
    if(wait!=WAIT_OBJECT_0) { std::cerr<<"DLL load timed out.\n"; return false; }
    if(!result) { std::cerr<<"DLL could not load in the target process.\n"; return false; }
    return true;
}
int AttachToProcess(DWORD pid,const std::filesystem::path& dll) {
    if(RemoteModule(pid,L"PetitPlanetGM.dll")) {
        std::cerr<<"PetitPlanetGM.dll is already loaded in the game (PID="<<pid<<"). Close the game before injecting again.\n";
        return 3;
    }
    HANDLE process=OpenProcess(PROCESS_CREATE_THREAD|PROCESS_QUERY_INFORMATION|PROCESS_VM_OPERATION|
        PROCESS_VM_WRITE|PROCESS_VM_READ,FALSE,pid);
    if(!process) {
        std::cerr<<"OpenProcess("<<pid<<") failed: "<<GetLastError()<<". Run GMStart.exe as administrator.\n";
        return 2;
    }
    USHORT processMachine{},nativeMachine{};
    if(!IsWow64Process2(process,&processMachine,&nativeMachine)||processMachine!=IMAGE_FILE_MACHINE_UNKNOWN||
        nativeMachine!=IMAGE_FILE_MACHINE_AMD64) {
        std::cerr<<"Target must be x64.\n"; CloseHandle(process); return 3;
    }
    wchar_t eventName[96]{}; swprintf_s(eventName,L"Local\\PetitPlanetGMReady-%lu",pid);
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,eventName);
    bool ok=false;
    if(ready&&InjectDll(process,pid,dll)) {
        ok=WaitForSingleObject(ready,30000)==WAIT_OBJECT_0;
        if(!ok) std::cerr<<"DLL loaded but did not report ready in time. Inspect GMTool.log.\n";
    }
    if(ready) CloseHandle(ready);
    CloseHandle(process);
    if(ok) std::cout<<"Injected into running game (PID="<<pid<<"). Press Insert in the game window to toggle the panel.\n";
    return ok?0:3;
}
bool ExtractEmbeddedDll(std::filesystem::path& out) {
    HMODULE self{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&ExtractEmbeddedDll),&self)) return false;
    HRSRC resource=FindResourceW(self,MAKEINTRESOURCEW(EmbeddedDllResource),RT_RCDATA);
    if(!resource) return false;
    DWORD size=SizeofResource(self,resource); HGLOBAL data=LoadResource(self,resource);
    const void* bytes=data?LockResource(data):nullptr;
    if(!bytes||!size) return false;
    wchar_t local[32768]{}; DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",local,static_cast<DWORD>(std::size(local)));
    std::filesystem::path dir=length&&length<std::size(local)
        ?std::filesystem::path(local)/L"PetitPlanetGM"
        :std::filesystem::temp_directory_path()/L"PetitPlanetGM";
    std::error_code error; std::filesystem::create_directories(dir,error);
    auto target=dir/L"PetitPlanetGM.dll";
    auto temporary=dir/(L"PetitPlanetGM."+std::to_wstring(GetCurrentProcessId())+L".tmp");
    bool written=false;
    {
        std::ofstream file(temporary,std::ios::binary|std::ios::trunc);
        if(file) { file.write(static_cast<const char*>(bytes),size); file.close(); written=file.good(); }
    }
    if(!written) { std::filesystem::remove(temporary,error); return false; }
    if(MoveFileExW(temporary.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING)) { out=target; return true; }
    // The target is locked (a running game already mapped it) or read-only: use a unique copy.
    auto unique=dir/(L"PetitPlanetGM-"+std::to_wstring(GetTickCount64())+L".dll");
    if(MoveFileExW(temporary.c_str(),unique.c_str(),0)) { out=unique; return true; }
    std::filesystem::remove(temporary,error);
    return false;
}
std::filesystem::path ResolveDll(const std::filesystem::path& ownDir) {
    auto sibling=ownDir/L"PetitPlanetGM.dll";
    if(std::filesystem::is_regular_file(sibling)) return std::filesystem::absolute(sibling);
    std::filesystem::path extracted;
    return ExtractEmbeddedDll(extracted)?extracted:std::filesystem::path{};
}
int wmain(int argc,wchar_t** argv) {
    if(!IsElevated()&&!RunningUnderWine()) {
        MessageBoxW(nullptr,
            L"GMStart.exe cần chạy với quyền Administrator để inject vào game.\n\n"
            L"Administrator privileges are required.\n\n"
            L"Chuột phải GMStart.exe → \"Run as administrator\".\n"
            L"Right-click GMStart.exe → \"Run as administrator\".",
            L"Petit Planet Meguri",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND|MB_TOPMOST);
        return 1;
    }
    wchar_t own[32768]{}; GetModuleFileNameW(nullptr,own,32768);
    auto ownDir=std::filesystem::path(own).parent_path();
    std::filesystem::path game;
    if(argc>1) game=argv[1];
    else {
        // Prefer attaching to an already running game; otherwise let the user pick the EXE.
        auto running=FindProcesses(L"PetitPlanet.exe");
        std::wstring image;
        if(!running.empty()&&QueryImagePath(running[0],image)) game=image;
        else if(!PickGame(game)) { std::wcerr<<L"No game selected.\n"; return 1; }
    }
    if(!std::filesystem::is_regular_file(game)) {
        std::wcerr<<L"Game EXE missing. Drag the game EXE onto GMStart.exe.\n"; return 1;
    }
    game=std::filesystem::absolute(game);
    auto running=FindProcesses(game.filename().wstring());
    if(!running.empty()) {
        DWORD target=running.front();
        for(DWORD pid:running) if(HasUnityWindow(pid)) { target=pid; break; }
        if(RemoteModule(target,L"PetitPlanetGM.dll")) {
            std::cerr<<"PetitPlanetGM.dll is already loaded in the game (PID="<<target<<"). Close the game before injecting again.\n";
            return 3;
        }
        auto dll=ResolveDll(ownDir);
        if(dll.empty()) { std::wcerr<<L"PetitPlanetGM.dll missing (no copy next to GMStart.exe and none embedded).\n"; return 1; }
        return AttachToProcess(target,dll);
    }
    auto dll=ResolveDll(ownDir);
    if(dll.empty()) { std::wcerr<<L"PetitPlanetGM.dll missing (no copy next to GMStart.exe and none embedded).\n"; return 1; }
    std::wstring command=L"\""+game.wstring()+L"\"";
    if(argc>2) for(int i=2;i<argc;++i) command+=L" \""+std::wstring(argv[i])+L"\"";
    PROCESS_INFORMATION pi{}; STARTUPINFOW si{sizeof(si)};
    if(!CreateProcessW(game.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,game.parent_path().c_str(),&si,&pi)) { std::wcerr<<L"Launch failed: "<<GetLastError()<<L"\n"; return 2; }
    auto finish=[&](bool success) {
        // Only terminate the suspended process that this invocation created.
        if(!success) TerminateProcess(pi.hProcess,1);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return success?0:3;
    };
    USHORT processMachine{},nativeMachine{};
    if(!IsWow64Process2(pi.hProcess,&processMachine,&nativeMachine)||processMachine!=IMAGE_FILE_MACHINE_UNKNOWN||nativeMachine!=IMAGE_FILE_MACHINE_AMD64) { std::cerr<<"Target must be x64.\n"; return finish(false); }
    if(!InitializeLoader(pi.hProcess)) { std::cerr<<"Target loader initialization failed: "<<GetLastError()<<"\n"; return finish(false); }
    wchar_t eventName[96]{}; swprintf_s(eventName,L"Local\\PetitPlanetGMReady-%lu",pi.dwProcessId);
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,eventName);
    bool injected=ready&&InjectDll(pi.hProcess,pi.dwProcessId,dll);
    if(!injected||WaitForSingleObject(ready,30000)!=WAIT_OBJECT_0) {
        std::cerr<<"DLL could not initialize. Inspect GMTool.log.\n";
        if(ready) CloseHandle(ready); return finish(false);
    }
    CloseHandle(ready);
    if(ResumeThread(pi.hThread)==DWORD(-1)) { std::cerr<<"Could not resume target.\n"; return finish(false); }
    std::cout<<"GM tool loaded. PID="<<pi.dwProcessId<<". Insert toggles panel. See GMTool.log.\n";
    return finish(true);
}
