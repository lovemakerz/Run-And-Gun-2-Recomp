/* Compact panel using an antialiased glyph atlas at twice the base size. */
static float menu_x,menu_y;
static unsigned char advance[256];
static void font_open(void){
 char file[4096];snprintf(file,sizeof file,"%smenu.bmp",SDL_GetBasePath());
 SDL_Surface *bmp=SDL_LoadBMP(file);
 if(!bmp)return;
 SDL_Surface *s=SDL_ConvertSurface(bmp,SDL_PIXELFORMAT_ARGB8888);
 SDL_DestroySurface(bmp);
 if(!s)return;
 if(s->w!=512||s->h!=560){SDL_DestroySurface(s);return;}
 for(int y=0;y<s->h;y++){
  Uint32 *row=(Uint32 *)((Uint8 *)s->pixels+y*s->pitch);
  for(int x=0;x<s->w;x++){
   unsigned a=row[x]&255;
   if(!(x%32)&&!(y%40)){advance[32+y/40*16+x/32]=a;a=0;}
   row[x]=0xffffff|(a<<24);
  }
 }
 font=SDL_CreateTextureFromSurface(lr,s);SDL_DestroySurface(s);
 if(font){SDL_SetTextureBlendMode(font,SDL_BLENDMODE_BLEND);SDL_SetTextureScaleMode(font,SDL_SCALEMODE_LINEAR);}
}
static void panel_rect(float x,float y,float w,float h,unsigned rgb,int alpha){
 SDL_FRect r={menu_x+x,menu_y+y,w,h};
 SDL_SetRenderDrawColor(lr,rgb>>16,rgb>>8,rgb,alpha);SDL_RenderFillRect(lr,&r);
}
static void label(int x,int y,const char *text,unsigned rgb,int right){
 if(!font){
  SDL_SetRenderDrawColor(lr,rgb>>16,rgb>>8,rgb,255);
  SDL_RenderDebugText(lr,menu_x+x-(right==2?strlen(text)*4:right?strlen(text)*8:0),menu_y+y-4,text);return;
 }
 SDL_SetTextureColorMod(font,rgb>>16,rgb>>8,rgb);
 const unsigned char *p=(const unsigned char *)text;
 unsigned codes[80],n=0,length=0;
 while(*p&&n<80){
  unsigned c=*p++;
  if((c==194||c==195)&&*p)c=(c-194)*64+(*p++);
  if(c<32||c>255)c='?';
  codes[n++]=c;length+=advance[c];
 }
 float start=menu_x+x-(right==2?length*.25f:right?length*.5f:0);
 for(unsigned i=0;i<n;i++){
  unsigned c=codes[i];
  SDL_FRect src={(c%16)*32,(c/16-2)*40,32,40},dst={start,menu_y+y-10,16,20};
  SDL_RenderTexture(lr,font,&src,&dst);start+=advance[c]*.5f;
 }
}
static void draw_menu(int w,int h){
 if(!font)font_open();
 float scale=SDL_clamp(h/1000.f,1.f,2.5f);
 if(scale*408>w)scale=w/408.f;
 if(scale*410>h)scale=h/410.f;
 SDL_SetRenderScale(lr,scale,scale);
 menu_x=(int)((w/scale-388)/2);menu_y=(int)((h/scale-386)/2);
 SDL_SetRenderDrawBlendMode(lr,SDL_BLENDMODE_BLEND);
 panel_rect(-menu_x,-menu_y,w/scale,h/scale,0x040a15,94);
 panel_rect(3,5,388,386,0,85);
 panel_rect(0,0,388,386,0x0b1626,248);
 panel_rect(0,0,388,3,0xff9834,255);
 panel_rect(17,16,4,15,0xff9834,255);panel_rect(24,16,4,15,0xff9834,255);
 label(38,23,"PAUSE",0xffffff,0);
 label(370,23,strstr(SDL_GetWindowTitle(lw),"Gun 2")?"RUN AND GUN 2":"RUN AND GUN",0xffad59,1);
 panel_rect(16,42,356,1,0x344355,255);
 const char *rows[]={"Reprendre","Profil","Plein écran","Format","Résolution interne","Filtre","Intensité CRT","Sortie multipasse","Volume","Quitter"};
 const char *caps[]={"Native","1080p","720p"};
 char vol[16],res[8],force[16];
 snprintf(vol,sizeof vol,"%u %%",lvolume);snprintf(res,sizeof res,"×%u",lscale);
 snprintf(force,sizeof force,"%u %%",lstrength);
 int mp=crt_ids[lfilter]>=12;
 const char *values[]={"",lcount>3?profiles[profile()]:"Vulkan requis",lfullscreen?"Oui":"Non",
   lwide?"16:9 auto":"4:3",res,filters[lfilter],mp?"Auto":force,mp?caps[lcap]:"Native",vol,""};
 for(int i=0;i<10;i++){
  int yy=63+30*i,sel=lrow==i,locked=(i==6&&mp)||(i==7&&!mp)||(i==1&&lcount<=3);
  if(sel)panel_rect(10,yy-14,368,28,0xffa042,255);
  unsigned color=sel?0x101a28:locked?0x8897ab:0xf2f5fc;
  label(21,yy,rows[i],color,0);
  label(352,yy,values[i],sel?color:locked?color:0x91cfff,1);
  if(sel&&i>0&&i<9&&!locked){label(178,yy,"<",color,0);label(369,yy,">",color,1);}
 }
 panel_rect(16,352,356,1,0x344355,255);
 label(19,368,"< >  Régler",0xabbad0,0);label(369,368,"Entrée / A   Valider",0xabbad0,1);
}

static unsigned boot_ready,boot_stable;
static int startup_visible(void){return !boot_ready;}
static void draw_startup(int w,int h){
 if(!font)font_open();
 float scale=SDL_clamp(h/850.f,1.f,2.5f);
 if(scale*480>w)scale=w/480.f;
 SDL_SetRenderScale(lr,scale,scale);
 menu_x=(int)((w/scale-456)/2);menu_y=(int)((h/scale-190)/2);
 panel_rect(-menu_x,-menu_y,w/scale+1,h/scale+1,0x03070d,255);
 panel_rect(0,0,456,190,0x101724,255);
 panel_rect(0,0,456,3,0xff9834,255);
 label(228,27,"RUN AND GUN 2   /   DÉMARRAGE",0xffad59,2);
 label(228,50,"Recomp by LoVeMaKeRz",0xdce5f6,2);
 panel_rect(18,70,420,1,0x344355,255);
 label(228,92,"Menu   ·   START + SELECT ou Échap",0x6feb90,2);
 label(228,126,"Flèches + Z/X/C   |   5 : crédit   |   1 : jouer",0xf2f6fc,2);
 label(228,157,"Croix + A/B/X   |   SELECT : crédit   |   START : jouer",0xf2f6fc,2);
}
