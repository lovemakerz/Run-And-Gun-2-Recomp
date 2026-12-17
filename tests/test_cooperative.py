"""Real generated native CPU fixtures and hardware protocol checks. No game ROM."""
import os,re,struct,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'src'))
from translate_gx import GX020
from translate_dsp import translate
from cpu_timing import BASE_68000_CYCLES
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'));ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
class Asm:
 def __init__(self):self.data=bytearray();self.labels={};self.fix=[]
 def emit(self,s):self.data.extend(bytes.fromhex(s))
 def label(self,n):self.labels[n]=0x100+len(self.data)
 def branch(self,op,target):
  self.emit(op+'0000');self.fix.append((len(self.data)-2,target))
 def finish(self):
  for index,target in self.fix:struct.pack_into('>h',self.data,index,self.labels[target]-(0x100+index))
  return self.data
class CooperativeTests(unittest.TestCase):
 def test_sound_clock_uses_compiled_68000_base_cycles(self):
  self.assertEqual([BASE_68000_CYCLES[op] for op in [0x5281,0x0c81,0x6700,0x1039,0x4e71]],[8,14,10,16,4])
  m=Asm();m.emit('13fc004000d58001 60fe');s=Asm();s.emit('60fe')
  log=self.build_run(m.finish(),s.finish());steps=int(re.search(r'sound_steps=(\d+)',log)[1]);self.assertTrue(399<=steps<=401,log)
 def test_pcm_timer_rate_enable_reprogramming_and_rising_edges(self):
  source=r'''
  #include <assert.h>
  #include "gx_pcm_timer.h"
  int main(void){
   GXPcmTimer t={0};assert(!gx_pcm_timer_tick(&t,112,0x20));gx_pcm_timer_write(&t,0x227,112);
   for(unsigned i=0;i<5999;i++)assert(!gx_pcm_timer_tick(&t,112,0x20));
   assert(gx_pcm_timer_tick(&t,112,0x20)&&t.level==1&&t.rises==1);
   for(unsigned i=0;i<6000;i++){assert(!gx_pcm_timer_tick(&t,112,0x20));}assert(t.transitions==2&&!t.level);
   gx_pcm_timer_write(&t,0x22f,0);for(unsigned i=0;i<18000;i++)assert(!gx_pcm_timer_tick(&t,112,0));assert(t.transitions==2&&!t.level);
   gx_pcm_timer_write(&t,0x227,0);assert(t.phase==0&&!t.level);for(unsigned i=0;i<23684;i++)assert(!gx_pcm_timer_tick(&t,0,0x20));assert(gx_pcm_timer_tick(&t,0,0x20));
   return 0;
  }
  '''
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'timer.c').write_text(source)
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'timer.c'),'-lm','-o',str(p/'timer.exe')],capture_output=True,env=ENV)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'timer.exe')],capture_output=True,env=ENV,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_tile_ram_pages_mirrors_and_external_scroll_page(self):
  source=r'''
  #include <assert.h>
  #include "gx_tilemem.h"
  static GXTileMem s;
  int main(void){
   for(unsigned p=0;p<16;p++){gx_tile_reg(&s,0x33,((p&12)<<1)|(p&3));assert(gx_tile_page(&s)==p);gx_tile_write(&s,0xda0003,0x80+p);}
   for(unsigned p=0;p<16;p++){gx_tile_reg(&s,0x33,((p&12)<<1)|(p&3));assert(gx_tile_read(&s,0xda2003)==0x80+p);assert(gx_tile_read(&s,0xda0002)==0);}
   gx_tile_reg(&s,1,2);assert(gx_tile_page(&s)==16);gx_tile_write(&s,0xda2003,0x55);
   gx_tile_reg(&s,0x33,0);assert(gx_tile_page(&s)==16&&gx_tile_read(&s,0xda0003)==0x55);
   gx_tile_reg(&s,1,0);assert(gx_tile_page(&s)==0&&gx_tile_read(&s,0xda0003)==0x80);
   return 0;
  }
  '''
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'tile.c').write_text(source)
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'tile.c'),'-lm','-o',str(p/'tile.exe')],capture_output=True,env=ENV)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'tile.exe')],capture_output=True,env=ENV,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def build_run(self,main,sound,handler=None,main_handler=None):
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder)
   for cpu,program,sp in [('main',main,0xc20000),('sound',sound,0x103e00)]:
    image=bytearray(0x800000);struct.pack_into('>II',image,0,sp,0x100);image[0x100:0x100+len(program)]=program;seeds=[0x100]
    if cpu=='sound' and handler:
     struct.pack_into('>I',image,25*4,0x300);image[0x300:0x300+len(handler)]=handler;seeds.append(0x300)
    if cpu=='main' and main_handler:
     struct.pack_into('>I',image,28*4,0x300);image[0x300:0x300+len(main_handler)]=main_handler;seeds.append(0x300)
    t=GX020(image,cpu);t.collect(seeds);self.assertFalse(t.unsupported,t.unsupported);t.emit_integrated(p/(cpu+'.c'));(p/(cpu+'.bin')).write_bytes(image)
   (p/'dsp.c').write_text(translate([0]*256)[0])
   (p/'samples.bin').write_bytes(bytes(0x400000));exe=p/'cooperative.exe'
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-unused-function','-I',str(ROOT/'src'),str(p/'main.c'),str(p/'sound.c'),str(p/'dsp.c'),str(ROOT/'src/gx_scheduler.c'),'-lm','-o',str(exe)],capture_output=True,env=ENV)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(exe),str(p/'main.bin'),str(p/'sound.bin'),str(p/'samples.bin'),'3000'],env=ENV,capture_output=True,text=True,timeout=10)
   self.assertEqual(run.returncode,0,run.stdout+run.stderr);return run.stdout
 def test_two_native_cpus_exchange_reply(self):
  m=Asm();m.emit('13fc004000d58001 13fc005500d52000');m.label('poll');m.emit('103900d52000 0c0000aa');m.branch('6600','poll');m.label('done');m.emit('60fe')
  s=Asm();s.label('poll');s.emit('123900400001 0c010055');s.branch('6600','poll');s.emit('13fc00aa00400001');s.label('done');s.emit('60fe')
  log=self.build_run(m.finish(),s.finish())
  self.assertIn('cpu=sound access=R reg=0 value=55',log);self.assertIn('cpu=main access=R reg=0 value=aa',log)
  self.assertIn(f'main_pc={m.labels["done"]:08x}',log)
 def test_irq_wakes_stopped_sound_cpu_and_rte_returns(self):
  m=Asm();m.emit('13fc004000d58001');m.label('poll');m.emit('103900d52002 0c000011');m.branch('6600','poll');m.emit('4e71 '*24);m.emit('13fc000100d5200e');m.label('reply');m.emit('103900d52000 0c0000aa');m.branch('6600','reply');m.label('done');m.emit('60fe')
  s=Asm();s.emit('46fc2000 13fc000100400009 13fc001100400003 4e722000 13fc00bb00400003');s.label('done');s.emit('60fe')
  handler=bytes.fromhex('13fc000000400009 13fc00aa00400001 4e73')
  log=self.build_run(m.finish(),s.finish(),handler)
  self.assertIn('GX_IRQ main=0 sound=1 stop_waits=0/1',log)
  self.assertIn(f'sound_pc={s.labels["done"]:08x}',log);self.assertIn(f'main_pc={m.labels["done"]:08x}',log)
 def test_second_sound_reset_restarts_vector_and_preserves_ram(self):
  m=Asm();m.emit('13fc004000d58001');m.label('first');m.emit('103900d52000 0c000011');m.branch('6600','first')
  m.emit('13fc000000d58001 4e71 4e71 13fc004000d58001');m.label('second');m.emit('103900d52000 0c000022');m.branch('6600','second');m.label('done');m.emit('60fe')
  s=Asm();s.emit('103900100010 5200 13c000100010 0c000001');s.branch('6600','second');s.emit('13fc001100400001');s.branch('6000','done');s.label('second');s.emit('13fc002200400001');s.label('done');s.emit('60fe')
  log=self.build_run(m.finish(),s.finish())
  self.assertIn('releases=2 resets=1',log);self.assertIn('cpu=main access=R reg=0 value=22',log);self.assertIn(f'main_pc={m.labels["done"]:08x}',log)
 def test_type4_copy_completion_irq_wakes_main_stop_and_rte(self):
  m=Asm();m.emit('23fc1122334400c01000 13fc001000d56001 33fc0a5600cc0004 23fc0200000000cc0000 23fc0000000000cc0000 4e722000')
  m.emit('203900c01400 0c8011223344');m.branch('6600','fail');m.emit('103900d5a003 02000008');m.branch('6600','fail');m.branch('6000','done');m.label('fail');m.emit('60fe');m.label('done');m.emit('60fe')
  sound=bytes.fromhex('60fe');handler=bytes.fromhex('13fc00aa00d52004 4e73')
  log=self.build_run(m.finish(),sound,main_handler=handler)
  self.assertIn('GX_PROTECTION_DONE opcode=0a56',log);self.assertIn('GX_IRQ main=1 sound=0 stop_waits=1/0',log);self.assertIn(f'main_pc={m.labels["done"]:08x}',log)
 def test_eeprom_and_dsp_host_protocols(self):
  source=r'''
  #include <assert.h>
  #include "eeprom93c46.h"
  #include "tms57002_loader.h"
  static void bit(GX93C46 *e,unsigned b){gx_ee_pins(e,2|b);gx_ee_pins(e,6|b);gx_ee_pins(e,2|b);}
  static void command(GX93C46 *e,unsigned v){gx_ee_pins(e,0);gx_ee_pins(e,2);bit(e,1);for(int i=7;i>=0;i--)bit(e,(v>>i)&1);}
  static void word(GX93C46 *e,unsigned v){for(int i=15;i>=0;i--)bit(e,(v>>i)&1);}
  int main(void){
   GX93C46 e;gx_ee_init(&e);command(&e,0x43);word(&e,0x1234);gx_ee_pins(&e,0);assert(e.words[3]==0xffff&&e.blocked==1);
   command(&e,0x30);gx_ee_pins(&e,0);command(&e,0x43);word(&e,0x1234);gx_ee_pins(&e,0);assert(e.words[3]==0x1234&&e.writes==1);
   gx_ee_pins(&e,2);assert(!gx_ee_do(&e));while(e.busy)gx_ee_clock(&e);gx_ee_pins(&e,0);
   command(&e,0x83);assert(gx_ee_do(&e)==0);unsigned value=0;for(int i=0;i<16;i++){bit(&e,0);value=(value<<1)|gx_ee_do(&e);}assert(value==0x1234);
   e.words[4]=0xabcd;value=0;for(int i=0;i<16;i++){bit(&e,0);value=(value<<1)|gx_ee_do(&e);}assert(value==0xabcd);gx_ee_pins(&e,0);
   command(&e,0x00);gx_ee_pins(&e,0);command(&e,0xc3);gx_ee_pins(&e,0);assert(e.words[3]==0x1234&&e.blocked==2);
   GXDSP d;gx_dsp_init(&d);gx_dsp_control(&d,0xec);gx_dsp_control(&d,0xe8);gx_dsp_control(&d,0xf8);
   unsigned bytes[]={1,2,3,4,5,6,0xa1,0xb2,0xc3};for(unsigned i=0;i<9;i++)assert(gx_dsp_byte(&d,(uint8_t)bytes[i]));
   assert(d.st0==0x010203&&d.st1==0x040506&&d.program[0]==0xa1b2c3&&d.program_words==1);
   gx_dsp_control(&d,0xfc);assert(gx_dsp_status(&d)==7);gx_dsp_control(&d,0xf0);
   gx_dsp_byte(&d,0x12);gx_dsp_byte(&d,0x34);gx_dsp_byte(&d,0x56);gx_dsp_byte(&d,0x78);assert(d.coeff[0]==0x12345678&&d.coeff_words==1);
   gx_dsp_control(&d,0xf4);assert(gx_dsp_byte(&d,0x33));for(unsigned i=0;i<4;i++)assert(gx_dsp_byte(&d,0x11+i));assert(d.sa==0x33&&d.update_head==1&&d.update[0]==0x11121314);assert(!(gx_dsp_status(&d)&1));
   gx_dsp_init(&d);gx_dsp_control(&d,0xf8);for(unsigned i=0;i<6+256*3;i++)assert(gx_dsp_byte(&d,0));assert(d.pc==0&&d.program_words==256);
   return 0;
  }
  '''
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'protocol.c').write_text(source)
   subprocess.run([str(CC),'-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'protocol.c'),'-lm','-o',str(p/'protocol.exe')],capture_output=True,check=True,env=ENV)
   run=subprocess.run([str(p/'protocol.exe')],env=ENV,capture_output=True,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
if __name__=='__main__':unittest.main(verbosity=2)
