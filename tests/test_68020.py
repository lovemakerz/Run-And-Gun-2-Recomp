"""Executable checks for the new 68020 paths; fixture programs contain no game ROM."""
import json, os, re, struct, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'src'))
from translate_gx import GX020
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
class CPU020(unittest.TestCase):
 def test_long_division_signed_unsigned_remainder_and_overlap(self):
  for ext,x,y,lo,rem in [('0001',13,5,2,3),('0801',0xfffffff3,5,0xfffffffe,0xfffffffd),('0800',13,5,2,None),('0801',13,0xfffffffb,0xfffffffe,3)]:
   with self.subTest(ext=ext,x=x,y=y):
    r=self.execute(f'203c{x:08x} 263c{y:08x} 4c43{ext} 60fe');self.assertEqual(r['d0'],lo)
    if rem is not None:self.assertEqual(r['d1'],rem)
 def test_long_division_64bit_overflow_and_host_minimum(self):
  cases=[('0401',0,1,2,0x80000000,0),('0c01',0xfffffff3,0xffffffff,5,0xfffffffe,0xfffffffd),('0401',4,3,2,4,3),('0c01',0,0x80000000,0xffffffff,0,0x80000000)]
  for ext,lo,hi,div,q,rem in cases:
   with self.subTest(ext=ext,lo=lo,hi=hi):
    r=self.execute(f'203c{lo:08x} 223c{hi:08x} 263c{div:08x} 4c43{ext} 60fe');self.assertEqual((r['d0'],r['d1']),(q,rem));self.assertEqual(bool(r['sr']&2),hi==3 or hi==0x80000000)
 def test_long_division_zero_uses_real_exception_frame_and_rte(self):
  r=self.execute('7001 7600 4c430001 60fe',{0x14:'00000200',0x200:'7405 4e73'});self.assertEqual((r['d0'],r['d2'],r['a7']),(1,5,0xc20000))
 def test_callback_in_mapped_auxiliary_ROM_returns_to_program(self):
  r=self.execute('23fc004aa49000c00000 207900c00000 4e90 7203 60fe',{0x4aa490:'4e75'});self.assertEqual(r['d1'],3)
 def test_long_multiply_signed_unsigned_width_and_overflow(self):
  cases=[('0000',0xffffffff,2,0xfffffffe,None,0x1a),('0800',0xffffffff,2,0xfffffffe,None,0x18),('0800',0x7fffffff,2,0xfffffffe,None,0x1a),('0401',0xffffffff,0xffffffff,1,0xfffffffe,0x18),('0c01',0x80000000,2,0,0xffffffff,0x18),('0401',0,1234,0,0,0x14)]
  for ext,x,y,lo,hi,flags in cases:
   with self.subTest(ext=ext,x=x,y=y):
    r=self.execute(f'7410 44c2 203c{x:08x} 263c{y:08x} 4c03{ext} 60fe');self.assertEqual(r['d0'],lo);self.assertEqual(r['sr']&31,flags)
    if hi is not None:self.assertEqual(r['d1'],hi)
 def test_long_multiply_memory_postincrement_and_cpu_boundary(self):
  r=self.execute('207c00c00000 20bc00000007 7006 4c180800 60fe');self.assertEqual(r['d0'],42);self.assertEqual(r['a0'],0xc00004)
  image=bytearray(0x800000);image[0x100:0x104]=bytes.fromhex('4c000000');t=GX020(image,'sound');t.collect([0x100]);self.assertIn('not a 68000',t.unsupported[0x100])
 def test_68000_ff_branch_is_not_decoded_as_68020_long_displacement(self):
  image=bytearray(0x800000);image[0x100:0x106]=bytes.fromhex('60ffdeadbeef');t=GX020(image,'sound');t.collect([0x100]);self.assertIn('68000 odd branch',t.unsupported[0x100]);self.assertFalse(t.blocks)
 def test_offline_program_pointer_discovery_collects_callback_in_data(self):
  image=bytearray(0x800000);image[0x118:0x11a]=bytes.fromhex('4e75');struct.pack_into('>I',image,0x180,0x118)
  t=GX020(image);targets=t.discover_program_pointers([(0x100,0x200)],0x100,0x200);self.assertEqual(targets,[0x118]);t.collect(targets);self.assertIn(0x118,t.blocks);self.assertFalse(t.unsupported);self.assertEqual(t.label(-2),'Lfffffffe')
 def test_pc_indexed_call_table_after_return_sequence(self):
  r=self.execute('61000008 60fe 4e71 4e71 7004 207b0008 4e90 4e71 4e75 0000011e 00000122 7201 4e75 7202 4e75');self.assertEqual(r['d1'],2)
 def test_pc_relative_callback_address_is_collected(self):
  r=self.execute('41fa0006 4ed0 4e71 7202 60fe');self.assertEqual(r['d1'],2)
 def test_pc_indexed_call_table_resolves_targets_and_returns(self):
  r=self.execute('61000008 60fe 4e71 4e71 7004 207b0006 4e90 4e75 0000011c 00000120 7201 4e75 7202 4e75');self.assertEqual(r['d1'],2)
 def test_callback_constant_stored_in_ram_is_compiled_before_indirect_jump(self):
  r=self.execute('23fc0000011800c00000 207900c00000 4ed0 4e71 4e71 4e71 7202 60fe');self.assertEqual(r['d1'],2)
 def test_pc_indexed_function_table_resolves_both_targets_statically(self):
  r=self.execute('7004 207b0004 4ed0 00000110 00000114 7201 60fe 7202 60fe');self.assertEqual(r['d1'],2)
 def execute(self,hexcode,extra=None):
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);rom=bytearray(0x800000);struct.pack_into('>II',rom,0,0xc20000,0x100)
   code=bytes.fromhex(hexcode);rom[0x100:0x100+len(code)]=code
   for address,data in (extra or {}).items():rom[address:address+len(bytes.fromhex(data))]=bytes.fromhex(data)
   t=GX020(rom);t.collect([0x100]+[address for address in (extra or {}) if address>=0x100]);self.assertFalse(t.unsupported,t.unsupported);t.emit(p/'gx_generated.c');(p/'image.bin').write_bytes(rom)
   build=subprocess.run([str(CC),'-std=c11','-O1','-I',str(ROOT/'src'),str(p/'gx_generated.c'),'-o',str(p/'cpu.exe')],capture_output=True,env=ENV)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'))
   run=subprocess.run([str(p/'cpu.exe'),str(p/'image.bin'),'24'],capture_output=True,text=True,env=ENV,timeout=10)
   self.assertEqual(run.returncode,0,run.stdout+run.stderr)
   return {k:int(v,16) for k,v in re.findall(r'\b(sr|d[0-7]|a[0-7])=([0-9a-f]+)',run.stdout)}
 def test_32_bit_branch(self):
  r=self.execute('7001 60ff00000008 7255 4e71 7403 60fe');self.assertEqual((r['d0'],r['d1'],r['d2']),(1,0,3))
 def test_scaled_brief_index(self):
  r=self.execute('207c00c00000 7203 21bc123456781c0c 24301c0c 60fe');self.assertEqual(r['d2'],0x12345678)
 def test_full_base_and_index_suppression(self):
  r=self.execute('207c00c00100 23fccafebabe00c00080 263001f000c00080 60fe');self.assertEqual(r['d3'],0xcafebabe)
 def test_full_preindexed_memory_indirect(self):
  r=self.execute('207c00c00000 7203 23fc00c0008000c0004c 23fcabcdef1200c0008c 28301d220040000c 60fe');self.assertEqual(r['d4'],0xabcdef12)
 def test_full_postindexed_memory_indirect(self):
  r=self.execute('207c00c00000 7203 23fc00c0008000c00040 23fc9876543200c00098 2a301d260040000c 60fe');self.assertEqual(r['d5'],0x98765432)
 def test_68020_unaligned_long(self):
  r=self.execute('23fc7654321000c00081 243900c00081 60fe');self.assertEqual(r['d2'],0x76543210)
 def test_extb_sign_extends(self):
  r=self.execute('203c12345680 49c0 60fe');self.assertEqual(r['d0'],0xffffff80);self.assertEqual(r['sr']&15,8)
 def test_movec_vbr_roundtrip(self):
  r=self.execute('203c00200000 4e7b0801 4e7a1801 60fe');self.assertEqual(r['d1'],0x200000)
 def test_movem_020_predecrement_stores_decremented_base(self):
  r=self.execute('48e70001 2017 60fe');self.assertEqual(r['d0'],0xc1fffc)
 def test_mailbox_handshake_and_interrupt_ack(self):
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);src=p/'test.c';src.write_text('#include "k056800_native.h"\n#include <assert.h>\nint main(void){GXMirac m;gx_mirac_reset(&m);gx_mirac_host_write(&m,2,0xa5);assert(gx_mirac_sound_read(&m,2)==0xa5);gx_mirac_sound_write(&m,0,0xc0);assert(gx_mirac_host_read(&m,0)==0xc0);gx_mirac_host_write(&m,7,1);assert(!m.pending);gx_mirac_sound_write(&m,4,1);gx_mirac_host_write(&m,7,1);assert(m.pending);gx_mirac_sound_write(&m,4,0);assert(!m.pending&&!m.enabled);return 0;}')
   subprocess.run([str(CC),'-std=c11','-O2','-I',str(ROOT/'src'),str(src),'-o',str(p/'test.exe')],check=True,capture_output=True,env=ENV)
   subprocess.run([str(p/'test.exe')],check=True,env=ENV)
if __name__=='__main__':unittest.main(verbosity=2)
