"""Synthetic PCM data, retained sample state and four-channel GX DSP routing."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
class PCMSerialTests(unittest.TestCase):
 def execute(self,body):
  source='#include <assert.h>\n#include "gx_pcm_serial.h"\nstatic PCM p[2];static GXPCMSerial s;static GXDSP d;static uint8_t rom[256];static float dry[4];\nint main(void){gx_pcm_serial_init(&s);'+body+'return 0;}'
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   path=Path(folder);(path/'test.c').write_text(source)
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(path/'test.c'),'-lm','-o',str(path/'test.exe')],env=ENV,capture_output=True)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(path/'test.exe')],env=ENV,capture_output=True,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_fraction_holds_current_sample_and_end_silences(self):
  self.execute(r'''
   p[0].reg[0x22f]=1;p[0].reg[0x22c]=1;p[0].reg[1]=0x80;p[0].reg[4]=255;p[0].reg[5]=0x8f;rom[1]=64;rom[2]=0x80;
   assert(gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry));assert(!dry[0]);
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(dry[0]==0.125f&&p[0].reg[12]==1);
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(dry[0]==0.125f&&p[0].reg[12]==1);
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(!p[0].reg[0x22c]&&!dry[0]&&s.ends==1);
  ''')
 def test_16bit_loop_reverse_and_markers(self):
  self.execute(r'''
   p[0].reg[0x22f]=1;p[0].reg[0x22c]=1;p[0].reg[2]=1;p[0].reg[5]=0x8f;p[0].reg[12]=6;p[0].reg[8]=8;p[0].reg[0x200]=0x24;p[0].reg[0x201]=1;
   rom[4]=0;rom[5]=0x80;rom[8]=0;rom[9]=0x40;
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(p[0].reg[12]==8&&dry[0]==0.125f&&s.loops==1&&s.steps16==1);
  ''')
 def test_dpcm_nibbles_clamp_and_keyon_latch(self):
  self.execute(r'''
   p[0].reg[0x22f]=1;p[0].reg[2]=1;p[0].reg[0x200]=8;p[0].reg[5]=0x8f;rom[0]=0x70;rom[1]=0x77;
   pcm_write(&p[0],12,0);pcm_write(&p[0],0x214,1);
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(s.voice[0][0].value==16384&&p[0].reg[12]==0);
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(s.voice[0][0].value==32767&&p[0].reg[12]==1);
   pcm_write(&p[0],12,7);assert(p[0].reg[12]==1);pcm_write(&p[0],0x214,1);assert(p[0].reg[12]==7);
  ''')
 def test_disable_and_frozen_registers_keep_reference_behavior(self):
  self.execute(r'''
   p[0].reg[0x22f]=0x81;p[0].reg[0x22c]=1;p[0].reg[2]=1;p[0].reg[5]=0x8f;rom[1]=0x80;
   gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(p[0].reg[0x22c]==1&&p[0].reg[12]==0&&s.ends==1);
   p[0].reg[0x22f]=0;gx_pcm_ram_write(p,0,1234);unsigned old=s.reverb_pos[0];gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(!dry[0]&&s.reverb_pos[0]==old&&gx_pcm_ram_read(p,0)==1234);
   p[0].reg[0x22f]=1;p[0].reg[0x22c]=0;s.reverb_pos[0]=8191;gx_pcm_ram_write(p,8191,2345);gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry);assert(dry[0]==2345/32768.0f&&s.reverb_pos[0]==0&&gx_pcm_ram_read(p,8191)==0);
  ''')
 def test_four_inputs_sign_scaling_and_unsupported_format(self):
  self.execute(r'''
   assert(gx_pcm_to_dsp(-0.5f,8)==0xe00000&&gx_pcm_to_dsp(0.5f,8)==0x200000);assert(gx_pcm_to_dsp(-0.5f,0)==0xffe000);
   for(unsigned i=0;i<2;i++){p[i].reg[0x22f]=1;p[i].reg[0x22c]=1;p[i].reg[2]=1;p[i].reg[5]=i?0x81:0x8f;}rom[1]=64;d.st0=8;
   assert(gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry));assert(d.si[0]==0x80000&&d.si[1]==0&&d.si[2]==0&&d.si[3]==0x80000);
   p[0].reg[0x200]=12;assert(!gx_pcm_serial_frame(&s,p,rom,sizeof rom,&d,dry)&&s.error);
  ''')
if __name__=='__main__':unittest.main(verbosity=2)
