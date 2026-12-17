/* Native Windows host; GDI presentation, keyboard/XInput and V104 waveOut.
   No emulator process, video capture, saved game-state replay or ROM patches. */
#ifndef GX_DESKTOP_H
#define GX_DESKTOP_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
#include <math.h>
#include <direct.h>
#include "gx_renderer.h"
#include "gx_presentation.h"
#include "../v104/audio_live_v071.h"
#include "gx_gpu.h"
static HWND gx_window;
static GXRenderer gx_renderer;
static GXAspect gx_aspect;
static GXHDRenderer gx_hd;
static GXBoard gx_graphic_board;
static uint8_t gx_graphic_memory[0x1000000];
static unsigned gx_snapshot_valid,gx_resolution=1,gx_hd_resolution;
static uint64_t gx_hd_generation;
static unsigned gx_strength=70;

static void gx_copy_display_state(uint8_t *destination,const uint8_t *m){
 static const unsigned ranges[][2]={{0xd20000,0x4000},{0xd40000,0x18004},{0xd80000,0x20},{0xe00000,0x20},{0xe40000,4},{0xe60000,0x1000},{0xe80000,0x10000},{0xf00000,0x8000}};
 for(unsigned i=0;i<sizeof ranges/sizeof ranges[0];i++)memcpy(destination+ranges[i][0],m+ranges[i][0],ranges[i][1]);
}
static void gx_snapshot(const GXBoard *b,const uint8_t *m){
 gx_copy_display_state(gx_graphic_memory,m);
 gx_graphic_board.tiles=b->tiles;gx_snapshot_valid=1;
}


static unsigned gx_running=1,gx_wide,gx_english,gx_paused,gx_muted,gx_fast;
static unsigned gx_host_frames,gx_presented,gx_image_width=384,gx_have_image,gx_frame_captured,gx_autotest,gx_unthrottled;
static void gx_prepare_hd(void){if(gx_resolution>1&&gx_snapshot_valid&&(gx_hd_generation!=gx_renderer.frames||gx_hd_resolution!=gx_resolution)){gx_hd_frame(&gx_hd,&gx_renderer,&gx_graphic_board,gx_graphic_memory,gx_image_width,gx_resolution);gx_hd_generation=gx_renderer.frames;gx_hd_resolution=gx_resolution;}}
static LARGE_INTEGER gx_frequency,gx_started;
static char gx_settings[MAX_PATH],gx_eeprom_path[MAX_PATH];

static DWORD gx_key_until[256];
static unsigned gx_key_pressed(unsigned key){return (GetAsyncKeyState((int)key)&0x8000)||((int32_t)(gx_key_until[key&255]-GetTickCount())>0);}
static DWORD (WINAPI *gx_pad_get)(DWORD,XINPUT_STATE *);
static HMODULE gx_pad_library;
static unsigned gx_fullscreen;
static WINDOWPLACEMENT gx_windowed_place;
static HDC gx_back_dc;
static HBITMAP gx_back_bitmap;
static HGDIOBJ gx_back_original;
static int gx_back_w,gx_back_h;
static uint64_t gx_black_frames,gx_black_run,gx_black_run_max,gx_paints,gx_buffer_failures;
static void gx_back_release(void){if(gx_back_dc){SelectObject(gx_back_dc,gx_back_original);DeleteObject(gx_back_bitmap);DeleteDC(gx_back_dc);}gx_back_dc=NULL;gx_back_bitmap=NULL;gx_back_original=NULL;gx_back_w=gx_back_h=0;}
static HDC gx_back_acquire(HDC screen,int w,int h){
 if(w<=0||h<=0)return NULL;
 if(gx_back_dc&&gx_back_w==w&&gx_back_h==h)return gx_back_dc;
 gx_back_release();HDC dc=CreateCompatibleDC(screen);if(!dc)return NULL;
 HBITMAP bitmap=CreateCompatibleBitmap(screen,w,h);if(!bitmap){DeleteDC(dc);return NULL;}
 HGDIOBJ original=SelectObject(dc,bitmap);if(!original||original==HGDI_ERROR){DeleteObject(bitmap);DeleteDC(dc);return NULL;}
 gx_back_dc=dc;gx_back_bitmap=bitmap;gx_back_original=original;gx_back_w=w;gx_back_h=h;return dc;
}
static void gx_host_fullscreen(unsigned enabled){
 if(enabled==gx_fullscreen)return;
 if(enabled){
  MONITORINFO mi;memset(&mi,0,sizeof mi);mi.cbSize=sizeof mi;
  if(!GetMonitorInfoA(MonitorFromWindow(gx_window,MONITOR_DEFAULTTONEAREST),&mi))return;
  gx_windowed_place.length=sizeof gx_windowed_place;GetWindowPlacement(gx_window,&gx_windowed_place);
  gx_fullscreen=1;SetWindowLongPtrA(gx_window,GWL_STYLE,WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN);
  SetWindowPos(gx_window,HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,SWP_FRAMECHANGED);
 }else{
  gx_fullscreen=0;SetWindowLongPtrA(gx_window,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN);
  SetWindowPlacement(gx_window,&gx_windowed_place);SetWindowPos(gx_window,NULL,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
 }
 RECT a;GetClientRect(gx_window,&a);printf("GX_FULLSCREEN enabled=%u client=%ldx%ld source_width=%u borderless=1 resolution_changed=0\n",gx_fullscreen,a.right,a.bottom,gx_image_width);InvalidateRect(gx_window,NULL,FALSE);
}
static void gx_host_save_settings(void){char value[16];snprintf(value,sizeof value,"%u",menu.crt);WritePrivateProfileStringA("graphics","shader",value,gx_settings);snprintf(value,sizeof value,"%u",gx_resolution);WritePrivateProfileStringA("graphics","resolution",value,gx_settings);snprintf(value,sizeof value,"%u",gx_strength);WritePrivateProfileStringA("graphics","strength",value,gx_settings);snprintf(value,sizeof value,"%u",gx_fullscreen);WritePrivateProfileStringA("display","fullscreen",value,gx_settings);snprintf(value,sizeof value,"%u",gx_wide);WritePrivateProfileStringA("display","wide",value,gx_settings);snprintf(value,sizeof value,"%u",gx_english);WritePrivateProfileStringA("display","english",value,gx_settings);snprintf(value,sizeof value,"%u",gx_muted);WritePrivateProfileStringA("audio","mute",value,gx_settings);}
static void gx_host_resize(void){if(gx_fullscreen||IsZoomed(gx_window))return;RECT rect={0,0,gx_wide?1024:768,576};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);SetWindowPos(gx_window,NULL,0,0,rect.right-rect.left,rect.bottom-rect.top,SWP_NOMOVE|SWP_NOZORDER);}
static void gx_host_title(void){char title[256];snprintf(title,sizeof title,"Run and Gun 2 - V1.0.0 | Recomp by LoVeMaKeRz | %s | %s | %s",gx_wide?"16:9 match / menus 4:3":"4:3",gx_english?"5: coin / 1: start / arrows + Z X C":"5: credit / 1: jouer / fleches + Z X C",gx_fast?"FAST":"");SetWindowTextA(gx_window,title);}
#include "gx_pause.h"
#include "gx_video_trace.h"
static void gx_host_command(unsigned id){
 if(id==10)menu.crt=gx_shader_next(menu.crt);
 if(id==11)gx_resolution=gx_resolution%3+1;
 if(id==12&&menu.crt<12)gx_strength=gx_strength==25?50:gx_strength==50?70:gx_strength==70?100:25;
 if(id>=100&&id<117)menu.crt=gx_shader_valid(id-100);
 if(id>=201&&id<=203)gx_resolution=id-200;
 if(id>=300&&id<=400)gx_strength=id-300;
 if(id==10||id==11||id==12||id>=100){printf("GX_GRAPHICS shader=%u name=%s requested_raster=x%u shader_input=x%u strength=%u\n",menu.crt,gx_shader_name(menu.crt),gx_resolution,rg_mp_source_scale(menu.crt,gx_resolution),gx_strength);gx_hd_resolution=0;InvalidateRect(gx_window,NULL,FALSE);}
 if(id==1||id==9){gx_pause_toggle();return;}
 if(id==2){gx_wide^=1;gx_host_resize();}
 if(id==8)gx_host_fullscreen(!gx_fullscreen);
 if(id==3)gx_muted^=1;
 if(id==4)gx_english^=1;
 if(id==5){gx_pause_toggle();return;}
 if(id==6)gx_key_until['5']=GetTickCount()+250;
 if(id==7)gx_key_until['1']=GetTickCount()+250;
 gx_host_save_settings();gx_host_title();InvalidateRect(gx_window,NULL,FALSE);
}
static void gx_host_paint(void){
 PAINTSTRUCT ps;HDC screen=BeginPaint(gx_window,&ps);RECT area;GetClientRect(gx_window,&area);gx_prepare_hd();
 GXViewport v=gx_viewport(area.right,area.bottom,gx_image_width,1);
 const uint32_t *pixels=gx_resolution>1&&gx_hd_resolution==gx_resolution?gx_hd.image:gx_renderer.image;unsigned scale=pixels==gx_hd.image?gx_resolution:1;
 unsigned source_scale=rg_mp_source_scale(menu.crt,scale);const uint32_t *gpu_pixels=source_scale==1?gx_renderer.image:pixels;
 int presented=gx_boot_ready&&!gx_pause_open&&gx_have_image&&menu.crt&&crt_present(gx_window,area.right,area.bottom,v,(const uint8_t*)gpu_pixels,gx_image_width*source_scale,gx_image_width*source_scale,224*source_scale,menu.crt,gx_strength,source_scale,0,gpu_pixels);
 if(!presented)crt_hide();
 HDC dc=gx_back_acquire(screen,area.right,area.bottom);
 if(dc){
  FillRect(dc,&area,(HBRUSH)GetStockObject(BLACK_BRUSH));
  if(!presented&&gx_boot_ready&&gx_have_image&&v.w>0&&v.h>0){BITMAPINFO info;memset(&info,0,sizeof info);info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=gx_image_width*scale;info.bmiHeader.biHeight=-(int)(224*scale);info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;SetStretchBltMode(dc,COLORONCOLOR);StretchDIBits(dc,v.x,v.y,v.w,v.h,0,0,gx_image_width*scale,224*scale,pixels,&info,DIB_RGB_COLORS,SRCCOPY);}
  if(gx_pause_open||!gx_boot_ready)gx_panel(dc,area);
  BitBlt(screen,0,0,area.right,area.bottom,dc,0,0,SRCCOPY);gx_paints++;
 }else if(area.right>0&&area.bottom>0){gx_buffer_failures++;printf("GX_PRESENT_BUFFER allocation_failed width=%ld height=%ld error=%lu\n",area.right,area.bottom,GetLastError());}
 EndPaint(gx_window,&ps);
}
static LRESULT CALLBACK gx_host_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_SETFOCUS:case WM_WINDOWPOSCHANGED:
  if(gx_window)gx_update_cursor();
  break;
 case WM_SETCURSOR:
  if(LOWORD(lp)==HTCLIENT){SetCursor(gx_pause_open?LoadCursor(NULL,IDC_ARROW):NULL);return TRUE;}
  break;
 case WM_MOUSEMOVE:
 case WM_LBUTTONUP:
  if(gx_pause_open)gx_pause_mouse((int16_t)LOWORD(lp),(int16_t)HIWORD(lp),msg==WM_LBUTTONUP);
  return 0;
 case WM_ERASEBKGND:return 1;case WM_SIZE:InvalidateRect(window,NULL,FALSE);return 0;case WM_SYSKEYDOWN:if(wp==VK_F10){gx_host_command(9);return 0;}if(wp==VK_RETURN&&(lp&(1L<<29))){if(!(lp&(1L<<30)))gx_host_command(8);return 0;}break;case WM_CLOSE:crt_close();gx_running=0;DestroyWindow(window);return 0;case WM_DESTROY:gx_running=0;return 0;case WM_PAINT:gx_host_paint();return 0;case WM_COMMAND:gx_host_command(LOWORD(wp));return 0;case WM_KEYDOWN:printf("GX_HOST_KEY vk=%u\n",(unsigned)wp);gx_key_until[wp&255]=GetTickCount()+150;if(lp&(1L<<30))break;if(wp==VK_F12){rg_audio_host_pause(1);gx_trace_save();if(!gx_paused)rg_audio_host_pause(0);QueryPerformanceCounter(&gx_started);gx_host_frames=0;return 0;}if(gx_pause_key((unsigned)wp))return 0;if(wp==VK_F11)gx_host_command(8);if(wp==VK_F3)gx_host_command(10);if(wp==VK_F9)gx_host_command(11);if(wp==VK_F10)gx_host_command(9);if(wp==VK_F5)gx_host_command(12);if(wp==VK_F1)gx_host_command(1);if(wp==VK_F2)gx_host_command(2);if(wp==VK_F4)gx_host_command(3);if(wp==VK_F7)gx_host_command(4);if(wp=='P')gx_host_command(5);break;}
 return DefWindowProcA(window,msg,wp,lp);
}
static int gx_desktop_open(GXBoard *board,const char *graphics){
 SetProcessDPIAware();gx_autotest=getenv("GX_AUTOPLAY")!=NULL;gx_unthrottled=getenv("GX_UNTHROTTLED_TEST")!=NULL;char cwd[MAX_PATH];if(!_getcwd(cwd,sizeof cwd))return 0;snprintf(gx_settings,sizeof gx_settings,"%.220s/native_settings.ini",cwd);_mkdir("native_saves");snprintf(gx_eeprom_path,sizeof gx_eeprom_path,"%.210s/native_saves/eeprom.bin",cwd);
 unsigned start_fullscreen=GetPrivateProfileIntA("display","fullscreen",1,gx_settings)!=0;
 gx_resolution=gx_hd_scale(GetPrivateProfileIntA("graphics","resolution",1,gx_settings));menu.crt=gx_shader_valid(GetPrivateProfileIntA("graphics","shader",3,gx_settings));gx_strength=GetPrivateProfileIntA("graphics","strength",70,gx_settings);if(gx_strength>100)gx_strength=70;gx_gpu_environment();
 gx_wide=GetPrivateProfileIntA("display","wide",1,gx_settings)!=0;gx_english=GetPrivateProfileIntA("display","english",0,gx_settings)!=0;gx_muted=GetPrivateProfileIntA("audio","mute",0,gx_settings)!=0;
 FILE *f=fopen(gx_eeprom_path,"rb");if(f){uint8_t raw[128];size_t n=fread(raw,1,128,f);int c=fgetc(f);fclose(f);if(n==128&&c==EOF){for(unsigned i=0;i<64;i++)board->eeprom.words[i]=(uint16_t)gx_be16(raw+2*i);puts("GX_NATIVE_EEPROM loaded local native save");}else puts("GX_NATIVE_EEPROM invalid local file ignored; original retained");}
 if(!gx_renderer_init(&gx_renderer,graphics)){MessageBoxA(NULL,"Donnees graphiques locales absentes. Relancer la preparation automatique.","Run and Gun 2",MB_ICONERROR);return 0;}
 WNDCLASSA wc;memset(&wc,0,sizeof wc);wc.lpfnWndProc=gx_host_proc;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="RunAndGun2Native100";wc.hCursor=NULL;RegisterClassA(&wc);
 gx_window=CreateWindowA(wc.lpszClassName,"Run and Gun 2 Native",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,800,640,NULL,NULL,wc.hInstance,NULL);if(!gx_window)return 0;gx_host_resize();gx_host_title();if(start_fullscreen)gx_host_fullscreen(1);ShowWindow(gx_window,SW_SHOW);UpdateWindow(gx_window);gx_update_cursor();
 QueryPerformanceFrequency(&gx_frequency);QueryPerformanceCounter(&gx_started);
 gx_pad_library=LoadLibraryA("xinput1_4.dll");if(!gx_pad_library)gx_pad_library=LoadLibraryA("xinput9_1_0.dll");if(gx_pad_library){FARPROC proc=GetProcAddress(gx_pad_library,"XInputGetState");memcpy(&gx_pad_get,&proc,sizeof gx_pad_get);}
 _putenv("RUNGUN_AUDIO_LIVE=1");rg_audio_live_init();puts("GX_DESKTOP opened native=1 video=CPU_raster presentation=V104_Vulkan_or_buffered_GDI interpreter=0 jit=0 emulator=0");return 1;
}
static int gx_desktop_poll(GXBoard *b){MSG msg;while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageA(&msg);}if(!gx_running)return 0;
 unsigned pad=gx_pause_pad();
 while(gx_paused&&gx_running){
  Sleep(15);
  while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageA(&msg);}
  pad=gx_pause_pad();
  QueryPerformanceCounter(&gx_started);gx_host_frames=0;
 }
 if(!gx_running)return 0;
 if(gx_autotest)return 1;
 b->inputs=0xffffffff;b->dsw|=0x100u;b->service=0xffffffff;gx_fast=0;
 if(GetForegroundWindow()==gx_window||gx_key_pressed('5')||gx_key_pressed('1')){
  static const int keys[8]={VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,'Z','X','C','1'};for(unsigned i=0;i<8;i++)if(gx_key_pressed((unsigned)keys[i]))b->inputs&=~(1u<<(24+i));
  if(gx_key_pressed('5')){b->dsw&=~0x100u;}if(gx_key_pressed(VK_F8)){b->service&=~0x08000000u;}gx_fast=!!(GetAsyncKeyState(VK_F6)&0x8000);
  if(!gx_pad_block){XINPUT_STATE s;if(gx_pad_get&&gx_pad_get(0,&s)==ERROR_SUCCESS){unsigned w=pad;if((w&XINPUT_GAMEPAD_DPAD_LEFT)||s.Gamepad.sThumbLX<-12000)b->inputs&=~0x01000000u;if((w&XINPUT_GAMEPAD_DPAD_RIGHT)||s.Gamepad.sThumbLX>12000)b->inputs&=~0x02000000u;if((w&XINPUT_GAMEPAD_DPAD_UP)||s.Gamepad.sThumbLY>12000)b->inputs&=~0x04000000u;if((w&XINPUT_GAMEPAD_DPAD_DOWN)||s.Gamepad.sThumbLY<-12000)b->inputs&=~0x08000000u;if(w&XINPUT_GAMEPAD_A)b->inputs&=~0x10000000u;if(w&XINPUT_GAMEPAD_B)b->inputs&=~0x20000000u;if(w&XINPUT_GAMEPAD_X)b->inputs&=~0x40000000u;if(w&XINPUT_GAMEPAD_START)b->inputs&=~0x80000000u;if(w&XINPUT_GAMEPAD_BACK)b->dsw&=~0x100u;}}
 }
 if(gx_service_until==UINT64_MAX){
  gx_service_until=b->video.frames+120;
  printf("GX_SERVICE requested frame=%llu hold_frames=120\n",(unsigned long long)b->video.frames);
 }
 if(b->video.frames<gx_service_until)b->service&=~0x08000000u;
 static unsigned old_inputs=0xffffffff,old_coins=0xffffffff;if(b->inputs!=old_inputs||(b->dsw&0xf00)!=old_coins){printf("GX_HOST_INPUT value=%08x coins=%03x frame=%llu\n",b->inputs,b->dsw&0xf00,(unsigned long long)b->video.frames);const uint8_t *m=gx_main_memory();printf("GX_CREDIT_DIAG counters=%u/%u/%u/%u config=%u/%u phase=%u\n",gx_be16(m+0xc12700),gx_be16(m+0xc12710),gx_be16(m+0xc12720),gx_be16(m+0xc12730),gx_be16(m+0xc1000c),gx_be16(m+0xc1000e),m[0xc10001]);old_inputs=b->inputs;old_coins=b->dsw&0xf00;}return gx_running;
}
static void gx_desktop_draw(const GXBoard *b,const uint8_t *m){
 /* The CPU alternates banks for the two physical monitors. Only bank zero
    belongs in the single player window; never combine both live palettes. */
 unsigned width=gx_present_width(&gx_aspect,m,gx_wide);if(!gx_have_image||width!=gx_image_width){printf("GX_PRESENT requested=%s actual=%s source=%ux224 inputs=%02x frame=%llu\n",gx_wide?"16:9":"4:3",width==512?"16:9-court":"4:3-menu",width,gx_mixreg(m,45),(unsigned long long)b->video.frames);}gx_image_width=width;gx_renderer_frame(&gx_renderer,b,m,width);gx_snapshot(b,m);gx_trace_frame(b,m);gx_have_image=1;unsigned nonblack=0;for(unsigned i=0;i<width*224;i++)nonblack+=gx_renderer.image[i]!=0;if(!gx_boot_ready){
 if(nonblack>256)gx_boot_clear++;else gx_boot_clear=0;
 if(gx_boot_clear>=6||b->video.frames>=1200){
  gx_boot_ready=1;
  printf("GX_BOOT reveal frame=%llu stable=%u\n",(unsigned long long)b->video.frames,gx_boot_clear);
 }
 }if(!nonblack){if(!gx_black_run)printf("GX_SOURCE_BLACK begin_frame=%llu inputs=%02x\n",(unsigned long long)b->video.frames,gx_mixreg(m,45));gx_black_frames++;if(++gx_black_run>gx_black_run_max)gx_black_run_max=gx_black_run;}else{if(gx_black_run)printf("GX_SOURCE_BLACK end_frame=%llu black_presented_frames=%llu\n",(unsigned long long)b->video.frames,(unsigned long long)gx_black_run);gx_black_run=0;}const char *series=getenv("GX_CAPTURE_SERIES");static unsigned last_series=0;unsigned bucket=(unsigned)b->video.frames/40;if(series&&bucket!=last_series&&((b->video.frames>=2400&&b->video.frames<=3400)||(b->video.frames>=5400&&b->video.frames<=5600))){last_series=bucket;char path[4096];snprintf(path,sizeof path,"%s/%u.memory",series,bucket*40);FILE *sf=fopen(path,"wb");if(sf){fwrite(m,1,0x1000000,sf);fclose(sf);}snprintf(path,sizeof path,"%s/%u.tiles",series,bucket*40);sf=fopen(path,"wb");if(sf){fwrite(b->tiles.ram,1,sizeof b->tiles.ram,sf);fclose(sf);}snprintf(path,sizeof path,"%s/%u.raw",series,bucket*40);sf=fopen(path,"wb");if(sf){fwrite(gx_renderer.image,4,gx_image_width*224,sf);fclose(sf);}}gx_presented++;const char *capture=getenv("GX_NATIVE_CAPTURE");if(capture&&!gx_frame_captured&&b->ticks>=600000000){FILE *f=fopen(capture,"wb");if(f){fwrite(gx_renderer.image,4,gx_image_width*224,f);fclose(f);char path[4096];snprintf(path,sizeof path,"%s.memory",capture);f=fopen(path,"wb");if(f){fwrite(m,1,0x1000000,f);fclose(f);}snprintf(path,sizeof path,"%s.tiles",capture);f=fopen(path,"wb");if(f){fwrite(b->tiles.ram,1,sizeof b->tiles.ram,f);fclose(f);}gx_frame_captured=1;}}InvalidateRect(gx_window,NULL,FALSE);UpdateWindow(gx_window);
}
static uint8_t gx_pending_display[0x1000000];
static GXBoard gx_pending_board;
static unsigned gx_pending_valid;
static void gx_desktop_frame(GXBoard *b){
 gx_host_frames++;
 const uint8_t *m=gx_main_memory();
 if(!(m[0xe40000]&1)){
  if(gx_court_bank_delay(m)){
   if(gx_pending_valid){
    unsigned before=gx_pending_display[0xd4a018]&15;
    gx_court_complete_bank(gx_pending_display,m);
    unsigned after=gx_pending_display[0xd4a018]&15;
    if(before!=after)printf("GX_SPRITE_BANK_SYNC frame=%llu old=%u new=%u\n",
       (unsigned long long)gx_pending_board.video.frames,before,after);
    gx_desktop_draw(&gx_pending_board,gx_pending_display);
   }
   gx_copy_display_state(gx_pending_display,m);
   gx_pending_board.tiles=b->tiles;
   gx_pending_board.video=b->video;
   gx_pending_board.ticks=b->ticks;
   gx_pending_valid=1;
  }else{
   gx_pending_valid=0;
   gx_desktop_draw(b,m);
  }
 }
 LARGE_INTEGER now;QueryPerformanceCounter(&now);double elapsed=(double)(now.QuadPart-gx_started.QuadPart)/gx_frequency.QuadPart,target=gx_host_frames*(512.0*264.0/8000000.0);if(!gx_fast&&!gx_unthrottled&&target>elapsed){DWORD ms=(DWORD)((target-elapsed)*1000);if(ms>0&&ms<100)Sleep(ms);}if(gx_fast){QueryPerformanceCounter(&gx_started);gx_host_frames=0;}rg_audio_host_pump();
}
static void gx_desktop_audio(const float speaker[2]){int16_t out[2];for(unsigned i=0;i<2;i++){float v=gx_muted||!gx_boot_ready?0:speaker[i]*32768.0f;out[i]=v>32767?32767:v< -32768?-32768:(int16_t)v;}rg_audio_live_sample(out);}
static void gx_desktop_close(GXBoard *b){char temp[MAX_PATH+8],backup[MAX_PATH+8];snprintf(temp,sizeof temp,"%s.tmp",gx_eeprom_path);snprintf(backup,sizeof backup,"%s.bak",gx_eeprom_path);FILE *f=fopen(temp,"wb");if(f){for(unsigned i=0;i<64;i++){fputc(b->eeprom.words[i]>>8,f);fputc(b->eeprom.words[i]&255,f);}int ok=!ferror(f);if(fclose(f))ok=0;if(ok){CopyFileA(gx_eeprom_path,backup,FALSE);MoveFileExA(temp,gx_eeprom_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);}}
 printf("GX_GRAPHICS_RESULT shader=%u actual=%s resolution=%u hd_frames=%llu hd_terrain_pixels=%llu hd_sprite_pixels=%llu\n",menu.crt,crt_profile_name(menu.crt),gx_resolution,(unsigned long long)gx_hd.frames,(unsigned long long)gx_hd.terrain_pixels,(unsigned long long)gx_hd.sprite_pixels);printf("GX_HUD edge_anchor=1 moved_pixels=%llu relocated_layers=%llu guard_rejects=%llu\n",(unsigned long long)gx_renderer.hud_moved_pixels,(unsigned long long)gx_renderer.hud_layers_moved,(unsigned long long)gx_renderer.hud_guard_rejects);printf("GX_VIDEO_QUALITY buffered=1 paints=%llu allocation_failures=%llu source_black_frames=%llu longest_black_run=%llu fullscreen=%u\n",(unsigned long long)gx_paints,(unsigned long long)gx_buffer_failures,(unsigned long long)gx_black_frames,(unsigned long long)gx_black_run_max,gx_fullscreen);crt_close();rg_mp_report();gx_back_release();gx_host_save_settings();printf("GX_DESKTOP_RESULT presented=%u renderer_frames=%llu source_width=%u requested_wide=%u tile_pixels=%llu sprite_pixels=%llu terrain_pixels=%llu\n",gx_presented,(unsigned long long)gx_renderer.frames,gx_image_width,gx_wide,(unsigned long long)gx_renderer.tile_pixels,(unsigned long long)gx_renderer.sprite_pixels,(unsigned long long)gx_renderer.terrain_pixels);rg_audio_live_close();if(gx_pad_library)FreeLibrary(gx_pad_library);if(IsWindow(gx_window))DestroyWindow(gx_window);
}
#endif
