/* V104 helpers; MOVEM predecrement base-store adapted to 68020. */
static inline void movep(unsigned reg,uint32_t addr,unsigned n,unsigned store){
 if(store){for(unsigned i=0;i<n;i++)bus_write(addr+2*i,(d[reg]>>(8*(n-1-i)))&255u,1);}
 else {uint32_t v=0;for(unsigned i=0;i<n;i++)v=(v<<8)|bus_read(addr+2*i,1);d[reg]=(d[reg]&~mask(n))|v;}
}
static inline void movem(unsigned base,unsigned mode,unsigned load,unsigned n,unsigned bits,uint32_t addr){
 uint32_t original=a[base];
 for(unsigned i=0;i<16;i++)if(bits&(1u<<i)){
  unsigned r=mode==4?15-i:i;
  if(mode==4)addr-=n;
  if(load){uint32_t v=bus_read(addr,n);if(n==2)v=(uint32_t)(int32_t)(int16_t)v;if(r<8)d[r]=v;else a[r-8]=v;}
  else {uint32_t v=r<8?d[r]:r==base+8?original:a[r-8];
#ifndef GX_SOUND_CPU
   if(r==base+8&&mode==4)v=original-n;
#endif
   bus_write(addr,v,n);}
  if(mode!=4)addr+=n;
 }
 if(mode==3||mode==4)a[base]=addr;
}
static inline uint32_t abcd_byte(uint32_t dst,uint32_t src){
 unsigned lo=(dst&15u)+(src&15u)+!!(sr&16u),hi=(dst&240u)+(src&240u);
 if(lo>9u)lo+=6u;
 unsigned result=hi+lo,carry=result>0x99u;
 if(carry)result+=0x60u;
 result&=255u;sr=(sr&~17u)|(carry?17u:0u);if(result)sr&=~4u;return result;
}
static inline void abcd_predec(unsigned dst,unsigned src){
 a[src]-=src==7?2u:1u;
 uint32_t source=bus_read(a[src],1);
 a[dst]-=dst==7?2u:1u;
 uint32_t dest=bus_read(a[dst],1);
 bus_write(a[dst],abcd_byte(dest,source),1);
}
static inline uint32_t sbcd_byte(uint32_t dst,uint32_t src){
 int lo=(int)(dst&15u)-(int)(src&15u)-(int)!!(sr&16u);
 int full=(int)(dst&240u)-(int)(src&240u)+lo;
 unsigned borrow=full<0;
 if(lo<0)full-=6;
 if(borrow)full-=0x60;
 unsigned result=(unsigned)full&255u;
 sr=(sr&~17u)|(borrow?17u:0u);if(result)sr&=~4u;return result;
}
static inline void muldiv(unsigned reg,uint32_t source,unsigned divide){
 uint32_t v=source&65535u;
 if(!divide){d[reg]=(d[reg]&65535u)*v;nz(d[reg],4);return;}
 if(!v)stop("DIVU zero exception not modelled");
 uint32_t q=d[reg]/v,r=d[reg]%v;
 if(q>65535u){sr=(sr&~3u)|2u;return;} /* N,Z undefined on overflow: preserved */
 d[reg]=(r<<16)|q;nz(q,2);
}
static inline void muls_word(unsigned reg,uint32_t source){ int32_t x=(int32_t)(d[reg]&65535u),y=(int32_t)(source&65535u); if(x>=32768)x-=65536;if(y>=32768)y-=65536;d[reg]=(uint32_t)(x*y);nz(d[reg],4);}
static inline void ext_signed(unsigned reg,unsigned n){uint32_t x=d[reg];if(n==2){uint32_t v=x&255u;if(v&128u)v|=0xff00u;d[reg]=(x&0xffff0000u)|v;}else{uint32_t v=x&65535u;d[reg]=v|((v&32768u)?0xffff0000u:0u);}nz(d[reg],n);}
static inline void divs_word(unsigned reg,uint32_t source){
 int64_t n=d[reg],v=source&65535u;
 if(n>=INT64_C(2147483648))n-=INT64_C(4294967296);
 if(v>=32768)v-=65536;
 if(!v)stop("DIVS zero exception not modelled");
 int64_t q=n/v,r=n%v;
 if(q < -32768 || q > 32767){sr=(sr&~3u)|2u;return;}
 d[reg]=((uint32_t)(uint16_t)r<<16)|(uint16_t)q;nz((uint16_t)q,2);
}
static inline void eor_mem(unsigned reg,uint32_t addr,unsigned n){uint32_t v=(bus_read(addr,n)^d[reg])&mask(n);bus_write(addr,v,n);nz(v,n);}
