"""Synthetic protection strobes and memory effects, without game/BIOS data."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
class Type4Tests(unittest.TestCase):
 def execute(self,body):
  source='#include <assert.h>\n#include "gx_type4.h"\nstatic uint8_t ram[0x20000],sprites[0x4000],before[0x20000];\nint main(void){GXType4 s;gx_type4_init(&s);'+body+'return 0;}'
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'test.c').write_text(source)
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'test.c'),'-o',str(p/'test.exe')],env=ENV,capture_output=True)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'test.exe')],env=ENV,capture_output=True,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_copy_only_on_falling_edge_and_unknown_command_preserves_ram(self):
  self.execute(r'''
   assert(s.opcode==-1);for(unsigned i=0;i<0x400;i++)ram[0x1000+i]=(uint8_t)(i*37+3);memset(ram+0x1400,0x77,0x400);memcpy(before,ram,sizeof ram);
   assert(!gx_type4_write(&s,1,0x0a560000,ram,sizeof ram,sprites,sizeof sprites));
   assert(!gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites));assert(!memcmp(before,ram,sizeof ram));
   assert(gx_type4_write(&s,0,0,ram,sizeof ram,sprites,sizeof sprites)==1);assert(!memcmp(ram+0x1000,ram+0x1400,0x400));assert(s.opcode==-1&&s.commands==1&&s.ram_copies==1);
   ram[0x1400]=0;assert(!gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites));assert(!gx_type4_write(&s,0,0,ram,sizeof ram,sprites,sizeof sprites));assert(ram[0x1400]==0&&s.commands==1);
   memcpy(before,ram,sizeof ram);assert(!gx_type4_write(&s,1,0x77770000,ram,sizeof ram,sprites,sizeof sprites));assert(!gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites));assert(gx_type4_write(&s,0,0,ram,sizeof ram,sprites,sizeof sprites)==-1);assert(!memcmp(before,ram,sizeof ram)&&s.commands==1);
  ''')
 def test_sprite_gather_stride_banks_and_bounds(self):
  self.execute(r'''
   for(unsigned i=0;i<sizeof ram;i++){ram[i]=(uint8_t)((i*13)^(i>>8));}memcpy(before,ram,sizeof ram);memset(sprites,0x5a,sizeof sprites);
   gx_type4_write(&s,1,0x0b160000,ram,sizeof ram,sprites,sizeof sprites);gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites);assert(gx_type4_write(&s,0,0,ram,sizeof ram,sprites,sizeof sprites)==1);
   for(unsigned i=0;i<256;i++){assert(sprites[i*2]==ram[0x1000+i*4]);assert(sprites[i*2+1]==ram[0x1001+i*4]);}assert(sprites[0x200]==0x5a);
   gx_type4_write(&s,1,0x3a4f0000,ram,sizeof ram,sprites,sizeof sprites);gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites);assert(gx_type4_write(&s,0,0,ram,sizeof ram,sprites,sizeof sprites)==1);
   for(unsigned i=0;i<1024;i++){assert(sprites[0x1000+i*2]==ram[0x18400+i*4]);assert(sprites[0x1001+i*2]==ram[0x18401+i*4]);}assert(sprites[0x1800]==0x5a&&s.sprite_words==1280&&!memcmp(before,ram,sizeof ram));
   gx_type4_write(&s,1,0x0a560000,ram,sizeof ram,sprites,sizeof sprites);gx_type4_write(&s,0,0x02000000,ram,sizeof ram,sprites,sizeof sprites);assert(gx_type4_write(&s,0,0,ram,0x1400,sprites,sizeof sprites)==-2);assert(!memcmp(before,ram,sizeof ram));
  ''')
if __name__=='__main__':unittest.main(verbosity=2)
