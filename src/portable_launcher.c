/* Generic launcher; contains no translated game instructions or ROM data. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
static HWND window;
static PROCESS_INFORMATION child;
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);SetBkMode(dc,TRANSPARENT);const wchar_t *text=L"Preparation automatique du moteur natif...\nPremier lancement : quelques minutes peuvent etre necessaires.\n\nAutomatic native engine preparation...\nThe first launch may take a few minutes.";RECT r={24,24,600,180};DrawTextW(dc,text,-1,&r,DT_LEFT|DT_WORDBREAK);EndPaint(h,&ps);return 0;}
 if(msg==WM_TIMER){DWORD code=0;if(FindWindowA("RunAndGun2Native100",NULL)){DestroyWindow(h);return 0;}if(GetExitCodeProcess(child.hProcess,&code)&&code!=STILL_ACTIVE){if(code)MessageBoxW(h,L"Preparation interrompue. Consulter le dossier diagnostics.\nPreparation stopped. See the diagnostics folder.",L"Run and Gun 2",MB_ICONERROR);DestroyWindow(h);}return 0;}
 if(msg==WM_CLOSE){ShowWindow(h,SW_MINIMIZE);return 0;}
 if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,PWSTR command,int show){(void)previous;(void)command;(void)show;
 wchar_t root[4096],cmd[8192],logpath[4096];GetModuleFileNameW(NULL,root,4096);wchar_t *last=wcsrchr(root,L'\\');if(last)*last=0;SetCurrentDirectoryW(root);CreateDirectoryW(L"diagnostics",NULL);
 swprintf(cmd,8192,L"\"%ls\\app\\python\\python.exe\" \"%ls\\app\\launch_native.py\"",root,root);swprintf(logpath,4096,L"%ls\\diagnostics\\LAUNCHER.log",root);
 SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};HANDLE log=CreateFileW(logpath,GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);STARTUPINFOW start;ZeroMemory(&start,sizeof start);start.cb=sizeof start;start.dwFlags=STARTF_USESTDHANDLES;start.hStdOutput=start.hStdError=log;HANDLE input=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);start.hStdInput=input;ZeroMemory(&child,sizeof child);
 if(!CreateProcessW(NULL,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,root,&start,&child)){MessageBoxW(NULL,L"Le dossier app est incomplet. Extraire tout le ZIP avant de lancer.\nExtract the complete ZIP before launching.",L"Run and Gun 2",MB_ICONERROR);return 2;}CloseHandle(log);CloseHandle(input);
 WNDCLASSW wc;ZeroMemory(&wc,sizeof wc);wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"RunAndGun2Preparation100";wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&wc);window=CreateWindowW(wc.lpszClassName,L"Run and Gun 2 - Preparation",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,660,240,NULL,NULL,instance,NULL);ShowWindow(window,SW_SHOW);SetTimer(window,1,250,NULL);
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}CloseHandle(child.hProcess);CloseHandle(child.hThread);return 0;
}
