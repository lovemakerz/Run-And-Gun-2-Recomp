"""Synthetic native DSP execution, independent of game or BIOS bytes."""
import os, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'src'))
from translate_dsp import translate, translate_many
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))

class DSPTests(unittest.TestCase):
 def test_pcm_four_inputs_reach_native_DSP_outputs(self):
  words=[]
  for ch in range(4):words += [((0x10+ch)<<11)|0x100|ch,(0x31<<18)|0x100|ch,0,0,(0x20+ch)<<11]
  words += [0xfc4000]
  self.run_native(words,r'''
   static PCM pcm[2];static GXPCMSerial mix;uint8_t rom[256]={0};float dry[4],speaker[2];gx_pcm_serial_init(&mix);
   for(unsigned chip=0;chip<2;chip++){pcm[chip].reg[0x22f]=1;pcm[chip].reg[0x22c]=1;pcm[chip].reg[2]=1;pcm[chip].reg[5]=chip?0x81:0x8f;pcm[chip].reg[12]=chip;}
   rom[1]=64;rom[2]=192;s.st0=8;assert(gx_pcm_serial_frame(&mix,pcm,rom,sizeof rom,&s,dry));
   assert(s.si[0]==0x80000&&s.si[1]==0&&s.si[2]==0&&s.si[3]==0xf80000);
   while(!s.idle){assert(s.steps<32);assert(gx_dsp_native_step(&s)==1);}
   assert(!memcmp(s.si,s.so,sizeof s.si));gx_pcm_speaker(dry,&s,speaker);assert(fabs(speaker[0]-0.14375f)<0.000001&&fabs(speaker[1]+0.14375f)<0.000001);
  ''')
 def test_logic_coefficient_data_store_subtract_and_conditional_branch(self):
  self.run_native([0x480500,0x600501,0x540502,0x000d03,0x001104,0x280504,0xff0008,0x480508,0xfc4000],r'''
   s.coeff[0]=0x10000000;s.coeff[1]=0x02000000;s.coeff[2]=0xff000000;s.coeff[4]=0x13000000;s.coeff[8]=0xdeadbeef;
   while(!s.idle){assert(s.steps<12);assert(gx_dsp_native_step(&s)==1);}
   assert(s.coeff[3]==0x12000000&&s.dmem0[4]==0x120000&&s.aacc==0x01000000&&s.steps==8);
   s.st1=2;assert(gx_dsp_input_scale(&s,0x80000000)==0xc0000000);s.st1=4;s.aacc=0x123456;assert(gx_dsp_acc_out(&s)==0x91a2b00);
   s.st1=8;gx_dsp_acc_write(&s,INT64_C(2147483648));assert(s.aacc==0x7fffffff&&(s.st1&1));
  ''')
 def test_repeat_runs_next_instruction_three_times_and_branch_skips(self):
  self.run_native([0xfc8002,0x480480,0xfe4004,0x480509,0xfc4000],r'''
   s.coeff[0]=11;s.coeff[1]=22;s.coeff[2]=33;
   while(!s.idle){assert(s.steps<10);assert(gx_dsp_native_step(&s)==1);}
   assert(s.aacc==33&&s.ca==3&&s.steps==6&&!s.repeat);
  ''')
 def test_host_result_byte_order_busy_preservation_and_clear(self):
  self.run_native([0x018d00,0x018d01,0xfc4000],r'''
   s.coeff[0]=0xa1b2c3d4;s.coeff[1]=0xffffffff;
   assert(gx_dsp_native_step(&s)==1&&!(gx_dsp_status(&s)&4));
   assert(gx_dsp_host_read(&s)==0xa1&&gx_dsp_host_read(&s)==0xb2);
   assert(gx_dsp_native_step(&s)==1&&s.index==2&&s.host_value==0xa1b2c3d4);
   assert(gx_dsp_host_read(&s)==0xc3&&gx_dsp_host_read(&s)==0xd4);
   assert((gx_dsp_status(&s)&4)&&gx_dsp_host_read(&s)==0xff);
  ''')
 def test_static_variants_switch_only_on_full_program_match(self):
  self.run_native([0x480500,0xfc4000],r'''
   s.coeff[0]=11;s.coeff[1]=22;
   assert(gx_dsp_native_step(&s)==1&&s.aacc==11&&s.code_variant==0);
   s.program[0]=0x480501;s.code_revision++;s.pc=0;
   assert(gx_dsp_native_step(&s)==1&&s.aacc==22&&s.code_variant==1);
   s.program[200]=1;s.code_revision++;s.pc=0;
   assert(gx_dsp_native_step(&s)==-2&&s.steps==2);
  ''',variants=[[0x480501,0xfc4000]])
 def run_native(self,words,body,variants=None):
  words=words+[0]*(256-len(words))
  source=translate(words)[0] if variants is None else translate_many([words]+[x+[0]*(256-len(x)) for x in variants])[0]
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder)
   (p/'dsp.c').write_text(source)
   initial=','.join(hex(x) for x in words)
   (p/'test.c').write_text('#include <assert.h>\n#include "dsp_runtime.h"\n#include "gx_pcm_serial.h"\nstatic GXDSP s;\nint main(void){uint32_t program[256]={'+initial+'};gx_dsp_init(&s);memcpy(s.program,program,sizeof program);s.control=0xfc;s.idle=0;s.code_revision=1;'+body+'return 0;}')
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'dsp.c'),str(p/'test.c'),'-lm','-o',str(p/'test.exe')],capture_output=True,env=ENV)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'test.exe')],capture_output=True,env=ENV,timeout=10)
   self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_multiplier_pipeline_idle_and_static_program_guard(self):
  self.run_native([0x840507,0x00190a,0x00190b,0xfc4000],r'''
   s.coeff[7]=0x40000000;s.dmem0[0]=0x100000;
   assert(gx_dsp_native_step(&s)==1&&s.macc==INT64_C(8796093022208));
   assert(gx_dsp_native_step(&s)==1&&s.dmem0[10]==0);
   assert(gx_dsp_native_step(&s)==1&&s.dmem0[11]==0x80000);
   assert(gx_dsp_native_step(&s)==1&&s.idle&&s.steps==4);
   assert(gx_dsp_native_step(&s)==0);
   s.program[0]^=1;s.code_revision++;s.idle=0;s.pc=0;
   assert(gx_dsp_native_step(&s)==-2&&s.steps==4);
  ''')
 def test_external_serialization_rounding_saturation_and_coefficient_queue(self):
  self.run_native([0xfc4000],r'''
   s.st0=0x1c000;s.xoa=4;gx_xm_init(&s);assert(s.xm_adr==16);
   s.external[16]=0x12;s.external[17]=0x34;s.external[18]=0x56;s.external_phase=1;
   gx_xm_step_read(&s);assert(s.external_phase==1);gx_xm_step_read(&s);gx_xm_step_read(&s);
   assert(s.external_phase==0&&s.xrd==0x123456);
   s.xoa=8;gx_xm_init(&s);s.xwr=0xaabbcc;s.external_phase=2;
   gx_xm_step_write(&s);gx_xm_step_write(&s);gx_xm_step_write(&s);
   assert(s.external[32]==0xaa&&s.external[33]==0xbb&&s.external[34]==0xcc&&!s.external_phase);
   s.st1=0;s.macc_read=(INT64_C(1)<<24)+0x8000;assert(gx_dsp_output(&s)==s.macc_read);
   s.st1=1<<15;assert(gx_dsp_output(&s)==(INT64_C(1)<<24)+0x10000);
   s.st1=ST1_MOVM;s.macc_read=INT64_C(0x1000000000000);assert(gx_dsp_output(&s)==INT64_C(0x7fffffffffff));assert(s.st1&ST1_MOV);
   s.st1=0;s.coeff[3]=0x11223344;gx_dsp_control(&s,0xf4);
   unsigned bytes[]={3,0x89,0xab,0xcd,0xef};for(unsigned i=0;i<5;i++)assert(gx_dsp_byte(&s,bytes[i]));
   assert(!(gx_dsp_status(&s)&1));assert(gx_dsp_coeff(&s,2,1)==s.coeff[2]);
   assert(gx_dsp_coeff(&s,3,1)==0x89abcdef&&s.coeff[3]==0x89abcdef&&(gx_dsp_status(&s)&1));
   s.st1=ST1_MOV|ST1_AOV;s.ba0=0;s.ba1=255;s.xba=0;s.st0=0;gx_dsp_sync(&s);
   assert(s.ba0==255&&s.ba1==0&&s.xba==0x7ffff&&!(s.st1&(ST1_MOV|ST1_AOV)));
  ''')
 def test_unknown_operations_fail_at_translation(self):
  with self.assertRaises(ValueError):translate([0xf80000]+[0]*255)

if __name__=='__main__':unittest.main(verbosity=2)
