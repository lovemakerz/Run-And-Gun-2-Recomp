/* ER5911 128 x 8, read-only experimental implementation. No persistent writes. */
#ifndef RG_EEPROM_H
#define RG_EEPROM_H
#include <stdint.h>
#include <stdio.h>
typedef struct { uint8_t data[128]; unsigned cs,clk,state,acc,bits,address,out,commands,reads; } Eeprom;
static inline int ee_load(Eeprom *e,const char *path){FILE *f=fopen(path,"rb");if(!f)return 0;size_t n=fread(e->data,1,128,f);int c=fgetc(f);fclose(f);e->out=1;return n==128&&c==EOF;}
/* Return failure for commands requiring unimplemented mutation/timing. */
static inline int ee_pins(Eeprom *e,unsigned v){unsigned cs=(v>>1)&1,clk=(v>>2)&1,di=v&1,edge=cs&&e->cs&&clk&&!e->clk;e->clk=clk;
 if(!cs||!e->cs){e->state=0;e->bits=0;e->acc=0;e->out=1;}e->cs=cs;
 if(!edge)return 1;
 if(e->state==0){if(di){e->state=1;e->bits=0;e->acc=0;}return 1;}
 if(e->state==1){e->acc=(e->acc<<1)|di;if(++e->bits==11){e->commands++;e->address=e->acc&127;e->bits=0;unsigned op=e->acc>>9;if(op==2){e->state=2;e->out=0;e->reads++;}else return 0;}return 1;}
 if(e->state==2){e->out=e->bits<8?(e->data[e->address]>>(7-e->bits))&1:1;e->bits++;}return 1;
}
static inline unsigned ee_status(const Eeprom *e){return 2u|(e->cs?e->out:1u);}
#endif
