#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <string>
#include <stdexcept>
#include <cstdio>
#include <cstring>
#include "openvr.h"
namespace fs=std::filesystem;
using namespace vr;

bool run(const fs::path& exe,const std::wstring& args,bool wait){
    std::wstring command=L"\""+exe.wstring()+L"\" "+args;
    STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,exe.parent_path().c_str(),&si,&pi))return false;
    DWORD result=0;
    if(wait && (WaitForSingleObject(pi.hProcess,20000)!=WAIT_OBJECT_0 || !GetExitCodeProcess(pi.hProcess,&result)))result=1;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    return result==0;
}
bool ready(const fs::path& api){
    HMODULE dll=LoadLibraryExW(api.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll)return false;
    auto init=reinterpret_cast<decltype(&VR_InitInternal2)>(GetProcAddress(dll,"VR_InitInternal2"));
    auto get=reinterpret_cast<decltype(&VR_GetGenericInterface)>(GetProcAddress(dll,"VR_GetGenericInterface"));
    auto stop=reinterpret_cast<decltype(&VR_ShutdownInternal)>(GetProcAddress(dll,"VR_ShutdownInternal"));
    if(!init||!get||!stop)return false;
    auto deadline=GetTickCount64()+60000;
    EVRInitError error;
    do {
        init(&error,VRApplication_Background,nullptr);
        if(error==VRInitError_None)break;
        Sleep(500);
    }while(GetTickCount64()<deadline);
    if(error!=VRInitError_None)return false;
    auto sys=static_cast<IVRSystem*>(get(IVRSystem_Version,&error));
    bool ok=false;
    while(sys && GetTickCount64()<deadline){
        char serial[128]{};
        sys->GetStringTrackedDeviceProperty(0,Prop_SerialNumber_String,serial,sizeof(serial));
        auto left=sys->GetTrackedDeviceIndexForControllerRole(TrackedControllerRole_LeftHand);
        auto right=sys->GetTrackedDeviceIndexForControllerRole(TrackedControllerRole_RightHand);
        if(strcmp(serial,"JobMouse-HMD")==0 && left<k_unMaxTrackedDeviceCount && right<k_unMaxTrackedDeviceCount &&
           sys->IsTrackedDeviceConnected(left) && sys->IsTrackedDeviceConnected(right)){ok=true;break;}
        Sleep(250);
    }
    stop();return ok;
}
int wmain(int argc, wchar_t** argv){
    SetConsoleTitleW(L"Roblox VR");
    try{
        if(argc != 2 || std::wstring(argv[1]).empty() ||
           std::wstring(argv[1]).find_first_not_of(L"0123456789") != std::wstring::npos)
            throw std::runtime_error("Uso: JogarRobloxVR.exe PLACE_ID (somente numeros).");
        const auto uri = std::wstring(L"roblox://placeId=") + argv[1];
        wchar_t own[32768], programs[32768], customSteam[32768];
        if(!GetModuleFileNameW(nullptr,own,32768)||!GetEnvironmentVariableW(L"ProgramFiles(x86)",programs,32768))throw std::runtime_error("Falha ao localizar as pastas do Windows.");
        auto steamvr = fs::path(programs)/L"Steam/steamapps/common/SteamVR";
        const auto customLength = GetEnvironmentVariableW(L"STEAMVR_PATH", customSteam, 32768);
        if(customLength && customLength < 32768) steamvr = customSteam;
        const auto bin = steamvr/L"bin/win64";
        auto driver=fs::weakly_canonical(fs::path(own).parent_path()/L"../JobMouseVR");
        if(!fs::exists(driver/L"bin/win64/driver_jobmouse.dll"))throw std::runtime_error("Pasta JobMouseVR ausente.");
        puts("Preparando os controles e iniciando o SteamVR...");
        if(!run(bin/L"vrpathreg.exe",L"adddriver \""+driver.wstring()+L"\"",true))throw std::runtime_error("Falha ao registrar o driver no SteamVR.");
        if(!run(bin/L"vrstartup.exe",L"",false))throw std::runtime_error("Falha ao iniciar o SteamVR.");
        puts("Aguardando o headset e as duas maos...");
        if(!ready(bin/L"openvr_api.dll"))throw std::runtime_error("Os dispositivos virtuais nao ficaram prontos. Confira se o complemento jobmouse esta ativo no SteamVR.");
        run(bin/L"vrcmd.exe",L"--hidedashboard",true);
        auto modeScript=fs::path(own).parent_path()/L"ModoRoblox.ps1";
        wchar_t windows[32768];
        if(!GetWindowsDirectoryW(windows,32768) ||
           !run(fs::path(windows)/L"System32/WindowsPowerShell/v1.0/powershell.exe",
                L"-NoProfile -ExecutionPolicy RemoteSigned -File \""+modeScript.wstring()+L"\" -Vr",true))
            throw std::runtime_error("Feche o Roblox antes de abrir em VR.");
        if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",uri.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
            throw std::runtime_error("O Windows nao conseguiu abrir o Roblox Player.");
        return 0;
    }catch(const std::exception& e){MessageBoxA(nullptr,e.what(),"Roblox VR",MB_OK|MB_ICONERROR);return 1;}
}

