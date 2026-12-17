"""Resolution safety, fractional sampling and preserved native-source policy."""
import os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
class HDTests(unittest.TestCase):
 def execute(self,body):
  source='''#include <assert.h>
#include "gx_hd.h"
#include "gx_shader_catalog.h"
#include "../gpu_v104/multipass_policy_v087.h"
static GXBoard b;static GXRenderer r;static GXHDRenderer hd;
static uint8_t m[0x1000000],ttl[0x200000],spr[0x1800000],terrain[0x200000];
static void w16(unsigned a,unsigned v){m[a]=v>>8;m[a+1]=v;}
int main(void){r.ttl=ttl;r.sprites=spr;r.terrain=terrain;
'''+body+'return 0;}'
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'test.c').write_text(source)
   env=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
   run=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-I',str(ROOT/'src'),str(p/'test.c'),'-o',str(p/'test.exe')],env=env,capture_output=True)
   self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'test.exe')],capture_output=True,timeout=10)
   self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_x1_exact_and_invalid_resolution_safe(self):
  self.execute('''assert(gx_hd_scale(0)==1&&gx_hd_scale(4)==1&&gx_hd_scale(3)==3);
for(unsigned i=0;i<512*224;i++)r.image[i]=i*12347;
gx_hd_frame(&hd,&r,&b,m,512,1);assert(!memcmp(hd.image,r.image,512*224*4));''')
 def test_catalog_keeps_pi_skips_nes_and_v104_native_source_policy(self):
  self.execute('''assert(GX_SHADER_COUNT==16&&gx_shader_valid(7)==7&&gx_shader_valid(8)==0&&gx_shader_next(7)==9&&gx_shader_next(16)==0);
for(unsigned n=1;n<=3;n++){assert(rg_mp_source_scale(7,n)==n&&rg_mp_source_scale(14,n)==n);assert(rg_mp_source_scale(12,n)==1&&rg_mp_source_scale(13,n)==1&&rg_mp_source_scale(15,n)==1&&rg_mp_source_scale(16,n)==1);}''')
 def test_fractional_terrain_samples_original_texture(self):
  self.execute('''for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++)terrain[x*16+y]=1+x;
for(unsigned i=1;i<=16;i++)w16(0xe80000+4*(0x1800+i)+2,i);
w16(0xe00000+2*(4^1),4096); /* source advances two texels per native pixel */
GXHDLine a=gx_hd_line(m,384,0);assert(a.dx==4096);
gx_hd_terrain(&hd,&r,m,m+0xe80000,384,2);
/* Fractional positions must reveal intermediate source texels, not repeat x1. */
assert(hd.image[0]!=hd.image[1]&&hd.image[1]!=hd.image[2]);
assert(hd.terrain_pixels==384*224*4);
hd.image[GX_HD_MAX_PIXELS-1]=0xabcdef;gx_hd_frame(&hd,&r,&b,m,384,3);assert(hd.image[GX_HD_MAX_PIXELS-1]==0xabcdef);''')
