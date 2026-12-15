/* Optional native host; renderer and audio remain experimental. */
#define _POSIX_C_SOURCE 200809L
#include "live_v050.h"
#include "host_input_v055.h"
#include "video_watch_v057.h"
#include "renderer_wide_v067.h"
#include "wide_policy_v074.h"
#include "preview_v089.h"
#include "sprite_visibility_v066.h"
#include "pad_recovery_v065.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
#include <mmsystem.h>
#include "fullscreen_v059.h"
#include "language_v088.h"
#include "ui_v098.h"
#else
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#endif
static uint8_t terrain[0x200000],sprites[0x800000],text[0x20000],rgb[RG_PIXELS*3],wide_rgb[RG_WIDE_PIXELS*3];
#include "resolution_v077.h"
static uint8_t hd_rgb[RG_HD_MAX_PIXELS*3];
#ifdef _WIN32
static uint32_t hd_packed[RG_HD_MAX_PIXELS];
#define RG_HD_PACKED hd_packed
#else
#define RG_HD_PACKED NULL
#endif
static unsigned resolution=1,render_scale=1;
static unsigned wide_mode,wide_active,wide_frames,scene_mode,scene_stage,scene_sub;
static unsigned wide_sprite_fix=1, sprite_frame, dma_max;
static unsigned long long sprite_checks,sprite_rescues,edge_pixels;
static unsigned edge_enabled=1,edge_frames,scenery_margin=1;
static unsigned long long scenery_rescues;
static unsigned multipart=1, projected=1, mark_requested, mark_count;
static const char *mark_prefix;
#include "sprite_trace_v068.h"
#include "crowd_host_v070.inc"
extern int rg_render_wide_trace_v070(const uint8_t*,size_t,const uint8_t*,const uint8_t*,const uint8_t*,uint8_t*,unsigned,unsigned*,unsigned,RGSpriteTrace*,const uint8_t*);
extern int rg_render_wide_trace_v077(const uint8_t*,size_t,const uint8_t*,const uint8_t*,const uint8_t*,uint8_t*,unsigned,unsigned*,unsigned,RGSpriteTrace*,const uint8_t*,unsigned);
extern int rg_render_hd_packed_v077(const uint8_t*,size_t,const uint8_t*,const uint8_t*,const uint8_t*,uint8_t*,unsigned,unsigned,const uint8_t*,unsigned,unsigned,unsigned,uint32_t*);
static unsigned long long multipart_rescues, remaining[10], per_site[10];
static const unsigned sites66[]={0xd61e,0xd62e,0xd772,0xd782,0xd906,0xd916,0xda44,0xda54,0x2b074,0x2b09a};
unsigned rg_live_sprite_limit(unsigned site,unsigned old,unsigned value){
 unsigned enable=wide_sprite_fix && scene_mode==2 && (scene_stage==5||scene_stage==0x0b) && rg_wide_active(wide_mode,scene_mode,scene_stage,scene_sub);
 unsigned base=rg_sprite_bound(site,old,enable);
 unsigned bound=rg_sprite_bound_v065(site,old,enable,scenery_margin);
 if(rg_sprite_recovered(site,base,bound,value))scenery_rescues++;
 unsigned previous=bound;bound=rg_sprite_bound_v066(site,old,enable,scenery_margin,multipart);
 if(enable&&scenery_margin&&multipart&&projected){
  if(site!=0x2b074&&site!=0x2b09a)bound=rg_sprite_negative(site)?0xfe01u:0x1ffu;
 }
 if(enable){for(unsigned i=0;i<10;i++)if(sites66[i]==site){
  if(rg_sprite_recovered(site,previous,bound,value)){multipart_rescues++;per_site[i]++;}
  if(rg_sprite_negative(site)?(value&65535u)<=bound:(value&65535u)>bound)remaining[i]++;
  break;
 }}
 if(bound!=old){sprite_checks++;if(rg_sprite_recovered(site,old,bound,value)){
  sprite_rescues++;if(sprite_rescues<=24)fprintf(stderr,"LIVE_SPRITE_RESCUE frame=%u site=%06x x=%d old=%04x new=%04x\n",sprite_frame,site,(int)(int16_t)value,old,bound);
 }}return bound;
}
static unsigned last_scene_mode=256,last_scene_stage=256,last_scene_sub=256,last_wide_mode=256;
void rg_live_scene(unsigned mode,unsigned stage,unsigned sub){scene_mode=mode;scene_stage=stage;scene_sub=sub;}
static void wide_key_toggle(void){wide_mode=rg_wide_manual(wide_active);fprintf(stderr,"LIVE_WIDE mode=%u (%s)\n",wide_mode,rg_wide_mode_name(wide_mode));}
static void wide_key_auto(void){wide_mode=RG_WIDE_AUTO;fprintf(stderr,"LIVE_WIDE mode=%u (%s)\n",wide_mode,rg_wide_mode_name(wide_mode));}
static unsigned current_width(void){return wide_active?RG_WIDE_W:RG_W;}
static unsigned visible_width(void){return (wide_active?RG_WIDE_W:RG_VISIBLE_W)*render_scale;}
static unsigned display_width(void){return current_width()*render_scale;}
static unsigned display_height(void){return RG_H*render_scale;}
static const uint8_t *current_rgb(void){return wide_active?wide_rgb:rgb;}
static const uint8_t *display_rgb(void){return render_scale>1?hd_rgb:current_rgb();}
static unsigned keys,coin,manual,active,quit,headless,sample,limit,rendered,script_mode;
static unsigned service_until,service_ready;
/* A service switch is held for an emulated interval, never by wall time. */
unsigned rg_live_service(void){return sprite_frame<service_until;}
static void service_pulse(void){if(!service_ready){fputs("LIVE_SERVICE blocked during initial self-test\n",stderr);return;}service_until=sprite_frame+30;fprintf(stderr,"LIVE_SERVICE pulse frame=%u\n",sprite_frame);}

#include "live_script_v050.h"
static RGScript script;
static uint8_t ports[5];
static uint8_t logged_ports[5]={255,255,255,255,255};
static void record_inputs(unsigned frame){
 if(memcmp(logged_ports,ports,sizeof ports)==0)return;
 memcpy(logged_ports,ports,sizeof ports);
 fprintf(stderr,"INPUT_FRAME frame=%u p0=%u p1=%u p2=%u p3=%u p4=%u\n",frame,(unsigned)ports[0],(unsigned)ports[1],(unsigned)ports[2],(unsigned)ports[3],(unsigned)ports[4]);
}
static uint64_t deadline,perf_start,perf_previous,perf_compute,perf_max;
static unsigned perf_frames,perf_late;
static uint64_t rg_perf_core,rg_perf_wait,rg_perf_frame_gap;static unsigned rg_perf_count;static uint64_t rg_perf_last_end;
static RGVideoWatch video_watch;
static unsigned present_errors;
static void video_report(void){
 fprintf(stderr,"LIVE_CROWD_RESULT enabled=%u observed=%llu frames=%llu candidates=%llu\n",crowd_enabled,crowd_writes,crowd_frames,crowd_total);
 fprintf(stderr,"LIVE_MULTIPART_RESULT enabled=%u extra_rescues=%llu marks=%u projected=%u\n",multipart,multipart_rescues,mark_count,projected);
 for(unsigned i=0;i<10;i++)fprintf(stderr,"LIVE_SPRITE_SITE site=%06x extra=%llu rejected=%llu\n",sites66[i],per_site[i],remaining[i]);
 fprintf(stderr,"LIVE_SPRITE_RESULT enabled=%u checks=%llu rescued=%llu dma_max=%u\n",wide_sprite_fix,sprite_checks,sprite_rescues,dma_max);
 fprintf(stderr,"LIVE_SCENERY_RESULT enabled=%u extra_rescues=%llu\n",scenery_margin,scenery_rescues);
 fprintf(stderr,"LIVE_EDGE_RESULT enabled=%u frames=%u pixels=%llu\n",edge_enabled,edge_frames,edge_pixels);
 fprintf(stderr,"LIVE_WIDE_RESULT frames=%u\n",wide_frames);if(video_watch.samples)fprintf(stderr,"LIVE_VIDEO samples=%u dark=%u dark_runs=%u isolated_dark=%u longest_dark=%u current_dark=%u present_errors=%u sample_interval=%u\n",video_watch.samples,video_watch.dark,video_watch.runs,video_watch.isolated,video_watch.longest,video_watch.run,present_errors,sample);
}
static void observe_video(unsigned frame){
 if(sample!=1)return;
 int dark=wide_active?rg_frame_dark(wide_rgb,sizeof wide_rgb):rg_frame_dark(rgb,sizeof rgb);unsigned prev=video_watch.run;
 rg_video_observe(&video_watch,dark);
 if(dark&&!prev)fprintf(stderr,"VIDEO_DARK_BEGIN frame=%u\n",frame);
 if(!dark&&prev)fprintf(stderr,"VIDEO_DARK_END frame=%u duration=%u\n",frame,prev);
}
extern void rg_audio_host_pump(void);
/* 264 scanlines * 1024 estimated 16 MHz main CPU cycles. This matches
 * 811.008 PCM samples per full modeled video frame at 48 kHz. */
#define RG_FRAME_NS 16896000ull
static const char *capture;
static const char *capture_series;static unsigned capture_every;
static int load(const char *env,uint8_t *dst,size_t n){const char *p=getenv(env);if(!p)return 0;FILE *f=fopen(p,"rb");if(!f)return 0;size_t k=fread(dst,1,n,f);int c=fgetc(f);fclose(f);return k==n&&c==EOF;}
static unsigned envnum(const char *n,unsigned fallback){const char *p=getenv(n);if(!p)return fallback;char *e;unsigned long v=strtoul(p,&e,10);return *e||v>1000000?fallback:(unsigned)v;}
static int dump(const char *p){FILE *f=fopen(p,"wb");if(!f)return 0;size_t n=(size_t)current_width()*RG_H*3;int ok=fprintf(f,"P6\n%u %d\n255\n",current_width(),RG_H)>0&&fwrite(current_rgb(),1,n,f)==n;return fclose(f)==0&&ok;}
/* Only explicit F6 marks are exported, at most four per session. A video
 * state contains palette/tilemap/object registers, never ROM archives or
 * process memory. The image is the frame actually submitted to the host. */
#include "sprite_trace_host_v077.inc"
static void save_sprite_mark(const uint8_t *state,size_t size,unsigned frame){
 if(!mark_requested)return;
 mark_requested=0;
 if(!mark_prefix||mark_count>=4){fputs("LIVE_SPRITE_MARK unavailable/limit\n",stderr);return;}
 char image[4096],snapshot[4096];int a=snprintf(image,sizeof image,"%s_%06u.ppm",mark_prefix,frame),b=snprintf(snapshot,sizeof snapshot,"%s_%06u.rgv",mark_prefix,frame);
 if(a<0||b<0||(size_t)a>=sizeof image||(size_t)b>=sizeof snapshot){fputs("LIVE_SPRITE_MARK path too long\n",stderr);return;}
 FILE *f=fopen(snapshot,"wb");if(!f){fputs("LIVE_SPRITE_MARK state open failed\n",stderr);return;}
 size_t n=fwrite(state,1,size,f);int rc=fclose(f);if(n!=size||rc||!dump(image)){remove(snapshot);remove(image);fputs("LIVE_SPRITE_MARK write failed\n",stderr);return;}
 if(render_scale>1){char hdpath[4096];int k=snprintf(hdpath,sizeof hdpath,"%s_%06u_hd.ppm",mark_prefix,frame);if(k>0&&(size_t)k<sizeof hdpath){FILE *hf=fopen(hdpath,"wb");if(hf){fprintf(hf,"P6\n%u %u\n255\n",display_width(),display_height());fwrite(display_rgb(),1,(size_t)display_width()*display_height()*3,hf);fclose(hf);}}}trace_export(state,size,frame);crowd_export(frame);mark_count++;fprintf(stderr,"LIVE_SPRITE_MARK frame=%u wide=%u scene=%02x/%02x/%02x\n",frame,wide_active,scene_mode,scene_stage,scene_sub);
}
#if defined(_WIN32) || defined(RG_TEST_PREVIEW)
/* The board snapshot is immutable throughout rg_live_frame. Re-render it only
 * when the effective aspect/scale changes, without advancing CPU, audio or stats. */
static int pause_render_snapshot(const uint8_t *state,size_t size,unsigned frame,RGPreviewRaster want){
 if(!rg_render(state,size,terrain,sprites,text,rgb))return 0;
 unsigned long long old_frames=crowd_frames,old_total=crowd_total;
 crowd_count=0;wide_active=want.wide;
 if(wide_active){unsigned filled=0;
  if(scene_mode==2&&scene_stage==5&&wide_sprite_fix&&projected&&multipart&&scenery_margin&&trace_dma_frame==frame)crowd_build(state,frame,trace_bank);
  crowd_frames=old_frames;crowd_total=old_total;
  if(!rg_render_wide_trace_v077(state,size,terrain,sprites,text,wide_rgb,edge_enabled&&scene_mode==2&&(scene_stage==4||scene_stage==5),&filled,projected&&scenery_margin&&multipart&&scene_mode==2&&(scene_stage==5||scene_stage==0x0b),NULL,crowd_count?crowd_extra:NULL,rg_relocate_hud(scene_mode,scene_stage)))return 0;
 }
 render_scale=1;
 if(want.scale>1&&rg_render_hd_packed_v077(state,size,terrain,sprites,text,hd_rgb,wide_active&&edge_enabled&&scene_mode==2&&(scene_stage==4||scene_stage==5),wide_active&&projected&&scenery_margin&&multipart&&scene_mode==2&&(scene_stage==5||scene_stage==0x0b),wide_active&&crowd_count?crowd_extra:NULL,wide_active&&rg_relocate_hud(scene_mode,scene_stage),wide_active,want.scale,RG_HD_PACKED))render_scale=want.scale;
 fprintf(stderr,"LIVE_PAUSE_PREVIEW frame=%u wide=%u scale=%u requested=%u\n",frame,wide_active,render_scale,want.scale);
 return render_scale==want.scale;
}
#endif
#ifdef _WIN32
static RGMenu menu={.strength=70,.volume=100,.resolution=1};
#include "controls_v098.h"
#include "pixel_pack_v098.h"
extern void rg_audio_host_buffer(unsigned);
/* Single pair of driver hints for hybrid laptop GPUs; Vulkan still checks actual adapters. */
__declspec(dllexport) DWORD NvOptimusEnablement=1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;
extern void rg_audio_host_volume(unsigned);
extern void rg_audio_host_pause(int);
static void menu_settings_log(void){fprintf(stderr,"LIVE_LANGUAGE preference=%u\n",menu.language);fprintf(stderr,"LIVE_MENU_SETTINGS aspect=%u crt=%u strength=%u volume=%u resolution=%u crt_grid=%u\n",wide_mode,menu.crt,menu.strength,menu.volume,menu.resolution,menu.crt_grid);fprintf(stderr,"LIVE_PRESET_CUSTOM %u\n",menu.custom);fprintf(stderr,"LIVE_DISPLAY_OPTIONS vsync=%u mp_cap=%u\n",menu.vsync,menu.mp_cap);fflush(stderr);}
static UINT timer_resolution;static uint64_t qpc_frequency;
static HWND hwnd;static HDC back_dc;static HBITMAP back_bitmap;static HGDIOBJ back_original;static int back_w,back_h;static HMODULE xi;static DWORD (WINAPI *getpad)(DWORD,XINPUT_STATE *);static uint32_t pixels[RG_HD_MAX_PIXELS];
static HWND menu_overlay;
static uint64_t startup_hint_begin;
static unsigned startup_hint_logged,startup_hint_armed;
static RGMouseAction pending_mouse={-1,0};
static unsigned pending_page,pending_modal;
static unsigned rg_modal(void){return menu.confirm?2u:menu.service_confirm?1u:0u;}
static int overlay_kind;
#include "crt_vulkan_v087.h"
#include "multipass_policy_v087.h"
static unsigned pause_active,pause_repaint,pause_gpu_valid;
static unsigned pause_retry_count;static uint64_t pause_retry_due;
static uint64_t now_ns(void){LARGE_INTEGER a;QueryPerformanceCounter(&a);uint64_t v=(uint64_t)a.QuadPart;return (v/qpc_frequency)*1000000000ull+((v%qpc_frequency)*1000000000ull)/qpc_frequency;}
static HANDLE rg_wait_timer;
static void sleep_ms(void){Sleep(1);}
static void rg_wait_tail(uint64_t until){uint64_t t=now_ns();if(t>=until)return; if(!rg_wait_timer){typedef HANDLE (WINAPI *CreateTimerEx)(LPSECURITY_ATTRIBUTES,LPCWSTR,DWORD,DWORD);FARPROC raw=GetProcAddress(GetModuleHandleA("kernel32.dll"),"CreateWaitableTimerExW");CreateTimerEx create=NULL;memcpy(&create,&raw,sizeof create);if(create)rg_wait_timer=create(NULL,NULL,2u,TIMER_ALL_ACCESS);}if(rg_wait_timer){LARGE_INTEGER due;due.QuadPart=-(LONGLONG)((until-t+99)/100);if(SetWaitableTimer(rg_wait_timer,&due,0,NULL,NULL,FALSE)){WaitForSingleObject(rg_wait_timer,10);return;}}while(now_ns()<until)SwitchToThread();}
/* Prepare the complete client off-screen; never clear the visible client before presenting. */
static void release_backbuffer(void){
 if(back_dc){if(back_original)SelectObject(back_dc,back_original);if(back_bitmap)DeleteObject(back_bitmap);DeleteDC(back_dc);}
 back_dc=NULL;back_bitmap=NULL;back_original=NULL;back_w=back_h=0;
}
static int ensure_backbuffer(HDC dc,int w,int h){
 if(back_dc&&back_w==w&&back_h==h)return 1;
 HDC next=CreateCompatibleDC(dc);if(!next)return 0;
 HBITMAP bmp=CreateCompatibleBitmap(dc,w,h);if(!bmp){DeleteDC(next);return 0;}
 HGDIOBJ orig=SelectObject(next,bmp);if(!orig||orig==HGDI_ERROR){DeleteObject(bmp);DeleteDC(next);return 0;}
 release_backbuffer();back_dc=next;back_bitmap=bmp;back_original=orig;back_w=w;back_h=h;return 1;
}
static void present_error(const char *op){if(++present_errors==1)fprintf(stderr,"LIVE_PRESENT_ERROR operation=%s\n",op);}
/* All menu strings are UTF-8, independent of the Windows ANSI code page. */
static void rg_text_utf8(HDC dc,const char *text,RECT *rect,UINT flags){
 wchar_t wide[512];if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,wide,512)>0)DrawTextW(dc,wide,-1,rect,flags);
}
static unsigned menu_preset_current(void){
#ifdef RG_MULTIPASS
 if(menu.crt==RG_CRT_GUEST_HD&&(rg_mp_failed&(1u<<menu.crt)))return RG_PRESET_CUSTOM;
#endif
 return rg_graphics_preset_current(&menu,wide_mode,rg_fullscreen);
}
static const char *rg_vsync_value(unsigned lang){
#ifdef RG_VULKAN
 if(menu.vsync==2&&vsc&&rg_vk_swap_pref==2&&rg_vk_present_mode!=VK_PRESENT_MODE_IMMEDIATE_KHR)return rg_tr(lang,"Off indisponible","Off unavailable");
#endif
 return menu.vsync==1?rg_tr(lang,"Activée","On"):menu.vsync==2?rg_tr(lang,"Désactivée","Off"):"Auto";
}
static const char *rg_mp_cap_value(unsigned lang){
#ifdef RG_MULTIPASS
 if(menu.mp_cap&&vsc&&!rg_mp_can_blit)return rg_tr(lang,"Native (secours)","Native (fallback)");
#endif
 return menu.mp_cap==1?"1080p max":menu.mp_cap==2?"720p max":rg_tr(lang,"Native","Native");
}
static void menu_panel(HDC dc,int w,int h){
 if(!menu.open)return;
 RGMenuLayout layout=rg_menu_layout_page(w,h,menu.page);if(!layout.w)return;
 int pw=layout.w,ph=layout.h,x=layout.x,y=layout.y;RECT panel={x,y,x+pw,y+ph};
 HBRUSH bg=CreateSolidBrush(RGB(14,20,29)),accent=CreateSolidBrush(RGB(32,64,86));
 HBRUSH header=CreateSolidBrush(RGB(23,33,46)),rule=CreateSolidBrush(RGB(43,57,72)),green=CreateSolidBrush(RGB(111,235,144)),danger=CreateSolidBrush(RGB(112,46,52));
 if(bg){FillRect(dc,&panel,bg);DeleteObject(bg);}
 RECT header_rect={x,y,x+pw,layout.top-4};if(header)FillRect(dc,&header_rect,header);
 RECT edge={x,y,x+pw,y+3};if(green)FillRect(dc,&edge,green);if(rule)FrameRect(dc,&panel,rule);
 int font_size=layout.font;
 HFONT font=CreateFontA(-font_size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,"Segoe UI");HGDIOBJ old=font?SelectObject(dc,font):NULL;
 HFONT bold=CreateFontA(-font_size,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,"Segoe UI");
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(242,246,252));
 const char *title="RUN AND GUN  |  PAUSE";HGDIOBJ title_old=bold?SelectObject(dc,bold):NULL;TextOutA(dc,x+14,y+8,title,(int)strlen(title));if(title_old&&title_old!=HGDI_ERROR)SelectObject(dc,title_old);
 SetTextColor(dc,RGB(151,183,215));const char *credit="Recompiled by LoVeMaKeRz";TextOutA(dc,x+14,y+8+font_size+3,credit,(int)strlen(credit));
 unsigned langid=GetUserDefaultUILanguage(),lang=rg_language_effective(menu.language,langid);
 unsigned external=menu.crt>=12u;
 const char *backend=rg_shader_text(lang,menu.crt?crt_backend():"CRT OFF");RECT backend_rect={x+pw/2,y+8,x+pw-14,y+8+font_size+4};rg_text_utf8(dc,backend,&backend_rect,DT_RIGHT|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 int step=layout.step;
 const char *sections[]={rg_tr(lang,"MENU PRINCIPAL","MAIN MENU"),rg_tr(lang,"GRAPHISMES / AFFICHAGE","GRAPHICS / DISPLAY"),rg_tr(lang,"CONTRÔLES","CONTROLS"),rg_tr(lang,"CONFIGURATION CLAVIER","KEYBOARD BINDINGS"),rg_tr(lang,"CONFIGURATION MANETTE","GAMEPAD BINDINGS")};
 RECT section={x+14,y+8+2*(font_size+3),x+pw-14,layout.top-4};SetTextColor(dc,RGB(111,235,144));rg_text_utf8(dc,menu.confirm?rg_tr(lang,"QUITTER LE JEU ?","QUIT THE GAME?"):menu.service_confirm?rg_tr(lang,"OUVRIR LE BIOS ?","OPEN SERVICE MODE?"):sections[menu.page<5?menu.page:0],&section,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
 const char *aspects[]={"4:3",rg_tr(lang,"16:9 auto (terrain)","16:9 auto (court)"),rg_tr(lang,"16:9 forcé","16:9 forced")};
 char strength[24],volume[24],res[32];snprintf(res,sizeof res,"x%u%s",menu.resolution,menu.resolution>1?" (HD)":" (native)");snprintf(strength,sizeof strength,"%u %%",menu.strength);snprintf(volume,sizeof volume,"%u %%",menu.volume);
 const char *values[]={rg_graphics_preset_name(menu_preset_current()),"",aspects[wide_mode<=2?wide_mode:1],res,rg_shader_text(lang,crt_profile_name(menu.crt)),external?"Preset (100 %)":strength,external? (menu.crt==14u?rg_tr(lang,"Preset (HD)","Preset (HD)"):rg_tr(lang,"Preset (source native)","Preset (native source)")):menu.crt_grid?rg_tr(lang,"Raster interne","Internal raster"):rg_tr(lang,"Native (224 lignes)","Native (224 lines)"),rg_fullscreen?rg_tr(lang,"Plein écran","Fullscreen"):rg_tr(lang,"Fenêtre","Windowed"),volume,service_ready?rg_tr(lang,"Ouvrir (TEST)","Open (TEST)"):rg_tr(lang,"Attendre le titre","Wait for title"),rg_language_name(menu.language,langid),"",""};
 unsigned count;const unsigned *rows=rg_page_rows(menu.page,&count);for(unsigned line_idx=0;line_idx<count;line_idx++){unsigned i=rows[line_idx];int yy=rg_menu_row_y(layout,line_idx);RECT line={x+8,yy,x+pw-8,yy+step-1};
 if(rg_menu_group_start(menu.page,line_idx)&&rule){RECT sep={x+12,yy-layout.gap/2-1,x+pw-12,yy-layout.gap/2};FillRect(dc,&sep,rule);}
 if(i==menu.row&&accent&&!rg_modal()){FillRect(dc,&line,accent);RECT bar={line.left,line.top,line.left+3,line.bottom};if(green)FillRect(dc,&bar,green);}
 else if(rule){RECT sep={x+16,yy+step-1,x+pw-16,yy+step};FillRect(dc,&sep,rule);}HGDIOBJ normal=NULL;if(i==RG_MENU_PRESET&&bold)normal=SelectObject(dc,bold);SetTextColor(dc,i==RG_MENU_PRESET?RGB(111,235,144):i==RG_MENU_QUIT?RGB(255,172,171):RGB(238,243,250));
  int adjustable=rg_menu_adjustable(i);RECT left={x+15,yy,x+pw/2,yy+step},right={x+pw/2+(adjustable?layout.arrow:0),yy,x+pw-15-(adjustable?layout.arrow:0),yy+step};rg_text_utf8(dc,rg_menu_label(lang,i),&left,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);rg_text_utf8(dc,(i==RG_MENU_GRAPHICS||i==RG_MENU_CONTROLS||i==RG_MENU_KEYBOARD||i==RG_MENU_PADMAP)?"›":i==RG_MENU_BACK?"‹":i==RG_MENU_VSYNC?rg_vsync_value(lang):i==RG_MENU_MP_CAP?rg_mp_cap_value(lang):i<sizeof values/sizeof *values?values[i]:rg_controls_value(i,lang),&right,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);if(adjustable){RECT minus={x+pw/2,yy,x+pw/2+layout.arrow,yy+step},plus={x+pw-15-layout.arrow,yy,x+pw-8,yy+step};rg_text_utf8(dc,"‹",&minus,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);rg_text_utf8(dc,"›",&plus,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);}if(normal&&normal!=HGDI_ERROR)SelectObject(dc,normal);}
 SetTextColor(dc,RGB(162,185,208));const char *hint=menu.service_confirm?rg_tr(lang,"Ouvrir TEST ? Le match peut être interrompu. A = oui, B = non","Open TEST? This may interrupt the match. A = yes, B = no"):menu.confirm?rg_tr(lang,"Gauche : Quitter ; Droite : Annuler ; A / Entrée : valider","Left: Quit; Right: Cancel; A / Enter: confirm"):external&&(menu.row==RG_MENU_CRT||menu.row==RG_MENU_GRID||menu.row==RG_MENU_STRENGTH)?rg_tr(lang,"Slang : source native automatique, sauf Guest HD.","Slang: automatic native source, except Guest HD."):menu.row==RG_MENU_VSYNC?rg_tr(lang,"Vulkan : Auto / synchronisée / immédiate si disponible.","Vulkan: Auto / synchronized / immediate if available."):menu.row==RG_MENU_MP_CAP?rg_tr(lang,"Limite de sortie Slang ; le masque CRT peut changer.","Slang output cap; CRT mask appearance may change."):menu.row==RG_MENU_PRESET?((menu.shader_mask&(1u<<RG_CRT_GUEST_HD))?rg_tr(lang,"Gauche / Droite : choisir un profil graphique.","Left / Right: select graphics preset."):rg_tr(lang,"HD indisponible : vérifier les shaders installés","HD unavailable: check installed shaders")):menu.row==RG_MENU_CRT?rg_tr(lang,"Gauche / Droite : changer de shader.","Left / Right: change shader."):menu.row==RG_MENU_RESOLUTION?rg_tr(lang,"Aperçu immédiat sur le terrain ; comparer sans CRT.","Live preview on court; compare without CRT."):menu.row==RG_MENU_GRID?rg_tr(lang,"Native : CRT visible à toutes les résolutions.","Native: CRT visible at all resolutions."):menu.row==RG_MENU_SERVICE?(service_ready?rg_tr(lang,"Menu original Konami ; F2 = bouton TEST.","Original Konami menu; F2 = TEST button."):rg_tr(lang,"TEST verrouillé pendant le démarrage.","TEST locked during startup.")):menu.row==RG_MENU_LANGUAGE?rg_tr(lang,"Auto : langue de Windows. Français ou anglais au choix.","Auto: Windows display language. French or English."):rg_tr(lang,"Souris / Flèches / Croix | A / Entrée : OK | B / Échap : retour","Mouse / Arrows / D-pad | A / Enter: OK | B / Esc: back");
 RECT bottom={x+12,layout.footer,x+pw-12,y+ph-5};
 RECT footer_bg={x+1,layout.footer-6,x+pw-1,y+ph-1};if(header)FillRect(dc,&footer_bg,header);if(rule){RECT sep={x+12,layout.footer-6,x+pw-12,layout.footer-5};FillRect(dc,&sep,rule);}
 if(menu.confirm||menu.service_confirm){
  RECT yes=bottom,no=bottom;yes.right=x+pw/2;no.left=yes.right;
  yes.right-=4;no.left+=4;
 if(menu.confirm){if(danger)FillRect(dc,&yes,danger);if(accent)FillRect(dc,&no,accent);if(green)FrameRect(dc,menu.confirm==2?&yes:&no,green);}
 else if(accent){FillRect(dc,&yes,accent);FillRect(dc,&no,accent);}
  SetTextColor(dc,RGB(242,246,252));rg_text_utf8(dc,menu.service_confirm?rg_tr(lang,"Ouvrir TEST ? Oui (A)","Open TEST? Yes (A)"):rg_tr(lang,"Quitter (← puis A)","Quit (← then A)"),&yes,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
  rg_text_utf8(dc,rg_tr(lang,"Annuler (B / Échap)","Cancel (B / Esc)"),&no,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
 }else rg_text_utf8(dc,hint,&bottom,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 if(header)DeleteObject(header);if(rule)DeleteObject(rule);if(green)DeleteObject(green);if(danger)DeleteObject(danger);if(accent)DeleteObject(accent);if(bold)DeleteObject(bold);if(font){if(old&&old!=HGDI_ERROR)SelectObject(dc,old);DeleteObject(font);}
}
/* Both overlays are painted in client coordinates. The startup notice is separate from the CRT raster. */
static int startup_visible(void){return startup_hint_armed&&!menu.open&&(!startup_hint_begin||rg_startup_hint_visible(startup_hint_begin,now_ns(),menu.open));}
static RECT overlay_rect(int w,int h,int kind){
 if(kind==1){RGMenuLayout l=rg_menu_layout_page(w,h,menu.page);return (RECT){l.x,l.y,l.x+l.w,l.y+l.h};}
 int pw=w>740?700:w-20,ph=h>220?110:h/2;if(pw<160||ph<48)return (RECT){0,0,0,0};
 return (RECT){(w-pw)/2,(h-ph)/2,(w-pw)/2+pw,(h-ph)/2+ph};
}
static void startup_panel(HDC dc,int w,int h){
 RECT r=overlay_rect(w,h,2);if(r.right<=r.left)return;
 HBRUSH bg=CreateSolidBrush(RGB(16,23,34));if(bg){FillRect(dc,&r,bg);DeleteObject(bg);}
 HBRUSH border=CreateSolidBrush(RGB(111,235,144));if(border){FrameRect(dc,&r,border);DeleteObject(border);}
 int size=(r.bottom-r.top)/5;if(size>22)size=22;if(size<10)size=10;
 HFONT f=CreateFontA(-size,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,"Segoe UI");HGDIOBJ old=f?SelectObject(dc,f):NULL;
 unsigned lang=rg_language_effective(menu.language,GetUserDefaultUILanguage());SetBkMode(dc,TRANSPARENT);
 RECT top={r.left+8,r.top+3,r.right-8,(r.top+r.bottom)/2},bottom={r.left+8,top.bottom,r.right-8,r.bottom-4};
 SetTextColor(dc,RGB(111,235,144));rg_text_utf8(dc,rg_startup_title(lang),&top,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 SetTextColor(dc,RGB(242,246,252));rg_text_utf8(dc,rg_startup_help(lang),&bottom,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 if(f){if(old&&old!=HGDI_ERROR)SelectObject(dc,old);DeleteObject(f);}
}
/* Only change the cursor inside this window's client area, never the global display counter. */
static void rg_apply_cursor(void){SetCursor(menu.open?LoadCursor(NULL,IDC_ARROW):NULL);}
static void rg_refresh_cursor(void){POINT p;RECT r;if(!hwnd||!GetCursorPos(&p))return;HWND under=WindowFromPoint(p);if(!under||(under!=hwnd&&!IsChild(hwnd,under)))return;if(ScreenToClient(hwnd,&p)&&GetClientRect(hwnd,&r)&&PtInRect(&r,p))rg_apply_cursor();}
static RGMousePosition rg_hover_position;
static void rg_anchor_cursor(void){POINT q;if(GetCursorPos(&q))rg_mouse_anchor(&rg_hover_position,q.x,q.y);else rg_hover_position.valid=0;}
static void rg_ui_mouse_event(HWND window,UINT msg,LPARAM lp){
 if(!menu.open)return;
 POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};if(window!=hwnd)MapWindowPoints(window,hwnd,&p,1);
 RECT r;GetClientRect(hwnd,&r);RGMenuLayout layout=rg_menu_layout_page(r.right,r.bottom,menu.page);
 if(msg==WM_MOUSEMOVE){POINT q;if(GetCursorPos(&q)&&rg_mouse_motion(&rg_hover_position,q.x,q.y)&&!menu.confirm&&!menu.service_confirm){ScreenToClient(hwnd,&q);int row=rg_menu_row_at(layout,q.x,q.y);if(row>=0)menu.row=(unsigned)row;}return;}
 if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN){SetFocus(hwnd);pending_page=menu.page;pending_modal=rg_modal();pending_mouse=rg_mouse_hit(layout,p.x,p.y,pending_modal,msg==WM_RBUTTONDOWN);}
}
static LRESULT CALLBACK overlay_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_SETCURSOR&&LOWORD(lp)==HTCLIENT){rg_apply_cursor();return TRUE;}
 if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_MOUSEACTIVATE)return MA_ACTIVATE;
 if(msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN){rg_ui_mouse_event(window,msg,lp);return 0;}
 if(msg==WM_PAINT){
  PAINTSTRUCT ps;HDC dc=BeginPaint(window,&ps);
  if(dc){RECT parent,own;GetClientRect(GetParent(window),&parent);GetClientRect(window,&own);
   int w=own.right,h=own.bottom,dx=(parent.right-w)/2,dy=(parent.bottom-h)/2;
   HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=mem&&w>0&&h>0?CreateCompatibleBitmap(dc,w,h):NULL;
   HGDIOBJ old=bitmap?SelectObject(mem,bitmap):NULL;
   if(old&&old!=HGDI_ERROR){SetViewportOrgEx(mem,-dx,-dy,NULL);if(overlay_kind==1)menu_panel(mem,parent.right,parent.bottom);else startup_panel(mem,parent.right,parent.bottom);SetViewportOrgEx(mem,0,0,NULL);BitBlt(dc,0,0,w,h,mem,0,0,SRCCOPY);SelectObject(mem,old);}
   else{SetViewportOrgEx(dc,-dx,-dy,NULL);if(overlay_kind==1)menu_panel(dc,parent.right,parent.bottom);else startup_panel(dc,parent.right,parent.bottom);}
   if(bitmap)DeleteObject(bitmap);if(mem)DeleteDC(mem);
  }EndPaint(window,&ps);return 0;
 }
 return DefWindowProcA(window,msg,wp,lp);
}
static void hide_menu_overlay(void){if(menu_overlay&&IsWindowVisible(menu_overlay))ShowWindow(menu_overlay,SW_HIDE);overlay_kind=0;}
static int show_menu_overlay(HWND parent,int w,int h){
 int kind=menu.open?1:startup_visible()?2:0;
 if(!kind){hide_menu_overlay();return 1;}
 RECT r=overlay_rect(w,h,kind);int pw=r.right-r.left,ph=r.bottom-r.top;if(pw<=0||ph<=0)return 0;
 if(!menu_overlay){WNDCLASSA wc={0};wc.lpfnWndProc=overlay_proc;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="RunGunMenuOverlay096";wc.hCursor=LoadCursor(NULL,IDC_ARROW);if(!RegisterClassA(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 0;menu_overlay=CreateWindowExA(WS_EX_NOPARENTNOTIFY,wc.lpszClassName,"",WS_CHILD|WS_CLIPSIBLINGS,0,0,pw,ph,parent,NULL,wc.hInstance,NULL);if(!menu_overlay)return 0;}
 RECT old={0};GetWindowRect(menu_overlay,&old);MapWindowPoints(HWND_DESKTOP,parent,(POINT*)&old,2);
 int changed=overlay_kind!=kind||!IsWindowVisible(menu_overlay)||old.left!=r.left||old.top!=r.top||old.right-old.left!=pw||old.bottom-old.top!=ph;
 overlay_kind=kind;
 if(changed||GetWindow(parent,GW_CHILD)!=menu_overlay){if(!SetWindowPos(menu_overlay,HWND_TOP,r.left,r.top,pw,ph,SWP_NOACTIVATE|SWP_SHOWWINDOW))return 0;}
 if(changed||kind==1){InvalidateRect(menu_overlay,NULL,FALSE);UpdateWindow(menu_overlay);}return 1;
}
static void paint(HWND hWnd,HDC dc){
 RECT r;if(!GetClientRect(hWnd,&r))return;int w=r.right-r.left,h=r.bottom-r.top;if(w<=0||h<=0)return;
 RGDisplayRect rect=wide_active?rg_display_rect_wide(w,h):rg_display_rect(w,h);int dw=rect.w,dh=rect.h;if(dw<=0||dh<=0)return;
 /* During pause the GPU image is immutable until a graphics setting changes. */
 unsigned source_scale=render_scale;
#ifdef RG_MULTIPASS
 if(menu.crt>=12u)source_scale=rg_mp_source_scale(menu.crt,render_scale);
#endif
#ifdef RG_VULKAN
 if(pause_active&&menu.open&&pause_gpu_valid&&crt_hwnd&&IsWindowVisible(crt_hwnd)){
  if(show_menu_overlay(hWnd,w,h))return;
 }
#endif
 pause_gpu_valid=0;
 int wanted=hwnd&&hWnd==hwnd&&((menu.crt&&(menu.strength||menu.crt>=12u))||menu.vsync!=0);
 int presented=wanted&&crt_present(hWnd,w,h,rect,source_scale>1?display_rgb():current_rgb(),current_width()*source_scale,(wide_active?RG_WIDE_W:RG_VISIBLE_W)*source_scale,RG_H*source_scale,menu.crt,menu.strength,source_scale,menu.crt_grid,source_scale>1?hd_packed:NULL);
#ifdef RG_VULKAN
 /* A temporary swapchain timeout/out-of-date result must not alternate the
  * visible GPU child with a software frame. Keep the last image briefly. */
 if(pause_active&&menu.open&&wanted&&crt_ok&&!IsIconic(hWnd)&&crt_hwnd&&IsWindowVisible(crt_hwnd)&&(!presented||!vsc)&&pause_retry_count<8){
  pause_retry_count++;pause_retry_due=now_ns()+20000000ull;
  if(show_menu_overlay(hWnd,w,h))return;
 }
 if(pause_active&&!vsc)presented=0;
#endif
 pause_retry_due=0;
 if(presented){if(show_menu_overlay(hWnd,w,h)){if(pause_active&&menu.open)pause_gpu_valid=1;return;}}
 crt_hide();hide_menu_overlay();
 if(!ensure_backbuffer(dc,w,h)){present_error("backbuffer");return;}
 unsigned bw=display_width(),bh=display_height(),vw=visible_width();
 /* Convert only if GDI is needed; Vulkan already uploads its own pixels. */
 const uint8_t *src=display_rgb();if(render_scale==1)rg_pack_pixels(pixels,src,(size_t)bw*bh,0);const uint32_t *image_pixels=render_scale>1?hd_packed:pixels;
 /* Never resize a pre-rendered CRT mask: original image is the safe fallback. */
 BITMAPINFO bi;memset(&bi,0,sizeof bi);bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=(LONG)bw;bi.bmiHeader.biHeight=-(LONG)bh;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 if((dw!=w||dh!=h)&&!PatBlt(back_dc,0,0,w,h,BLACKNESS)){present_error("letterbox");return;}
 SetStretchBltMode(back_dc,COLORONCOLOR);
 int lines=StretchDIBits(back_dc,rect.x,rect.y,dw,dh,0,0,(int)vw,(int)bh,image_pixels,&bi,DIB_RGB_COLORS,SRCCOPY);
 if(lines==0||lines==(int)GDI_ERROR){present_error("stretch");return;}
 if(menu.open)menu_panel(back_dc,w,h);else if(startup_visible())startup_panel(back_dc,w,h);
 if(!BitBlt(dc,0,0,w,h,back_dc,0,0,SRCCOPY))present_error("present");
}
static unsigned rg_host_teardown;
static LRESULT CALLBACK wndproc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){rg_apply_cursor();return TRUE;}break;case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:if(m==WM_LBUTTONDOWN)SetFocus(h);rg_ui_mouse_event(h,m,l);return 0;case WM_SYSKEYDOWN:if(w==VK_RETURN&&(l&(1L<<29))){rg_alt_enter_consumed=1;if(!(l&(1L<<30))&&rg_toggle_fullscreen(h)){menu.custom=1;menu_settings_log();}return 0;}break;case WM_KEYDOWN:if(w==VK_F6){if(!(l&(1L<<30)))mark_requested=1;return 0;}if(w==VK_F4||w==VK_F5){if(!(l&(1L<<30))){unsigned before=wide_mode;if(w==VK_F4)wide_key_toggle();else wide_key_auto();if(before!=wide_mode)menu.custom=1;menu_settings_log();}return 0;}break;case WM_CLOSE:fprintf(stderr,"LIVE_QUIT_REQUEST source=window frame=%u\n",sprite_frame);if(!menu.open)rg_anchor_cursor();menu.open=1;menu.confirm=1;menu.service_confirm=0;rg_controls.capture=0;pending_mouse=(RGMouseAction){-1,0};pause_repaint=1;rg_refresh_cursor();return 0;case WM_DESTROY:fputs(rg_host_teardown?"LIVE_WINDOW_CLEANUP\n":"LIVE_QUIT_SOURCE window_destroy\n",stderr);quit=1;PostQuitMessage(0);return 0;case WM_ERASEBKGND:return 1;case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);if(pause_active)pause_repaint=1;else if(dc)paint(h,dc);EndPaint(h,&ps);return 0;}default:break;}return DefWindowProcA(h,m,w,l);}
static void host_close(void){
#ifdef RG_MULTIPASS
 rg_mp_report();
#endif
 if(rg_wait_timer)CloseHandle(rg_wait_timer);rg_sdl_close();crt_close();if(hwnd){rg_host_teardown=1;DestroyWindow(hwnd);hwnd=NULL;}release_backbuffer();if(xi)FreeLibrary(xi);if(timer_resolution)timeEndPeriod(1);}
static unsigned allow_unfocused_pad;
static void input_report(void);
static int host_open(void){SetProcessDPIAware();rg_controls_load();fprintf(stderr,"LIVE_CPU_PIXEL_PATH %s\n",rg_pack_tier_name(rg_pack_cpu_tier()));rg_audio_host_buffer(rg_controls.audio);menu.resolution=resolution;menu.vsync=rg_menu_clamp(envnum("RUNGUN_VSYNC",0),2,0);menu.mp_cap=rg_menu_clamp(envnum("RUNGUN_MP_CAP",0),2,0);menu.custom=envnum("RUNGUN_PRESET_CUSTOM",0)==1;menu.language=rg_menu_clamp(envnum("RUNGUN_LANGUAGE",0),2,0);menu.crt_grid=rg_menu_clamp(envnum("RUNGUN_CRT_GRID",0),1,0);menu.crt=rg_menu_clamp(envnum("RUNGUN_CRT",RG_CRT_PVM),RG_CRT_COUNT-1,RG_CRT_PVM);
#ifdef RG_MULTIPASS
 menu.shader_mask=envnum("RUNGUN_MP_MASK",0)&0x1f000u;
#endif
 if(menu.crt>=12u&&!(menu.shader_mask&(1u<<menu.crt)))menu.crt=RG_CRT_PVM;menu.strength=rg_menu_clamp(envnum("RUNGUN_CRT_STRENGTH",70),100,70);menu.volume=rg_menu_clamp(envnum("RUNGUN_VOLUME",100),100,100);rg_audio_host_volume(menu.volume);menu_settings_log();WNDCLASSA wc={0};wc.lpfnWndProc=wndproc;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="RunGunRecompV098";wc.hCursor=LoadCursor(NULL,IDC_ARROW);if(!RegisterClassA(&wc))return 0;RECT r={0,0,RG_WINDOW_W,RG_WINDOW_H};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);hwnd=CreateWindowA(wc.lpszClassName,"Run and Gun Recomp V0.0.104 - Recompiled by LoVeMaKeRz",WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,NULL,NULL,wc.hInstance,NULL);if(!hwnd)return 0;SetForegroundWindow(hwnd);SetFocus(hwnd);rg_refresh_cursor();rg_sdl_init();if(envnum("RUNGUN_FULLSCREEN",1)==1)rg_toggle_fullscreen(hwnd);else fputs("LIVE_DISPLAY_MODE fullscreen=0\n",stderr);xi=LoadLibraryA("xinput1_4.dll");if(!xi)xi=LoadLibraryA("xinput9_1_0.dll");if(xi){FARPROC fn=GetProcAddress(xi,"XInputGetState");memcpy(&getpad,&fn,sizeof getpad);}allow_unfocused_pad=envnum("RUNGUN_PAD_FULLSCREEN_UNFOCUSED",0)!=0;fprintf(stderr,"LIVE_PAD_API available=%u fullscreen_unfocused=%u\n",getpad!=NULL,allow_unfocused_pad);atexit(input_report);timer_resolution=timeBeginPeriod(1)==TIMERR_NOERROR;fprintf(stderr,"LIVE_TIMER 1ms=%u\n",timer_resolution);atexit(host_close);return 1;}
static RGPad pad={RG_PAD_NONE,0};
static unsigned last_pad=99,last_focus=99,last_allowed=99,last_pad_packet=0;
static unsigned pad_packets=0,pad_failures=0,pad_switches=0,focus_losses=0;

static int probe_pad(void *context,unsigned slot){
 XINPUT_STATE *state=(XINPUT_STATE*)context;memset(state,0,sizeof *state);
 DWORD result=getpad(slot,state);if(result!=ERROR_SUCCESS){pad_failures++;return 0;}return 1;
}
static void input_report(void){fprintf(stderr,"LIVE_PAD_RESULT slot=%u packets=%u failures=%u switches=%u focus_losses=%u\n",pad.slot,pad_packets,pad_failures,pad_switches,focus_losses);}
static int down(int k){return !!(GetAsyncKeyState(k)&0x8000);}
static void menu_action(unsigned action){
 if(action==8||action==9){rg_controls_action(menu.page,menu.row,action==9?-1:1);rg_audio_host_buffer(rg_controls.audio);pause_repaint=1;}
 if(action==6){if(service_ready)service_pulse();else{menu.open=1;menu.row=RG_MENU_SERVICE;}}
 if(action==2&&rg_toggle_fullscreen(hwnd))menu.custom=1;
 if(action==3){fputs("LIVE_MENU_RESET\n",stderr);if(!rg_fullscreen)rg_toggle_fullscreen(hwnd);}
 if(action==7){fputs("LIVE_GRAPHICS_PRESET_APPLIED\n",stderr);if(!rg_fullscreen&&!rg_toggle_fullscreen(hwnd))menu.custom=1;}
 if((action>=1&&action<=3)||action==7){resolution=menu.resolution;rg_audio_host_volume(menu.volume);menu_settings_log();fprintf(stderr,"LIVE_WIDE mode=%u (%s)\n",wide_mode,rg_wide_mode_name(wide_mode));}
 if(action==4&&menu.quit){fprintf(stderr,"LIVE_QUIT_SOURCE confirmed_menu frame=%u\n",sprite_frame);quit=1;}
}
static void host_poll(void){
 MSG m;while(PeekMessageA(&m,NULL,0,0,PM_REMOVE)){if(m.message==WM_QUIT){fputs("LIVE_QUIT_SOURCE wm_quit\n",stderr);quit=1;}TranslateMessage(&m);DispatchMessageA(&m);}
 keys=coin=0;
 HWND foreground=GetForegroundWindow();unsigned focused=foreground==hwnd||(foreground&&GetAncestor(foreground,GA_ROOT)==hwnd);
 unsigned allowed=rg_pad_allowed(focused,IsWindowVisible(hwnd),IsIconic(hwnd),rg_fullscreen,allow_unfocused_pad);
 if(focused!=last_focus||allowed!=last_allowed){if(last_focus==1&&!focused)focus_losses++;fprintf(stderr,"LIVE_INPUT_FOCUS frame=%u focused=%u pad_allowed=%u fullscreen=%d\n",sprite_frame,focused,allowed,rg_fullscreen);last_focus=focused;last_allowed=allowed;}
 unsigned mb=0;static unsigned f2_prev;unsigned f2=focused&&down(VK_F2);if(f2&&!f2_prev&&!menu.open)service_pulse();f2_prev=f2;
 if(focused){mb=(down(VK_ESCAPE)?RG_M_TOGGLE:0)|(down(VK_UP)?RG_M_UP:0)|(down(VK_DOWN)?RG_M_DOWN:0)|(down(VK_LEFT)?RG_M_LEFT:0)|(down(VK_RIGHT)?RG_M_RIGHT:0)|(down(VK_RETURN)&&!down(VK_MENU)?RG_M_OK:0);if(rg_controls.device<=1){keys=rg_keyboard_game();coin=rg_key_pressed(rg_controls.key[8]);}}
 unsigned sdl_buttons=0;int sdl_active=rg_sdl_poll(&sdl_buttons);if(allowed&&sdl_active&&rg_controls.device!=1){rg_gamepad_apply(sdl_buttons,&mb,&keys,&coin);}
 if(getpad&&!sdl_active&&(rg_controls.device!=1||(menu.open&&menu.page==4))){XINPUT_STATE state;unsigned selected=rg_pad_poll(&pad,now_ns(),probe_pad,&state);
  if(selected!=last_pad){fprintf(stderr,"LIVE_PAD_SLOT frame=%u slot=%u previous=%u\n",sprite_frame,selected,last_pad);last_pad=selected;pad_switches++;last_pad_packet=0;}
  if(selected<RG_PAD_NONE){if(state.dwPacketNumber!=last_pad_packet){pad_packets++;last_pad_packet=state.dwPacketNumber;}
   if(allowed&&rg_controls.device<3){WORD b=state.Gamepad.wButtons;unsigned buttons=rg_xinput_buttons(b,state.Gamepad.sThumbLX,state.Gamepad.sThumbLY);sdl_buttons=buttons;rg_gamepad_apply(buttons,&mb,&keys,&coin);}

  }
 }
 #ifdef RG_MULTIPASS
 menu.shader_mask&=~rg_mp_failed;
#endif
 unsigned was_open=menu.open;unsigned previous_modal=rg_modal(), input_edge=mb&~menu.prev;
 if(menu.open&&rg_capture_binding(focused,sdl_buttons)){menu.prev=mb;}else menu_action(rg_menu_input(&menu,mb,&wide_mode,rg_fullscreen));
 if(!was_open&&menu.open){rg_anchor_cursor();fprintf(stderr,"LIVE_MENU_OPEN page=%u row=%u\n",menu.page,menu.row);}
 RGMouseAction click=pending_mouse;pending_mouse=(RGMouseAction){-1,0};
 if(focused&&menu.open&&rg_controls.capture&&click.button==RG_M_BACK){rg_controls.capture=0;rg_controls.revision++;click.button=0;}
 if(!previous_modal&&menu.confirm)fprintf(stderr,"LIVE_QUIT_REQUEST source=menu_input frame=%u menu_buttons=0x%x pad_buttons=0x%x\n",sprite_frame,mb,sdl_buttons);
 if(focused&&menu.open&&!quit&&click.button&&!rg_controls.capture&&pending_page==menu.page&&pending_modal==rg_modal()&&!input_edge){
  unsigned was=rg_modal();menu_action(rg_mouse_apply(&menu,click,&wide_mode,rg_fullscreen));if(!was&&menu.confirm)fprintf(stderr,"LIVE_QUIT_REQUEST source=mouse frame=%u\n",sprite_frame);
 }
 if(menu.open||menu.block){if(!menu.open&&!mb&&!keys&&!coin)menu.block=0;keys=coin=0;}
 if(was_open!=menu.open)rg_refresh_cursor();
}
static void host_draw(void){static unsigned last_title=256;startup_hint_armed=1;
 if(startup_hint_begin&&!startup_hint_logged&&now_ns()-startup_hint_begin>=RG_STARTUP_HINT_NS){startup_hint_logged=1;fputs("LIVE_STARTUP_HINT end\n",stderr);}
 HDC dc=GetDC(hwnd);if(dc){paint(hwnd,dc);ReleaseDC(hwnd,dc);if(!startup_hint_begin){startup_hint_begin=now_ns();fputs("LIVE_STARTUP_HINT begin duration_ms=5000\n",stderr);}}
 if(last_title!=wide_active){SetWindowTextA(hwnd,wide_active?"Run and Gun Recomp V0.0.104 - 16:9 - Recompiled by LoVeMaKeRz":"Run and Gun Recomp V0.0.104 - 4:3 - Recompiled by LoVeMaKeRz");last_title=wide_active;}}
/* No emulated CPU, video or PCM advancement while this loop is active. */
static int host_pause_if_needed(const uint8_t *state,size_t size,unsigned frame){
 if(!menu.open)return 0;
 rg_anchor_cursor();
 uint64_t start=now_ns();rg_audio_host_pause(1);fputs("LIVE_MENU_PAUSE 1\n",stderr);
 pause_active=1;pause_repaint=1;pause_gpu_valid=0;pause_retry_count=0;pause_retry_due=0;
 RGPreviewRaster raster={0,0};RGPreviewGraphics graphics={0};RGPreviewPanel panel={0};unsigned first=1;
 while(menu.open&&!quit){
  RECT client={0};GetClientRect(hwnd,&client);
  RGPreviewRaster want=rg_preview_raster(wide_mode,resolution,scene_mode,scene_stage,scene_sub);
  unsigned raster_changed=first||!rg_preview_raster_equal(raster,want);
  if(raster_changed){if(!pause_render_snapshot(state,size,frame,want))fputs("LIVE_PAUSE_PREVIEW render incomplete\n",stderr);raster=want;}
  RGPreviewGraphics g={wide_active,render_scale,menu.crt,menu.strength,menu.crt_grid,(unsigned)client.right,(unsigned)client.bottom,menu.vsync,menu.mp_cap};
  RGPreviewPanel p={menu.row,menu.confirm,menu.service_confirm,menu.language,menu.volume,menu.custom,menu.shader_mask,wide_mode,menu.resolution,rg_fullscreen,menu.page,rg_controls.revision};
  unsigned graphics_changed=first||raster_changed||!rg_preview_graphics_equal(graphics,g);
  unsigned panel_changed=first||!rg_preview_panel_equal(panel,p);
  if(graphics_changed){pause_gpu_valid=0;pause_retry_count=0;pause_retry_due=0;}
  unsigned retry_ready=pause_retry_due&&now_ns()>=pause_retry_due;
  if(graphics_changed||panel_changed||pause_repaint||retry_ready){
   pause_repaint=0;
   if(pause_retry_due&&!retry_ready&&!graphics_changed){if(panel_changed)show_menu_overlay(hwnd,client.right,client.bottom);}
   else host_draw();
  }
  graphics=g;panel=p;first=0;
  Sleep(4);host_poll();
 }
 rg_controls.capture=0;SetFocus(hwnd);pause_active=0;pause_gpu_valid=0;pause_repaint=0;pause_retry_due=0;hide_menu_overlay();rg_refresh_cursor();
 if(!quit)rg_audio_host_pause(0);
 uint64_t elapsed=now_ns()-start;perf_start+=elapsed;perf_previous+=elapsed;deadline=0;
 fprintf(stderr,"LIVE_MENU_PAUSE 0 elapsed_ms=%.2f\n",elapsed/1e6);return 1;
}

#else
static Display *display;static Window window;static GC gc;static XImage *image;static Atom wm_delete;
static uint64_t now_ns(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;}
static void sleep_ms(void){struct timespec t={0,1000000};nanosleep(&t,NULL);}
static void rg_wait_tail(uint64_t until){while(now_ns()<until){}}
static void host_close(void){if(image)XDestroyImage(image);if(display){XFreeGC(display,gc);XDestroyWindow(display,window);XCloseDisplay(display);}}
static int host_open(void){display=XOpenDisplay(NULL);if(!display)return 0;int s=DefaultScreen(display);window=XCreateSimpleWindow(display,RootWindow(display,s),0,0,RG_WINDOW_W,RG_WINDOW_H,0,0,0);XStoreName(display,window,"Run and Gun Recomp V0.0.104 - experimental / audio");XSelectInput(display,window,ExposureMask|KeyPressMask|StructureNotifyMask);wm_delete=XInternAtom(display,"WM_DELETE_WINDOW",False);XSetWMProtocols(display,window,&wm_delete,1);gc=XCreateGC(display,window,0,NULL);image=XCreateImage(display,DefaultVisual(display,s),DefaultDepth(display,s),ZPixmap,0,NULL,RG_WINDOW_W,RG_WINDOW_H,32,0);if(!image)return 0;image->data=calloc((size_t)image->bytes_per_line,image->height);if(!image->data)return 0;XSizeHints hint={0};hint.flags=PMinSize|PMaxSize;hint.min_width=hint.max_width=RG_WINDOW_W;hint.min_height=hint.max_height=RG_WINDOW_H;XSetWMNormalHints(display,window,&hint);XMapWindow(display,window);XFlush(display);atexit(host_close);return 1;}
static int keymap(const char *map,KeySym key){KeyCode c=XKeysymToKeycode(display,key);return c&&((unsigned char)map[c>>3]&(1u<<(c&7)));}
static void host_poll(void){while(XPending(display)){XEvent e;XNextEvent(display,&e);if(e.type==ClientMessage&&(Atom)e.xclient.data.l[0]==wm_delete)quit=1;}char map[32];Window f;int rev;XGetInputFocus(display,&f,&rev);keys=coin=0;if(f!=window)return;XQueryKeymap(display,map);static int f4_prev,f5_prev,f6_prev;int f4=keymap(map,XK_F4),f5=keymap(map,XK_F5),f6=keymap(map,XK_F6);if(f6&&!f6_prev)mark_requested=1;f6_prev=f6;if(f4&&!f4_prev)wide_key_toggle();if(f5&&!f5_prev)wide_key_auto();f4_prev=f4;f5_prev=f5;static int f2_prev;int f2=keymap(map,XK_F2);if(f2&&!f2_prev)service_pulse();f2_prev=f2;if(keymap(map,XK_Escape))quit=1;keys=rg_host_directions(keymap(map,XK_Left),keymap(map,XK_Right),keymap(map,XK_Up),keymap(map,XK_Down))|(keymap(map,XK_z)?16:0)|(keymap(map,XK_x)?32:0)|(keymap(map,XK_c)?64:0)|(keymap(map,XK_Return)?128:0);coin=keymap(map,XK_5);}
static unsigned long channel(unsigned v,unsigned long mask){if(!mask)return 0;unsigned shift=0;while(!(mask&1)){mask>>=1;shift++;}return ((v*mask+127)/255)<<shift;}
static void host_draw(void){RGDisplayRect r=wide_active?rg_display_rect_wide(RG_WINDOW_W,RG_WINDOW_H):rg_display_rect(RG_WINDOW_W,RG_WINDOW_H);const uint8_t *src=display_rgb();unsigned sw=display_width(),vw=visible_width();memset(image->data,0,(size_t)image->bytes_per_line*image->height);for(int y=0;y<r.h;y++){unsigned sy=(unsigned)y*display_height()/(unsigned)r.h;for(int x=0;x<r.w;x++){unsigned sx=(unsigned)x*vw/(unsigned)r.w;size_t i=((size_t)sy*sw+sx)*3;unsigned long c=channel(src[i],image->red_mask)|channel(src[i+1],image->green_mask)|channel(src[i+2],image->blue_mask);XPutPixel(image,r.x+x,r.y+y,c);}}XPutImage(display,window,gc,image,0,0,0,0,RG_WINDOW_W,RG_WINDOW_H);XFlush(display);}
static int host_pause_if_needed(const uint8_t *state,size_t size,unsigned frame){(void)state;(void)size;(void)frame;return 0;}
#endif
typedef struct {uint64_t total,base,hd,present,max;unsigned frames,late;} RGScalePerf;
static RGScalePerf scale_perf[RG_HD_MAX_SCALE+1];
static void scale_report(void){for(unsigned n=1;n<=RG_HD_MAX_SCALE;n++){RGScalePerf *p=&scale_perf[n];if(p->frames)fprintf(stderr,"LIVE_SCALE_PERF scale=%u frames=%u work_ms=%.3f base_ms=%.3f hd_ms=%.3f present_ms=%.3f max_ms=%.3f late=%u\n",n,p->frames,p->total/(1e6*p->frames),p->base/(1e6*p->frames),p->hd/(1e6*p->frames),p->present/(1e6*p->frames),p->max/1e6,p->late);}}
static void perf_report(void){scale_report();if(!perf_frames)return;uint64_t elapsed=now_ns()-perf_start;fprintf(stderr,"LIVE_PERF frames=%u elapsed_ms=%.2f fps=%.2f work_ms_avg=%.3f work_ms_max=%.3f late=%u rendered=%u\n",perf_frames,elapsed/1e6,elapsed?perf_frames*1e9/elapsed:0.0,perf_compute/(1e6*perf_frames),perf_max/1e6,perf_late,rendered);}
static void perf_begin(void){perf_start=perf_previous=now_ns();atexit(perf_report);atexit(video_report);}
static void perf_work(void){uint64_t now=now_ns(),work=now-perf_previous;perf_frames++;perf_compute+=work;if(work>perf_max)perf_max=work;if(work>RG_FRAME_NS)perf_late++;}
int rg_live_enabled(void){return active;}
int rg_live_manual(void){return manual;}
uint8_t rg_live_input(unsigned i){return i<5?ports[i]:255;}
int rg_live_init(void){
#ifdef _WIN32
 LARGE_INTEGER freq;if(!QueryPerformanceFrequency(&freq)||freq.QuadPart<=0)return 0;qpc_frequency=(uint64_t)freq.QuadPart;
#endif
 const char *mode=getenv("RUNGUN_LIVE");if(!mode)return 1;script_mode=!strcmp(mode,"script")||!strcmp(mode,"window_script");headless=!strcmp(mode,"script")||!strcmp(mode,"headless");if(!headless&&!script_mode&&strcmp(mode,"window")){fputs("LIVE invalid mode\n",stderr);return 0;}manual=script_mode||!headless;sample=envnum("RUNGUN_LIVE_SAMPLE",1);if(!sample)sample=1;limit=envnum("RUNGUN_LIVE_LIMIT",0);capture=getenv("RUNGUN_LIVE_CAPTURE");capture_series=getenv("RUNGUN_LIVE_SERIES");capture_every=envnum("RUNGUN_LIVE_SERIES_EVERY",200);if(!capture_every)capture_every=200;memset(ports,255,sizeof ports);if(script_mode&&(!limit||!rg_script_load(&script,getenv("RUNGUN_LIVE_SCRIPT")))){fputs("LIVE script missing/invalid or limit missing\n",stderr);return 0;}rg_script_ports(&script,0,ports);if(!load("RUNGUN_GFX_TERRAIN",terrain,sizeof terrain)||!load("RUNGUN_GFX_SPRITES",sprites,sizeof sprites)||!load("RUNGUN_GFX_TEXT",text,sizeof text)){fputs("LIVE graphics missing or invalid\n",stderr);return 0;}mark_prefix=getenv("RUNGUN_SPRITE_MARK_PREFIX");trace_on=mark_prefix!=NULL;if(script_mode)trace_schedule(getenv("RUNGUN_TRACE_MARK_FRAMES"));crowd_enabled=envnum("RUNGUN_CROWD_EXTEND",1)!=0;multipart=envnum("RUNGUN_MULTIPART_MARGIN",1)!=0;projected=envnum("RUNGUN_PROJECTED_SCENERY",1)!=0;wide_sprite_fix=envnum("RUNGUN_SPRITE_WIDE_FIX",1)!=0;edge_enabled=envnum("RUNGUN_EDGE_EXTEND",1)!=0;scenery_margin=envnum("RUNGUN_SCENERY_MARGIN",1)!=0;resolution=envnum("RUNGUN_RESOLUTION",1);resolution=rg_valid_resolution(resolution);wide_mode=rg_wide_valid_mode(envnum("RUNGUN_WIDE",0));fprintf(stderr,"LIVE_WIDE mode=%u (%s)\n",wide_mode,rg_wide_mode_name(wide_mode));if(!headless&&!host_open()){fputs("LIVE window initialization failed\n",stderr);return 0;}active=1;fprintf(stderr,"LIVE_DISPLAY raw=%dx%d visible=%dx%d aspect=4:3 window=%dx%d\n",RG_W,RG_H,RG_VISIBLE_W,RG_VISIBLE_H,RG_WINDOW_W,RG_WINDOW_H);perf_begin();printf("LIVE START %s sample=%u\n",mode,sample);fflush(stdout);return 1;}
int rg_live_frame(const uint8_t *state,size_t size,unsigned frame){if(!active)return 1;uint64_t rg_enter=now_ns();if(rg_perf_last_end){rg_perf_core+=rg_enter-rg_perf_last_end;}sprite_frame=frame;if(!service_ready&&frame>=600&&(scene_mode!=0||scene_stage>=2)){service_ready=1;fprintf(stderr,"LIVE_SERVICE available frame=%u\n",frame);}if(script_mode){rg_script_ports(&script,frame,ports);unsigned test=envnum("RUNGUN_TEST_SERVICE_FRAME",0);if(test&&frame==test)service_pulse();}if(!headless){host_poll();host_pause_if_needed(state,size,frame);if(!script_mode){ports[1]=(uint8_t)~keys;ports[4]=(uint8_t)~coin;}if(quit){puts("LIVE END user quit");fflush(stdout);return 0;}}if(frame%sample==0){uint64_t render_begin=now_ns();unsigned next=rg_wide_active(wide_mode,scene_mode,scene_stage,scene_sub);if(!next&&!rg_render(state,size,terrain,sprites,text,rgb)){fputs("LIVE render failed\n",stderr);exit(2);}rendered++;if(scene_mode!=last_scene_mode||scene_stage!=last_scene_stage||scene_sub!=last_scene_sub||wide_mode!=last_wide_mode||next!=wide_active){fprintf(stderr,"LIVE_SCENE frame=%u scene=%02x/%02x/%02x mode=%u active=%u\n",frame,scene_mode,scene_stage,scene_sub,wide_mode,next);last_scene_mode=scene_mode;last_scene_stage=scene_stage;last_scene_sub=scene_sub;last_wide_mode=wide_mode;}if(next!=wide_active){wide_active=next;fprintf(stderr,"LIVE_WIDE_ACTIVE frame=%u active=%u scene=%02x/%02x/%02x\n",frame,wide_active,scene_mode,scene_stage,scene_sub);}crowd_count=0;if(wide_active){unsigned filled=0;
 if(scene_mode==2&&scene_stage==5&&wide_sprite_fix&&projected&&multipart&&scenery_margin&&trace_dma_frame==frame)crowd_build(state,frame,trace_bank);
 if(!rg_render_wide_trace_v077(state,size,terrain,sprites,text,wide_rgb,edge_enabled&&scene_mode==2&&(scene_stage==4||scene_stage==5),&filled,projected&&scenery_margin&&multipart&&scene_mode==2&&(scene_stage==5||scene_stage==0x0b),NULL,crowd_count?crowd_extra:NULL,rg_relocate_hud(scene_mode,scene_stage))){fputs("LIVE wide render failed\n",stderr);exit(2);}if(filled){edge_frames++;edge_pixels+=filled;}wide_frames++;unsigned count=0;for(unsigned i=0;i<256;i++)if(state[RG_PREFIX-0x1000+i*16]&128)count++;if(count>dma_max)dma_max=count;}observe_video(frame);uint64_t hd_begin=now_ns();unsigned target_scale=rg_court_scene(scene_mode,scene_stage)?resolution:1;render_scale=1;if(target_scale>1&&rg_render_hd_packed_v077(state,size,terrain,sprites,text,hd_rgb,wide_active&&edge_enabled&&scene_mode==2&&(scene_stage==4||scene_stage==5),wide_active&&projected&&scenery_margin&&multipart&&scene_mode==2&&(scene_stage==5||scene_stage==0x0b),wide_active&&crowd_count?crowd_extra:NULL,wide_active&&rg_relocate_hud(scene_mode,scene_stage),wide_active,target_scale,RG_HD_PACKED))render_scale=target_scale;uint64_t hd_end=now_ns();static unsigned last_scale=0;if(last_scale!=render_scale){fprintf(stderr,"LIVE_INTERNAL_RES frame=%u scale=%u size=%ux%u\n",frame,render_scale,display_width(),display_height());last_scale=render_scale;}trace_mark_frame(frame);save_sprite_mark(state,size,frame);if(capture_series&&frame%capture_every==0){char path[4096];int n=snprintf(path,sizeof path,"%s_%06u.ppm",capture_series,frame);if(n<0||(size_t)n>=sizeof path||!dump(path)){fputs("LIVE series capture failed\n",stderr);exit(2);}}if(!headless)rg_audio_host_pump();uint64_t present_begin=now_ns();if(!headless)host_draw();uint64_t present_end=now_ns();RGScalePerf *sp=&scale_perf[render_scale];uint64_t total=present_end-perf_previous;sp->frames++;sp->total+=total;sp->base+=hd_begin-render_begin;sp->hd+=hd_end-hd_begin;sp->present+=present_end-present_begin;if(total>sp->max)sp->max=total;if(total>RG_FRAME_NS)sp->late++;if(capture&&(limit==frame||(!limit&&frame%120==0))&&!dump(capture)){fputs("LIVE capture failed\n",stderr);exit(2);}}perf_work();if(perf_frames%600==0){perf_report();
#ifdef _WIN32
 if(!headless)fprintf(stderr,"LIVE_INPUT_HEARTBEAT frame=%u slot=%u focus=%u allowed=%u packets=%u p1=%u\n",frame,pad.slot,last_focus,last_allowed,pad_packets,(unsigned)ports[1]);
#endif
 }if(limit&&frame>=limit){printf("LIVE END frame=%u rendered=%u\n",frame,rendered);fflush(stdout);return 0;}uint64_t rg_wait_begin=now_ns();if(!headless){uint64_t now=now_ns();if(!deadline||now>deadline+100000000u)deadline=now;deadline+=RG_FRAME_NS;rg_audio_host_pump();while(now_ns()<deadline){rg_audio_host_pump();host_poll();int paused=host_pause_if_needed(state,size,frame);if(!script_mode){ports[1]=(uint8_t)~keys;ports[4]=(uint8_t)~coin;}if(quit){puts("LIVE END user quit");fflush(stdout);return 0;}if(paused)break;uint64_t t=now_ns();if(t<deadline&&deadline-t>1000000ull)sleep_ms();else rg_wait_tail(deadline); }}record_inputs(frame);perf_previous=now_ns();rg_perf_wait+=perf_previous-rg_wait_begin;rg_perf_frame_gap+=rg_perf_last_end?perf_previous-rg_perf_last_end:0;rg_perf_last_end=perf_previous;if(++rg_perf_count==120){fprintf(stderr,"LIVE_FRAME_TIMING frame=%u core_ms=%.3f pacing_ms=%.3f interval_ms=%.3f\n",frame,rg_perf_core/120e6,rg_perf_wait/120e6,rg_perf_frame_gap/120e6);rg_perf_core=rg_perf_wait=rg_perf_frame_gap=0;rg_perf_count=0;}return 1;}
