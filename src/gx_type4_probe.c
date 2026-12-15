/* Isolated native protocol fixture. Inputs are synthetic RAM, never game ROM. */
#include <stdio.h>
#include <stdlib.h>
#include "gx_type4.h"
static uint8_t ram[0x20000],sprites[0x4000];
static int read_exact(const char *p,uint8_t *b,size_t n){FILE *f=fopen(p,"rb");if(!f)return 0;size_t got=fread(b,1,n,f);int c=fgetc(f);fclose(f);return got==n&&c==EOF;}
static int write_exact(const char *p,const uint8_t *b,size_t n){FILE *f=fopen(p,"wb");if(!f)return 0;size_t got=fwrite(b,1,n,f);return fclose(f)==0&&got==n;}
int main(int argc,char **argv){
 if(argc!=6)return 2;
 if(!read_exact(argv[1],ram,sizeof ram)||!read_exact(argv[2],sprites,sizeof sprites))return 2;
 GXType4 s;gx_type4_init(&s);unsigned opcode=(unsigned)strtoul(argv[3],NULL,0);
 gx_type4_write(&s,1,opcode<<16,ram,sizeof ram,sprites,sizeof sprites);
 gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites);
 int result=gx_type4_write(&s,0,0,ram,sizeof ram,sprites,sizeof sprites);
 printf("TYPE4 opcode=%04x result=%d\n",opcode,result);
 if(result<0)return 3;
 return write_exact(argv[4],ram,sizeof ram)&&write_exact(argv[5],sprites,sizeof sprites)?0:2;
}
