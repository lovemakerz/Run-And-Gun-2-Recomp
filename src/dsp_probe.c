/* Isolated native DSP comparison fixture. Uses user-private program/coefficients. */
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "dsp_runtime.h"
static GXDSP dsp;
static int read_words(const char *path,uint32_t *p){FILE *f=fopen(path,"rb");if(!f)return 0;size_t n=fread(p,4,256,f);int c=fgetc(f);fclose(f);return n==256&&c==EOF;}
int main(int argc,char **argv){
 if(argc<3){return 2;}gx_dsp_init(&dsp);
 const char *warm_program=getenv("GX_DSP_WARMUP_PROGRAM"),*warm_coeff=getenv("GX_DSP_WARMUP_COEFF");
 if(warm_program&&warm_coeff){
  if(!read_words(warm_program,dsp.program)||!read_words(warm_coeff,dsp.coeff))return 2;
  dsp.st0=0x186ba;dsp.st1=0x20;dsp.control=0xfc;dsp.code_revision=1;dsp.creg=0x4ccccccc;
  for(unsigned f=0;f<32&&!dsp.host_pending;f++){gx_dsp_sync(&dsp);for(unsigned i=0;i<250&&!dsp.idle;i++)if(gx_dsp_native_step(&dsp)!=1)return 3;}
  if(!dsp.host_pending)return 3;
  for(unsigned i=0;i<4;i++)(void)gx_dsp_host_read(&dsp);
  gx_dsp_reset(&dsp);dsp.steps=dsp.frames=0;
 }
 if(!read_words(argv[1],dsp.program)||!read_words(argv[2],dsp.coeff))return 2;
 dsp.st0=argc>5?(uint32_t)strtoul(argv[5],NULL,0):0x01c6ba;dsp.st1=0x20;dsp.control=0xfc;dsp.code_revision++;
 if(argc>6)dsp.creg=(uint32_t)strtoul(argv[6],NULL,0);
 if(argc>3)memset(dsp.external,(unsigned char)strtoul(argv[3],NULL,0),sizeof dsp.external);
 unsigned frames=argc>4?(unsigned)strtoul(argv[4],NULL,0):1;
 for(unsigned frame=0;frame<frames;frame++){
 gx_dsp_sync(&dsp);
 for(unsigned i=0;i<256&&!dsp.idle;i++){
  printf("STATE %08x %08x %08x %013" PRIx64 " %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",dsp.pc,dsp.st0,dsp.st1,(uint64_t)dsp.macc&UINT64_C(0xfffffffffffff),dsp.aacc,dsp.ba0,dsp.ba1,dsp.ca,dsp.id,dsp.xba,dsp.xoa,dsp.xrd,dsp.xwr,dsp.creg);
  int code=gx_dsp_native_step(&dsp);if(code!=1){printf("NATIVE_DSP_STOP code=%d pc=%u\n",code,dsp.pc);return 3;}
 }
 if(!dsp.idle)return 3;
 }
 const char *path=getenv("GX_DSP_EXTERNAL_DUMP");if(path){FILE *f=fopen(path,"wb");if(!f)return 2;size_t n=fwrite(dsp.external,1,sizeof dsp.external,f);if(fclose(f)||n!=sizeof dsp.external)return 2;}
 printf("DSP_FRAME steps=%" PRIu64 " idle=%u out=%06x/%06x/%06x/%06x\n",dsp.steps,dsp.idle,dsp.so[0],dsp.so[1],dsp.so[2],dsp.so[3]);return dsp.idle?0:3;
}
