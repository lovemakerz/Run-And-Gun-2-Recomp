#ifndef RUNGUN_FULLSCREEN_V059_H
#define RUNGUN_FULLSCREEN_V059_H
static int rg_fullscreen, rg_alt_enter_consumed;
static LONG_PTR rg_window_style;
static WINDOWPLACEMENT rg_window_placement;
static int rg_set_style(HWND window,LONG_PTR style){
 SetLastError(0);
 LONG_PTR previous=SetWindowLongPtrA(window,GWL_STYLE,style);
 return previous!=0||GetLastError()==0;
}
static int rg_toggle_fullscreen(HWND window){
 const UINT flags=SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED;
 if(!rg_fullscreen){
  MONITORINFO info={0};info.cbSize=sizeof info;
  WINDOWPLACEMENT placement={0};placement.length=sizeof placement;
  HMONITOR monitor=MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST);
  if(!monitor||!GetMonitorInfoA(monitor,&info)||!GetWindowPlacement(window,&placement))goto failed;
  SetLastError(0);LONG_PTR style=GetWindowLongPtrA(window,GWL_STYLE);
  if(!style&&GetLastError())goto failed;
  LONG_PTR borderless=(style&~(LONG_PTR)(WS_OVERLAPPEDWINDOW|WS_MAXIMIZE|WS_MINIMIZE))|WS_POPUP;
  if(!rg_set_style(window,borderless))goto failed;
  RECT m=info.rcMonitor;
  if(!SetWindowPos(window,NULL,m.left,m.top,m.right-m.left,m.bottom-m.top,flags)){
   rg_set_style(window,style);SetWindowPlacement(window,&placement);
   SetWindowPos(window,NULL,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE);goto failed;
  }
  rg_window_style=style;rg_window_placement=placement;rg_fullscreen=1;
 }else{
  WINDOWPLACEMENT fullscreen_placement={0};fullscreen_placement.length=sizeof fullscreen_placement;
  if(!GetWindowPlacement(window,&fullscreen_placement))goto failed;
  SetLastError(0);LONG_PTR borderless=GetWindowLongPtrA(window,GWL_STYLE);
  if(!borderless&&GetLastError())goto failed;
  if(!rg_set_style(window,rg_window_style))goto failed;
  if(!SetWindowPlacement(window,&rg_window_placement)||!SetWindowPos(window,NULL,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE)){
   rg_set_style(window,borderless);SetWindowPlacement(window,&fullscreen_placement);
   SetWindowPos(window,NULL,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE);goto failed;
  }
  rg_fullscreen=0;
 }
 fprintf(stderr,"LIVE_DISPLAY_MODE fullscreen=%d\n",rg_fullscreen);return 1;
failed:
 fputs("LIVE_DISPLAY_MODE_ERROR toggle failed\n",stderr);return 0;
}
static int rg_enter_for_game(int enter,int alt){
 if(!enter)rg_alt_enter_consumed=0;
 return enter&&!alt&&!rg_alt_enter_consumed;
}
#endif
