#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,LPWSTR arg,int show){
    (void)h;(void)prev;(void)show;
    int test=wcscmp(arg,L"--self-test")==0;
#ifdef RG_BENCHMARK_LAUNCHER
    const wchar_t *option=L" --benchmark";
#else
    const wchar_t *option=test?L" --self-test":L"";
#endif
    wchar_t root[32768],exe[32768],cmd[32768],error[512];
    DWORD n=GetModuleFileNameW(NULL,root,32768),err=0,code=1;
    if(!n||n>=32768){err=GetLastError();goto fail;}
    wchar_t *slash=wcsrchr(root,L'\\');if(!slash)goto fail;*slash=0;
    if(swprintf(exe,32768,L"%ls\\app\\python\\pythonw.exe",root)<0)goto fail;
    if(swprintf(cmd,32768,L"\"%ls\" -B \"%ls\\app\\player_v100.py\"%ls",exe,root,option)<0)goto fail;
    STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof(si);
    if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,root,&si,&pi)){err=GetLastError();goto fail;}
    CloseHandle(pi.hThread);
    if(WaitForSingleObject(pi.hProcess,INFINITE)==WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess,&code)){
        CloseHandle(pi.hProcess);
        if(code!=0 && code!=101 && !test){swprintf(error,512,L"Player startup failed / Echec du demarrage (0x%08lX).\nSee diagnostics / Consultez le dossier diagnostics.", (unsigned long)code);MessageBoxW(NULL,error,L"Run and Gun Recomp",MB_ICONERROR|MB_OK);}
        return (int)code;
    }
    err=GetLastError();CloseHandle(pi.hProcess);
fail:
    if(!test){swprintf(error,512,L"Cannot start bundled runtime / Impossible de demarrer le moteur integre.\nWindows error / Erreur Windows: %lu\nExtract the entire ZIP / Decompressez tout le ZIP.",(unsigned long)err);MessageBoxW(NULL,error,L"Run and Gun Recomp",MB_ICONERROR|MB_OK);}
    return 1;
}
