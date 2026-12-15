#ifndef RG_SCRIPT_V050_H
#define RG_SCRIPT_V050_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define RG_SCRIPT_MAX 4096
/* Each line: begin end port decimal_mask. Half-open frame range, active-low. */
typedef struct {unsigned begin,end,port,mask;} RGEvent;
typedef struct {RGEvent events[RG_SCRIPT_MAX];unsigned count;} RGScript;
static inline int rg_script_load(RGScript *s,const char *path){
 s->count=0;if(!path)return 0;FILE *f=fopen(path,"r");if(!f)return 0;
 char line[256];unsigned n=0;int ok=1;
 while(fgets(line,sizeof line,f)){
  RGEvent e;char extra;
  if(!strchr(line,'\n')&&!feof(f)){ok=0;break;}
  if(line[0]=='#'||line[0]=='\n'||line[0]=='\r')continue;
  if(n==RG_SCRIPT_MAX||sscanf(line,"%u %u %u %u %c",&e.begin,&e.end,&e.port,&e.mask,&extra)!=4||e.begin>=e.end||e.end>1000000||e.port>=5||!e.mask||e.mask>255){ok=0;break;}
  s->events[n++]=e;
 }
 if(ferror(f))ok=0;
 if(fclose(f))ok=0;
 if(ok)s->count=n;
 return ok;
}
static inline void rg_script_ports(const RGScript *s,unsigned frame,uint8_t ports[5]){
 memset(ports,255,5);
 for(unsigned i=0;i<s->count;i++){const RGEvent *e=&s->events[i];if(frame>=e->begin&&frame<e->end)ports[e->port]&=(uint8_t)~e->mask;}
}
#endif
