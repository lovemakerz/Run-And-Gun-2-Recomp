#ifndef RG_EEPROM_V078_H
#define RG_EEPROM_V078_H
/* ER5911, 128 x 8. 9 command address bits, 7 physical address bits.
 * Commands: 01/11 WRITE, 10 READ, 00/00 lock, 00/11 unlock,
 * 00/10 erase all; 00/01 is invalid. No sequential reads. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#endif
typedef struct {uint8_t data[128];unsigned cs,clk,state,acc,bits,address,out,commands,reads,unlocked,writes,invalid,blocked,dirty,pending;unsigned busy;} Eeprom;
static inline int ee_load(Eeprom *e,const char *path){FILE *f=fopen(path,"rb");if(!f)return 0;uint8_t data[128];size_t n=fread(data,1,sizeof data,f);int c=fgetc(f),ok=n==sizeof data&&c==EOF&&!ferror(f);if(fclose(f))ok=0;if(!ok)return 0;memset(e,0,sizeof *e);memcpy(e->data,data,sizeof data);e->out=1;return 1;}
static inline void ee_commit(Eeprom *e){
 if(!e->unlocked){e->blocked++;return;}
 if(e->pending==1){uint8_t v=(uint8_t)e->acc;if(e->data[e->address]!=v){e->data[e->address]=v;e->dirty=1;}e->writes++;}
 else if(e->pending==2){for(unsigned i=0;i<128;i++)if(e->data[i]!=255){e->data[i]=255;e->dirty=1;}e->writes++;}
 e->busy=7000; /* estimated 1.75 ms at 4 main CPU cycles per instruction. */
}
static inline int ee_pins(Eeprom *e,unsigned v){unsigned cs=(v>>1)&1,clk=(v>>2)&1,di=v&1,edge=cs&&e->cs&&clk&&!e->clk;e->clk=clk;
 if(!cs||!e->cs){e->state=e->bits=e->acc=e->pending=0;e->out=1;}e->cs=cs;
 if(!edge||e->busy)return 1;
 if(e->state==0){if(di){e->state=1;e->bits=e->acc=0;}return 1;}
 if(e->state==1){e->acc=(e->acc<<1)|di;if(++e->bits==11){e->commands++;e->address=e->acc&127;unsigned op=e->acc>>9,special=(e->acc>>7)&3;e->bits=0;e->acc=0;
  if(op==2){e->state=2;e->out=0;e->reads++;}else if(op==1||op==3){e->state=3;}else{e->state=4;if(special==0)e->unlocked=0;else if(special==3)e->unlocked=1;else if(special==2){e->pending=2;ee_commit(e);e->pending=0;}else e->invalid++;}}return 1;}
 if(e->state==2){e->out=e->bits<8?(e->data[e->address]>>(7-e->bits))&1:1;if(e->bits<8)e->bits++;}
 if(e->state==3){e->acc=(e->acc<<1)|di;if(++e->bits==8){e->pending=1;e->state=4;ee_commit(e);e->pending=0;}}
 return 1;
}
static inline unsigned ee_status(const Eeprom *e){return (e->busy?0u:2u)|(e->cs?e->out:1u);}
static inline void ee_tick(Eeprom *e){if(e->busy)e->busy--;}
/* Atomic replacement, same directory. The factory image is never writable here. */
static inline int ee_save(Eeprom *e,const char *path){if(!path||!*path||!e->dirty)return 1;char tmp[4096];int n=snprintf(tmp,sizeof tmp,"%s.tmp",path);if(n<0||(size_t)n>=sizeof tmp)return 0;FILE *f=fopen(tmp,"wb");if(!f)return 0;int ok=fwrite(e->data,1,128,f)==128;if(fflush(f))ok=0;if(fclose(f))ok=0;
#ifdef _WIN32
 if(ok)ok=MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
 if(ok)ok=rename(tmp,path)==0;
#endif
 if(!ok){remove(tmp);return 0;}e->dirty=0;return 1;}
#endif
