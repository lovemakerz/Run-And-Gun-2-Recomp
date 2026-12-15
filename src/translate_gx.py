"""Static 68EC020 translation derived from the inspected Run and Gun V104.
No CPU interpreter, JIT, ROM opcode dispatch or MAME execution is embedded.
Unknown instructions and unmodelled device reads stop explicitly.
"""
import argparse, collections, hashlib, json, os, re, struct, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'v104'))
sys.path.insert(0,str(ROOT/'src'))
from compat68000 import M68
from native_v004 import Unsupported
from base68020 import Unsupported as BaseUnsupported
from cpu_timing import BASE_68000_CYCLES

class GX020(M68):
    def __init__(self,rom,cpu='main'):
        super().__init__(rom);self.todo=collections.deque();self.queued=set();self.dynamic=[];self.cpu=cpu;self.jump_tables=[];self.constant_targets=set()
    def enqueue(self,p):
        executable=(0<=p<0x40000) if self.cpu=='sound' else (0<=p<0x20000 or 0x200000<=p<0x300000 or 0x400000<=p<0x600000)
        if p%2==0 and executable and p not in self.queued:
            self.todo.append(p);self.queued.add(p)
    def label(self,p):
        p&=0xffffffff;self.enqueue(p);return f'L{p:06x}'
    def discover_program_pointers(self,regions,target_start,target_end):
        candidates=set()
        for start,end in regions:
            for offset in range(start,min(end,len(self.rom))-3,2):
                target=self.l(offset)
                if target_start<=target<target_end and not(target&1):candidates.add(target)
        return sorted(candidates)
    def address(self,p,mode,reg):
        if mode==2:return f'a[{reg}]',p
        if mode==5:return f'(a[{reg}]+(uint32_t)(int32_t)({self.s(p)}))',p+2
        if mode==7 and reg==0:return f'0x{self.s(p)&0xffffffff:x}u',p+2
        if mode==7 and reg==1:return f'0x{self.l(p):x}u',p+4
        if mode==7 and reg==2:return f'0x{(p+self.s(p))&0xffffffff:x}u',p+2
        if mode==6 or mode==7 and reg==3:
            base=f'a[{reg}]' if mode==6 else f'0x{p:x}u';ext=self.w(p);q=p+2
            idx=f'{"a" if ext&0x8000 else "d"}[{(ext>>12)&7}]'
            if not ext&0x800:idx=f'(uint32_t)(int32_t)(int16_t){idx}'
            idx=f'({idx}<<{(ext>>9)&3})'
            if not ext&0x100:
                disp=ext&255;disp=disp if disp<128 else disp-256
                return f'({base}+{idx}+(uint32_t)(int32_t)({disp}))',q
            if ext&8 or (ext>>4)&3==0:raise Unsupported('reserved full extension')
            bd=(ext>>4)&3;disp=0
            if bd==2:disp=self.s(q);q+=2
            if bd==3:disp=int.from_bytes(self.rom[q:q+4],'big',signed=True);q+=4
            if ext&0x80:base='0u'
            if ext&0x40:idx='0u'
            indirect=ext&7;outer=0
            if indirect==4:raise Unsupported('reserved indirect mode')
            if indirect in (2,6):outer=self.s(q);q+=2
            if indirect in (3,7):outer=int.from_bytes(self.rom[q:q+4],'big',signed=True);q+=4
            b=f'({base}+(uint32_t)(int32_t)({disp}))'
            if indirect==0:return f'({b}+{idx})',q
            if indirect<4:return f'(bus_read({b}+{idx},4)+(uint32_t)(int32_t)({outer}))',q
            return f'(bus_read({b},4)+{idx}+(uint32_t)(int32_t)({outer}))',q
        raise Unsupported('control EA')
    def decode(self,p):
        op=self.w(p);q=p+2
        if self.cpu=='sound' and op&0xf0ff==0x60ff:raise Unsupported('68000 odd branch target/address exception')
        if op&0xffc0 in (0x4c00,0x4c40):
            division=op&0x40
            if self.cpu=='sound':raise Unsupported(('DIVL' if division else 'MULL')+' is not a 68000 instruction')
            ext=self.w(q);end=q+2;mode=(op>>3)&7;reg=op&7
            if ext&0x83f8:raise Unsupported('reserved MULL extension')
            low=(ext>>12)&7;high=ext&7;signed=bool(ext&0x800);wide=bool(ext&0x400)
            before=after=''
            if mode==0:source=f'd[{reg}]'
            elif mode==7 and reg==4:source=f'0x{self.l(end):x}u';end+=4
            else:
                if mode==3:addr=f'a[{reg}]';after=f'a[{reg}]+=4;'
                elif mode==4:addr=f'a[{reg}]';before=f'a[{reg}]-=4;'
                else:addr,end=self.address(end,mode,reg)
                source=f'bus_read({addr},4)'
            if division:
                self.enqueue(end)
                return f'{{{before}uint32_t src={source};{after}if(!src){{pc=exception_enter(5,0x{end:x}u);goto dispatch;}}gx_divl(src,{low},{high},{int(signed)},{int(wide)});}}goto {self.label(end)};'
            product=f'(uint64_t)((int64_t)(int32_t)src*(int64_t)(int32_t)d[{low}])' if signed else f'(uint64_t)src*d[{low}]'
            if wide:
                flags='sr=(sr&~15u)|(result==0?4u:0u)|((result>>63)?8u:0u);'
                write=f'd[{high}]=(uint32_t)(result>>32);d[{low}]=(uint32_t)result;'
            else:
                overflow='((int64_t)result!=(int64_t)(int32_t)(uint32_t)result)' if signed else '(result>UINT32_MAX)'
                flags=f'sr=(sr&~15u)|((uint32_t)result==0?4u:0u)|((result&0x80000000u)?8u:0u)|({overflow}?2u:0u);'
                write=f'd[{low}]=(uint32_t)result;'
            return f'{{{before}uint32_t src={source};{after}uint64_t result={product};{flags}{write}}}goto {self.label(end)};'
        # A long immediate stored in memory can be a task callback. As for LEA
        # and MOVEA constants, collect ROM-mapped candidates ahead of execution.
        if op&0xf03f==0x203c and (op>>6)&7>=2:
            target=self.l(q)
            executable=(0<=target<0x40000) if self.cpu=='sound' else (target<0x20000 or 0x200000<=target<0x300000 or 0x400000<=target<0x600000)
            if executable and target>=0x100 and not(target&1):self.constant_targets.add(target);self.enqueue(target)
        # MOVEA.L (brief PC,index),An; JMP(An); immediately following pointer table.
        # Targets are resolved only at build time, with an explicit ROM/table bound.
        reg=(op>>9)&7
        jump_table=op&0xf1ff==0x207b and self.w(p+4)==0x4ed0+reg
        call_table=op&0xf1ff==0x207b and self.w(p+4)==0x4e90+reg
        if jump_table or call_table:
            ext=self.w(q);disp=ext&255;disp=disp if disp<128 else disp-256
            table=q+disp
            if not(ext&0x100) and p+6<=table<=p+128:
                targets=[];end=min(len(self.rom),table+1024)
                pos=table
                while pos+4<=end:
                    target=self.l(pos)
                    executable=(target<0x40000) if self.cpu=='sound' else (target<0x20000 or 0x200000<=target<0x300000 or 0x400000<=target<0x600000)
                    if target%2 or not executable or target<0x100:break
                    targets.append(target)
                    if target>=table+4:end=min(end,target)
                    pos+=4
                if targets:
                    self.jump_tables.append({'site':hex(p),'table':hex(table),'bounded_by_first_function':pos==end,'targets':[hex(x) for x in targets]})
                    for target in targets:self.enqueue(target)
        if op in (0x4e7a,0x4e7b):
            ext=self.w(q);reg=(ext>>12)&7;typ='a' if ext&0x8000 else 'd';control=ext&0xfff
            if control not in (0,1,2,0x800,0x801,0x802,0x803,0x804):raise Unsupported('unimplemented control register')
            body=f'{typ}[{reg}]=control_read(0x{control:x});' if op==0x4e7a else f'control_write(0x{control:x},{typ}[{reg}]);'
            return f'require_supervisor();{body} goto {self.label(p+4)};'
        if op&0xfff8==0x49c0:
            r=op&7;return f'd[{r}]=(uint32_t)(int32_t)(int8_t)d[{r}];nz(d[{r}],4);goto {self.label(q)};'
        if op&0xf1c0==0x41c0:
            addr,end=self.address(q,(op>>3)&7,op&7)
            if op&63==57:self.enqueue(self.l(q))
            elif op&63==58:self.enqueue(q+self.s(q))
            return f'a[{(op>>9)&7}]={addr};goto {self.label(end)};'
        if op&0xf1ff==0x207c:
            target=self.l(q);self.enqueue(target)
            return f'a[{(op>>9)&7}]=0x{target:x}u;goto {self.label(p+6)};'
        if op&0xffc0 in (0x4e80,0x4ec0,0x4840) and (op>>3)&7>=2:
            addr,end=self.address(q,(op>>3)&7,op&7)
            if op&63==57:self.enqueue(self.l(q))
            elif op&63==58:self.enqueue(q+self.s(q))
            if op&0xffc0==0x4840:return f'a[7]-=4;bus_write(a[7],{addr},4);goto {self.label(end)};'
            push=''
            if op&0xffc0==0x4e80:
                self.enqueue(end);push=f'a[7]-=4;bus_write(a[7],0x{end:x}u,4);'
            self.dynamic.append(p)
            return f'{{uint32_t dest={addr};{push}pc=dest;goto dispatch;}}'
        if op&0xfff8 in (0x4e50,0x4808):
            r=op&7;n=2 if op&0xfff8==0x4e50 else 4
            disp=self.s(q) if n==2 else int.from_bytes(self.rom[q:q+4],'big',signed=True)
            return f'a[7]-=4;bus_write(a[7],a[{r}],4);a[{r}]=a[7];a[7]+=(uint32_t)(int32_t)({disp});goto {self.label(q+n)};'
        if op&0xfff8==0x4e58:
            r=op&7;return f'a[7]=a[{r}];a[{r}]=bus_read(a[7],4);a[7]+=4;goto {self.label(q)};'
        if op&0xf0f8==0x50c8:
            cc=(op>>8)&15;r=op&7;dest=q+self.s(q)
            condition='1' if cc==0 else '0' if cc==1 else f'cond({cc})'
            return f'if(!({condition})){{d[{r}]=(d[{r}]&0xffff0000u)|((d[{r}]-1u)&0xffffu);if((d[{r}]&65535u)!=65535u)goto {self.label(dest)};}}goto {self.label(p+4)};'
        if op in (0x007c,0x027c,0x0a7c):
            operator={0x007c:'|',0x027c:'&',0x0a7c:'^'}[op]
            return f'require_supervisor();set_sr(sr{operator}0x{self.w(q):04x}u);goto {self.label(p+4)};'
        if op&0xfff8 in (0x40c0,0x42c0,0x44c0,0x46c0):
            r=op&7;kind=op&0xfff8
            if kind in (0x40c0,0x42c0):
                return f'{"require_supervisor();" if kind==0x40c0 else ""}d[{r}]=(d[{r}]&0xffff0000u)|({"sr" if kind==0x40c0 else "sr&31u"});goto {self.label(q)};'
            return f'{"require_supervisor();set_sr(d["+str(r)+"]);" if kind==0x46c0 else "sr=(sr&~31u)|(d["+str(r)+"]&31u);"}goto {self.label(q)};'
        if op==0x4e73:return 'pc=rte();goto dispatch;'
        if op==0x4e72:
            self.enqueue(p+4)
            return f'require_supervisor();set_sr(0x{self.w(q):04x}u);pc=0x{p+4:x}u;gx_wait_irq();goto dispatch;'
        if op==0x4e70:return f'require_supervisor();gx_reset_peripherals();goto {self.label(q)};'
        if op&0xfff0==0x4e40:
            self.enqueue(q);return f'pc=exception_enter({32+(op&15)},0x{q:x}u);goto dispatch;'
        return super().decode(p)
    def collect(self,seeds,limit=250000):
        for p in seeds:self.enqueue(p)
        while self.todo and len(self.blocks)+len(self.unsupported)<limit:
            p=self.todo.popleft()
            try:self.blocks[p]=self.decode(p)
            except (Unsupported,BaseUnsupported,struct.error,IndexError) as e:self.unsupported[p]=str(e)
        for p in self.todo:self.unsupported[p]='translation budget'
        for code in self.blocks.values():
            for dest in re.findall(r'goto L([0-9a-f]+)',code):
                p=int(dest,16)
                if p not in self.blocks and p not in self.unsupported:self.unsupported[p]='outside executable ROM'
    def emit(self,path):
        labels=sorted(set(self.blocks)|set(self.unsupported))
        out=(['#define GX_SOUND_CPU 1'] if self.cpu=='sound' else [])+['#include "gx_runtime.h"','int main(int argc,char **argv){uint32_t tmp=0,addr=0,bitmask=0;(void)tmp;(void)addr;(void)bitmask;','if(!gx_init(argc,argv)){return 2;}goto dispatch;','dispatch:switch(pc){']
        out += [f'case 0x{p:x}u:goto L{p:06x};' for p in labels]
        out += ['default:stop("untranslated indirect target");}']
        for p in labels:
            out.append(f'L{p:06x}:tick(0x{p:x}u);'+(self.blocks[p] if p in self.blocks else 'stop("'+self.unsupported[p].replace('"','')+'");'))
        out += ['}'];path.write_text('\n'.join(out)+'\n')
    def emit_integrated(self,path):
        name='gx_sound' if self.cpu=='sound' else 'gx_main'
        out=['#define GX_INTEGRATED 1']+(['#define GX_SOUND_CPU 1'] if self.cpu=='sound' else [])+['#include "gx_runtime.h"']
        out += [f'int {name}_init(GXBoard *board,const char *image){{gx_board=board;char *argv[]={{"native",(char*)image}};step_limit=UINT64_MAX;return gx_init(2,argv);}}',f'uint32_t {name}_pc(void){{return pc;}}',f'uint64_t {name}_steps(void){{return steps;}}']
        pages=collections.defaultdict(list)
        for p in sorted(set(self.blocks)|set(self.unsupported)):pages[p>>12].append(p)
        for page,addresses in sorted(pages.items()):
            out.append(f'static void {name}_page_{page:x}(void){{uint32_t tmp=0,addr=0,bitmask=0;(void)tmp;(void)addr;(void)bitmask;switch(pc){{')
            for p in addresses:
                if p not in self.blocks:
                    out.append(f'case 0x{p:x}u:tick(0x{p:x}u);stop("'+self.unsupported[p].replace('"','')+'");')
                    continue
                code=re.sub(r'goto L([0-9a-f]+);',lambda m:'{pc=0x'+m[1]+'u;return;}',self.blocks[p]).replace('goto dispatch;','return;')
                timing=''
                if self.cpu=='sound':
                    cycles=BASE_68000_CYCLES[self.w(p)]
                    timing=f'gx_instruction_cycles={cycles};' if cycles else 'stop("unsupported 68000 base timing");'
                out.append(f'case 0x{p:x}u:{{{timing}tick(0x{p:x}u);{code}}}')
            out.append('default:stop("untranslated indirect target");}}')
        out.append(f'void {name}_step(void){{gx_accept_irq();if(gx_halted)return;switch(pc>>12){{')
        out.extend(f'case 0x{page:x}: {name}_page_{page:x}();return;' for page in sorted(pages))
        out.append('default:stop("untranslated indirect target");}}')
        if self.cpu=='sound':out.extend(['unsigned gx_sound_cycles(void){return gx_instruction_cycles;}','void gx_sound_reset(void){sr=0x2700;isp=a[7]=bus_read(0,4);pc=bus_read(4,4);gx_halted=0;gx_instruction_cycles=4;}'])
        if self.cpu=='main':out.extend(['const uint8_t *gx_main_memory(void){return memory;}','void gx_main_video_tick(void){gx_video_tick(&gx_board->video,gx_board->irq_mask,&gx_board->main_irq_pending,&gx_board->rdport_status,memory+0xd20000);}'])
        path.write_text('\n'.join(out)+'\n')


def main():
    p=argparse.ArgumentParser();p.add_argument('--image',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--seed',action='append',default=[]);p.add_argument('--cpu',choices=['main','sound'],default='main');p.add_argument('--integrated',action='store_true');p.add_argument('--discover-program-pointers',action='store_true');a=p.parse_args()
    rom=a.image.read_bytes();t=GX020(rom,a.cpu)
    # BIOS vectors and game's separate vector table; no first-game addresses.
    seeds=[int.from_bytes(rom[4:8],'big')]
    if a.cpu=='main':seeds.append(int.from_bytes(rom[0x200004:0x200008],'big'))
    for base in ((0,) if a.cpu=='sound' else (0,0x200000)):
        seeds.extend(int.from_bytes(rom[base+4*i:base+4*i+4],'big') for i in range(2,64))
    seeds += [int(x,0) for x in a.seed];t.collect(seeds);a.out.mkdir(parents=True,exist_ok=True)
    pointer_candidates=[]
    if a.discover_program_pointers:
        pointer_candidates=t.discover_program_pointers([(0x200000,0x300000)],0x200000,0x300000) if a.cpu=='main' else t.discover_program_pointers([(0,0x40000)],0x100,0x40000)
        t.collect(pointer_candidates)
    (t.emit_integrated if a.integrated else t.emit)(a.out/'gx_generated.c')
    report={'version':'1.0.0-dev','cpu':a.cpu,'integrated':a.integrated,'mode':'static native '+('68000 sound' if a.cpu=='sound' else '68EC020')+' translation; incomplete board','image_sha256':hashlib.sha256(rom).hexdigest(),'translated':len(t.blocks),'unsupported':{hex(p):s for p,s in sorted(t.unsupported.items())},'dynamic_sites':[hex(p) for p in sorted(set(t.dynamic))],'resolved_jump_tables':t.jump_tables,'constant_target_candidates':[hex(x) for x in sorted(t.constant_targets)],'interpreter_fallback':False,'coverage_complete':False}
    report['program_ROM_pointer_candidates']=[hex(x) for x in pointer_candidates]
    (a.out/'translation.json').write_text(json.dumps(report,indent=2));print('translated',len(t.blocks),'boundaries',len(t.unsupported))
if __name__=='__main__':main()
