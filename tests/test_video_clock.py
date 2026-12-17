"""Synthetic GX scanline, DMA, CCU acknowledgement and screen-phase checks."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
class VideoClockTests(unittest.TestCase):
 def execute(self,body):
  source='#include <assert.h>\n#include "gx_video_clock.h"\nstatic uint8_t sprites[0x1000];\nint main(void){GXVideoClock s;unsigned pending=0;uint8_t status=0xfc;gx_video_init(&s);'+body+'return 0;}'
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'test.c').write_text(source)
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'test.c'),'-o',str(p/'test.exe')],env=ENV,capture_output=True)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'test.exe')],env=ENV,capture_output=True,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_vblank_then_delayed_sprite_transfer_preserves_pending_irqs(self):
  self.execute(r'''
   for(unsigned i=0;i<sizeof sprites;i++){sprites[i]=(uint8_t)(i*19+5);}s.dma_enabled=1;
   for(unsigned i=0;i<92159;i++){gx_video_tick(&s,0x85,&pending,&status,sprites);}assert(pending==0&&s.dma_started==0);
   gx_video_tick(&s,0x85,&pending,&status,sprites);assert(s.y==240&&pending==(1u<<1)&&(status&2)&&s.dma_remaining==384);assert(!memcmp(sprites,s.sprite_buffer,sizeof sprites));
   for(unsigned i=0;i<383;i++){gx_video_tick(&s,0x85,&pending,&status,sprites);}assert(s.dma_completed==0);
   gx_video_tick(&s,0x85,&pending,&status,sprites);assert(pending==((1u<<1)|(1u<<3))&&!(status&0x82)&&s.dma_completed==1&&s.dma_copied==1);
  ''')
 def test_type4_dma_is_64_microseconds_for_all_pixel_clocks(self):
  self.execute(r'''
   for(unsigned mode=0;mode<4;mode++){
    gx_video_init(&s);pending=0;status=0xfc;s.pixel_select=mode;s.y=239;s.x=511;gx_video_tick(&s,0x85,&pending,&status,sprites);
    assert(s.dma_remaining==384);for(unsigned i=0;i<383;i++)gx_video_tick(&s,0x85,&pending,&status,sprites);
    assert(s.dma_completed==0);gx_video_tick(&s,0x85,&pending,&status,sprites);assert(s.dma_completed==1&&(pending&(1u<<3)));
   }
  ''')
 def test_ccu_register_lanes_acknowledgement_and_one_shot_hblank(self):
  self.execute(r'''
   gx_video_ccu_write(&s,0,1,&pending);gx_video_ccu_write(&s,1,255,&pending);gx_video_ccu_write(&s,8,1,&pending);gx_video_ccu_write(&s,9,7,&pending);assert(s.htotal==512&&s.vtotal==264);
   s.y=240;assert(gx_video_ccu_read(&s,14)==1&&gx_video_ccu_read(&s,15)==0xe8);
   pending=(1u<<1)|(1u<<2);gx_video_ccu_write(&s,14,0,&pending);assert(pending==(1u<<2)&&(s.sync&0x20));gx_video_ccu_write(&s,15,0,&pending);assert(!pending&&(s.sync&0x40));
   gx_video_mask(&s,0x82);s.pixel_select=0;s.x=511;s.y=5;gx_video_tick(&s,0,&pending,&status,sprites);assert(pending==(1u<<2)&&!(s.sync&0x42));
   pending=0;gx_video_ccu_write(&s,15,0,&pending);s.x=511;gx_video_tick(&s,0,&pending,&status,sprites);assert(!pending&&!(s.sync&0x40));
  ''')
 def test_dual_screen_phase_alternates_at_visible_frame_start(self):
  self.execute(r'''
   s.pixel_select=0;assert(!s.monitor_phase);
   for(unsigned i=0;i<16*512;i++){gx_video_tick(&s,0,&pending,&status,sprites);}assert(s.monitor_phase==1&&s.y==16);
   for(unsigned i=0;i<264*512;i++){gx_video_tick(&s,0,&pending,&status,sprites);}assert(s.monitor_phase==0&&s.frames==1&&s.y==16);
   assert(s.dma_copied==0);
  ''')
if __name__=='__main__':unittest.main(verbosity=2)
