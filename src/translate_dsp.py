"""Compile a fixed TMS57002 program into native C, fail closed on unknown operations.
No run-time instruction decoding, emulator or JIT is generated.
"""
import argparse,collections,hashlib,json,struct
from pathlib import Path
def translate(words,name='gx_dsp_native_step',guard=True):
    if len(words)!=256 or any(w<0 or w>0xffffff for w in words):raise ValueError('Expected 256 valid 24-bit words')
    out=['#include "dsp_runtime.h"',f'int {name}(GXDSP *s){{','if(s->idle||s->pload||!(s->control&0x10))return 0;']
    if guard:
        out.append('if(s->code_checked!=s->code_revision){')
        for pc,word in enumerate(words):out.append(f'if(s->program[{pc}]!=0x{word:06x}u)return -2;')
        out+=['s->code_checked=s->code_revision;}']
    out+=['if(s->error)return -3;','if(s->observe)s->observe(s);','if(s->external_phase==1)gx_xm_step_read(s);else if(s->external_phase==2)gx_xm_step_write(s);','s->macc_read=s->macc_write;s->macc_write=s->macc;','switch(s->pc){']
    counts=collections.Counter()
    for pc,word in enumerate(words):
        c1=word>>18;c2=(word>>11)&127;immediate=word&255;used=set();body=[];pre=[];post=[];next_pc=(pc+1)&255
        def mode(typ):return bool(word&0x100) if bool(word&0x400)==(typ=='c') else False
        def addr(typ):
            used.add(typ)
            return f'gx_dsp_{"data" if typ=="d" else "coeff"}(s,{immediate},{int(mode(typ))})'
        def wd(value):
            used.add('d');return f'gx_dsp_data_write(s,{immediate},{int(mode("d"))},{value});'
        def wc(value):
            used.add('c');return f's->coeff[({immediate if mode("c") else "s->ca"})&255]={value};'
        if c1==63:
            if c2==0x18:body=[f's->ca={immediate};'];counts['lcak']+=1
            elif c2==8:body=['s->idle=1;'];counts['idle']+=1
            elif c2==0x48:next_pc=immediate;counts['b']+=1
            elif c2==0x60:next_pc=f'(s->aacc?{immediate}:{next_pc})';counts['bnz']+=1
            elif c2==0x10:body=[f's->repeat_next={immediate};'];counts['rptk']+=1
            elif c2==0:pass
            else:raise ValueError(f'Unsupported category 3 at {pc}: {c2:x}')
        else:
            if c2 in range(0x10,0x14):pre.append(wd(f's->si[{c2-0x10}]'));counts['dis']+=1
            elif c2 in range(0x20,0x24):pre.append(f's->so[{c2-0x20}]=(uint32_t)((uint64_t)gx_dsp_output(s)>>24)&0xffffff;');counts['domh']+=1
            elif c2==3:pre.append(wd('(uint32_t)((uint64_t)gx_dsp_output(s)>>24)&0xffffff'));counts['smhd']+=1
            elif c2==15:pre.append(wd('s->xrd'));counts['srbd']+=1
            elif c2==1:pre.append(wc('gx_dsp_acc_out(s)'));counts['sacc']+=1
            elif c2==2:pre.append(wd('gx_dsp_acc_out(s)>>8'));counts['sacd']+=1
            elif c2==0x31:pre.append(f'if(!s->host_pending){{s->host_value={addr("c")};s->index=0;s->host_pending=1;}}');counts['lpc']+=1
            elif c2==14:counts['ref']+=1
            elif 0x48<=c2<=0x4b:post.append(f's->st1=(s->st1&~0xc0000u)|({c2-0x48}u<<18);');counts['scrm']+=1
            elif 0x68<=c2<=0x6f:post.append(f's->st1=(s->st1&~0x38000u)|({c2-0x68}u<<15);');counts['rnd']+=1
            elif 0x60<=c2<=0x63:post.append(f's->st1=(s->st1&~0x1800u)|({c2-0x60}u<<11);');counts['sfmo']+=1
            elif c2:raise ValueError(f'Unsupported category 2 at {pc}: {c2:x}')
            if c1 in (0x21,0x24):
                dv=addr('d');cv=addr('c')
                body += [f'{{uint32_t dv={dv}&0xffffff;int32_t dd=(int32_t)(dv|(dv&0x800000?0xff000000u:0));uint32_t cc={cv};s->creg=cc;int64_t product=(int64_t)(int32_t)cc*dd;s->macc='+('gx_dsp_ml(s)+' if c1==0x24 else '')+'(product>>7);}'];counts['mac' if c1==0x24 else 'mpy']+=1
            elif c1==0x31:body.append(f's->macc_write=s->macc=(int64_t)(int32_t)({addr("d")}<<8)*65536;');counts['lmhd']+=1
            elif c1==0x35:body.append('s->macc=(int64_t)(((uint64_t)s->macc&UINT64_C(0x8000000000000))|((uint64_t)(s->macc>>1)&UINT64_C(0x7ffffffffffff)));');counts['sfmr']+=1
            elif c1==0x39:body.append(f'if(!s->external_phase){{s->xoa={addr("c")};gx_xm_init(s);s->external_phase=1;}}');counts['rde']+=1
            elif c1==0x38:body.append(f'if(!s->external_phase){{s->xwr={addr("d")};s->xoa={addr("c")};gx_xm_init(s);s->external_phase=2;}}');counts['wre']+=1
            elif c1==0x12:body.append(f's->aacc={addr("c")};');counts['lacc']+=1
            elif c1==0x11:body.append(f's->aacc=gx_dsp_input_scale(s,{addr("d")}<<8);');counts['lacd']+=1
            elif c1==0x18:body.append(f's->aacc|={addr("c")};');counts['or']+=1
            elif c1==0x15:body.append(f's->aacc&={addr("c")};');counts['and']+=1
            elif c1==0x0a:body.append(f'gx_dsp_acc_write(s,(int64_t)(int32_t){addr("c")}-(int64_t)(int32_t)gx_dsp_acc_out(s));');counts['sub']+=1
            elif c1==0x04:body.append(f'gx_dsp_acc_write(s,(int64_t)(int32_t){addr("c")}+(int64_t)(int32_t)gx_dsp_acc_out(s));');counts['add']+=1
            elif c1:raise ValueError(f'Unsupported category 1 at {pc}: {c1:x}')
        inc=[]
        for typ in sorted(used):
            selected=bool(word&0x400)==(typ=='c')
            increment=bool(word&0x80) and not(word&0x100) if selected else bool(word&0x200)
            if increment:inc.append(f's->{"ca" if typ=="c" else "id"}=(s->{"ca" if typ=="c" else "id"}+1)&255;')
        out.append(f'case {pc}:{{'+''.join(pre+body+post+inc)+f'return gx_dsp_finish(s,{next_pc});}}')
    out+=['default:return -1;}}']
    return '\n'.join(out)+'\n',dict(counts)

def translate_many(programs):
    output=[];reports=[]
    for i,words in enumerate(programs):
        source,counts=translate(words,f'gx_dsp_program_{i}',False);output.append(source);reports.append(counts)
    output+=['int gx_dsp_native_step(GXDSP *s){','if(s->idle||s->pload||!(s->control&0x10))return 0;','if(s->code_checked!=s->code_revision){int variant=-1;']
    for i,words in enumerate(programs):
        output.append(f'{{static const uint32_t expected[256]={{'+','.join(f'0x{x:06x}u' for x in words)+f'}};if(!memcmp(s->program,expected,sizeof expected))variant={i};}}')
    output+=['if(variant<0){return -2;}s->code_variant=(unsigned)variant;s->code_checked=s->code_revision;}','switch(s->code_variant){']
    output += [f'case {i}:return gx_dsp_program_{i}(s);' for i in range(len(programs))]
    output+=['default:return -2;}}']
    return '\n'.join(output)+'\n',reports
def main():
    p=argparse.ArgumentParser();p.add_argument('--program',type=Path,required=True,action='append');p.add_argument('--out',type=Path,required=True);a=p.parse_args();raw=[x.read_bytes() for x in a.program]
    if any(len(x)!=1024 for x in raw):raise ValueError('Expected 256 little-endian 32-bit DSP program words')
    programs=[struct.unpack('<256I',x) for x in raw];source,counts=translate_many(programs);a.out.mkdir(parents=True,exist_ok=True);(a.out/'dsp_generated.c').write_text(source)
    (a.out/'dsp_translation.json').write_text(json.dumps({'version':'1.0.0-dev','program_sha256':[hashlib.sha256(x).hexdigest() for x in raw],'translated_addresses_per_variant':256,'operation_counts':counts,'interpreter_fallback':False,'JIT':False},indent=2));print(f'DSP: {len(programs)} programs statically compiled')
if __name__=='__main__':main()
