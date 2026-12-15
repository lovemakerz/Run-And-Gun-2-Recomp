/* In-game pause panel. Preset order and values follow Run and Gun V104. */
static unsigned gx_pause_open, gx_pause_row, gx_pad_previous, gx_pad_block;
static unsigned gx_boot_clear, gx_boot_ready;
static uint64_t gx_service_until;
enum { GX_RESUME, GX_PRESET, GX_ASPECT, GX_RESOLUTION, GX_SHADER,
       GX_STRENGTH, GX_SCREEN, GX_SOUND, GX_LANGUAGE, GX_BIOS, GX_QUIT, GX_ROWS };

static const char *gx_tr(const char *fr,const char *en){return gx_english?en:fr;}
static void gx_update_cursor(void){
 POINT point;
 if(!GetCursorPos(&point))return;
 HWND under_mouse=WindowFromPoint(point);
 if(under_mouse!=gx_window&&!IsChild(gx_window,under_mouse))return;
 RECT client;
 GetClientRect(gx_window,&client);
 ScreenToClient(gx_window,&point);
 if(PtInRect(&client,point))SetCursor(gx_pause_open?LoadCursor(NULL,IDC_ARROW):NULL);
}
static void gx_pause_toggle(void){
 gx_pause_open^=1;
 gx_paused=gx_pause_open;
 if(gx_pause_open)gx_pause_row=GX_RESUME;
 rg_audio_host_pause(gx_paused);
 gx_update_cursor();
 InvalidateRect(gx_window,NULL,FALSE);
}
static unsigned gx_preset(void){
 if(!gx_fullscreen)return 4;
 unsigned base=gx_wide?0:2;
 if(menu.crt==3&&gx_resolution==1&&gx_strength==70)return base;
 if(menu.crt==14&&gx_resolution==3)return base+1;
 return 4;
}
static void gx_pause_action(int direction,int confirm){
 switch(gx_pause_row){
 case GX_RESUME:if(confirm)gx_pause_toggle();break;
 case GX_PRESET:{
  unsigned p=gx_preset();
  for(unsigned i=0;i<4;i++){
   p=p==4?(direction<0?3:0):(p+(direction<0?3:1))%4;
   if(!(p&1)||(menu.shader_mask&(1u<<14)))break;
  }
  gx_wide=p<2;gx_resolution=p&1?3:1;menu.crt=p&1?14:3;
  gx_strength=p&1?100:70;gx_host_fullscreen(1);break;
 }
 case GX_ASPECT:gx_wide^=1;break;
 case GX_RESOLUTION:gx_resolution=1+(gx_resolution-1+(direction<0?2:1))%3;break;
 case GX_SHADER:{
  unsigned i=0;
  while(i+1<GX_SHADER_COUNT&&gx_shader_ids[i]!=menu.crt)i++;
  menu.crt=gx_shader_ids[(i+(direction<0?GX_SHADER_COUNT-1:1))%GX_SHADER_COUNT];break;
 }
 case GX_STRENGTH:if(menu.crt<12)gx_strength=direction<0?(gx_strength>=10?gx_strength-10:0):(gx_strength<=90?gx_strength+10:100);break;
 case GX_SCREEN:gx_host_fullscreen(!gx_fullscreen);break;
 case GX_SOUND:gx_muted^=1;break;
 case GX_LANGUAGE:gx_english^=1;break;
 case GX_BIOS:
  if(confirm){gx_service_until=UINT64_MAX;gx_pause_toggle();}
  break;
 case GX_QUIT:if(confirm){PostMessageA(gx_window,WM_CLOSE,0,0);gx_pause_toggle();}break;
 }
 gx_host_save_settings();gx_host_title();
 InvalidateRect(gx_window,NULL,FALSE);
}
static int gx_pause_key(unsigned key){
 if(key==VK_ESCAPE||key==VK_F10){gx_pause_toggle();return 1;}
 if(!gx_pause_open)return 0;
 if(key==VK_UP)gx_pause_row=(gx_pause_row+GX_ROWS-1)%GX_ROWS;
 if(key==VK_DOWN)gx_pause_row=(gx_pause_row+1)%GX_ROWS;
 if(key==VK_LEFT||key==VK_RIGHT||key==VK_RETURN||key=='Z')
  gx_pause_action(key==VK_LEFT?-1:1,key==VK_RETURN||key=='Z');
 InvalidateRect(gx_window,NULL,FALSE);
 return 1;
}
static unsigned gx_pause_pad(void){
 XINPUT_STATE state;
 unsigned buttons=0;
 if(gx_pad_get&&GetForegroundWindow()==gx_window&&gx_pad_get(0,&state)==ERROR_SUCCESS)buttons=state.Gamepad.wButtons;
 unsigned edge=buttons&~gx_pad_previous;
 gx_pad_previous=buttons;
 const unsigned combo=XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_BACK;
 if((buttons&combo)==combo){
  if(!gx_pad_block)gx_pause_toggle();
  gx_pad_block=1;
  return 0;
 }
 if(gx_pad_block){if(!(buttons&combo))gx_pad_block=0;return 0;}
 if(!gx_pause_open)return buttons;
 if(edge&XINPUT_GAMEPAD_B)gx_pause_toggle();
 else if(edge&XINPUT_GAMEPAD_DPAD_UP)gx_pause_key(VK_UP);
 else if(edge&XINPUT_GAMEPAD_DPAD_DOWN)gx_pause_key(VK_DOWN);
 else if(edge&XINPUT_GAMEPAD_DPAD_LEFT)gx_pause_key(VK_LEFT);
 else if(edge&XINPUT_GAMEPAD_DPAD_RIGHT)gx_pause_key(VK_RIGHT);
 else if(edge&XINPUT_GAMEPAD_A)gx_pause_key(VK_RETURN);
 return 0;
}
static void gx_panel_text(HDC dc,RECT rect,const char *line,UINT alignment){
 DrawTextA(dc,line,-1,&rect,alignment|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
}
static RECT gx_panel_bounds(RECT area,int *step){
 int width=area.right>820?760:area.right-24;
 *step=area.bottom>700?38:area.bottom/17;
 int height=((gx_pause_open?GX_ROWS:3)+4)*(*step);
 int top=(area.bottom-height)/2;
 return (RECT){(area.right-width)/2,top,(area.right+width)/2,top+height};
}
static void gx_pause_mouse(int x,int y,int click){
 if(!gx_pause_open)return;
 RECT client;
 GetClientRect(gx_window,&client);
 int step;
 RECT panel=gx_panel_bounds(client,&step);
 if(step<10||x<panel.left+16||x>=panel.right-16)return;
 int offset=y-panel.top-2*step;
 if(offset<0||offset>=GX_ROWS*step)return;
 unsigned row=(unsigned)(offset/step);
 if(row!=gx_pause_row){
  gx_pause_row=row;
  InvalidateRect(gx_window,NULL,FALSE);
 }
 if(click)gx_pause_action(x<(panel.left+panel.right)/2?-1:1,1);
}
static void gx_panel(HDC dc,RECT area){
 int step;
 RECT panel=gx_panel_bounds(area,&step);
 if(panel.right-panel.left<100||step<10)return;
 int top=panel.top;
 HBRUSH bg=CreateSolidBrush(RGB(16,23,36));
 FillRect(dc,&panel,bg);DeleteObject(bg);
 HFONT font=CreateFontA(-step*3/5,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,"Segoe UI");
 HGDIOBJ old=SelectObject(dc,font);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(246,245,240));
 RECT line={panel.left+16,top+step/2,panel.right-16,top+step*2};
 gx_panel_text(dc,line,gx_pause_open?"RUN AND GUN 2  /  PAUSE":gx_tr("RUN AND GUN 2  /  D\xe9marrage","RUN AND GUN 2  /  Starting"),DT_CENTER);
 line.top=top+step*3/2;line.bottom=top+2*step;
 gx_panel_text(dc,line,"Recomp by LoVeMaKeRz",DT_CENTER);
 if(gx_pause_open){
  const char *labels[]={gx_tr("Reprendre","Resume"),gx_tr("Preset graphique","Graphics preset"),"Format",gx_tr("R\xe9solution","Resolution"),"Shader",gx_tr("Intensit\xe9","Strength"),gx_tr("\xc9""cran","Screen"),gx_tr("Son","Sound"),gx_tr("Langue","Language"),gx_tr("BIOS / menu service GX","BIOS / GX service menu"),gx_tr("Quitter","Quit")};
  const char *presets[]={"16:9 Original style","16:9 HD","4:3 Original style","4:3 HD",gx_tr("Personnalis\xe9","Custom")};
  char resolution[8],strength[12];
  snprintf(resolution,sizeof resolution,"x%u",gx_resolution);
  snprintf(strength,sizeof strength,"%u%%",gx_strength);
  const char *values[]={"",presets[gx_preset()],gx_wide?"16:9":"4:3",resolution,gx_shader_name(menu.crt),menu.crt>=12?"Preset":strength,gx_fullscreen?gx_tr("Plein \xe9""cran","Fullscreen"):gx_tr("Fen\xeatre","Window"),gx_muted?gx_tr("Muet","Muted"):gx_tr("Activ\xe9","On"),gx_english?"English":"Fran\xe7""ais","",""};
  for(unsigned i=0;i<GX_ROWS;i++){
   line.top=top+(2+(int)i)*step;line.bottom=line.top+step;
   if(i==gx_pause_row){
    HBRUSH selected=CreateSolidBrush(RGB(42,73,112));
    FillRect(dc,&line,selected);DeleteObject(selected);
   }
   RECT inset=line;inset.left+=12;inset.right-=12;
   gx_panel_text(dc,inset,labels[i],DT_LEFT);
   gx_panel_text(dc,inset,values[i],DT_RIGHT);
  }
  line.top=panel.bottom-step*2;line.bottom=panel.bottom;
  gx_panel_text(dc,line,gx_tr("Fl\xe8""ches / Croix   |   Entr\xe9""e / A   |   \xc9""chap / B","Arrows / D-pad   |   Enter / A   |   Esc / B"),DT_CENTER);
 }else{
  const char *help[]={gx_tr("\xc9""chap ou START + SELECT  :  menu","Esc or START + SELECT  :  menu"),
   gx_tr("Fl\xe8""ches + Z/X/C  |  5 : cr\xe9""dit  |  1 : jouer","Arrows + Z/X/C  |  5: coin  |  1: start"),
   gx_tr("Croix + A/B/X  |  SELECT : cr\xe9""dit  |  START : jouer","D-pad + A/B/X  |  SELECT: coin  |  START: play")};
  for(unsigned i=0;i<3;i++){line.top=top+(2+(int)i)*step;line.bottom=line.top+step;gx_panel_text(dc,line,help[i],DT_CENTER);}
 }
 SelectObject(dc,old);DeleteObject(font);
}
