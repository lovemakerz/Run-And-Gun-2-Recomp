#ifndef RG_PIXEL_PACK_V098_H
#define RG_PIXEL_PACK_V098_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
/* All variants produce exactly the same bytes. Only CPU-side source is read;
 * mapped/write-combined destinations are never read. Runtime dispatch prevents
 * illegal-instruction faults on older x64 machines. */
static inline void rg_pack_scalar(uint32_t *dst,const uint8_t *rgb,size_t n,uint32_t alpha){for(size_t i=0;i<n;i++)dst[i]=alpha|((uint32_t)rgb[3*i]<<16)|((uint32_t)rgb[3*i+1]<<8)|rgb[3*i+2];}
#if (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
__attribute__((target("ssse3"))) static void rg_pack_ssse3(uint32_t *dst,const uint8_t *rgb,size_t n,uint32_t alpha){
 const __m128i mask=_mm_setr_epi8(2,1,0,-1,5,4,3,-1,8,7,6,-1,11,10,9,-1),a=_mm_set1_epi32((int)alpha);size_t i=0;
 /* 16-byte source load is legal only with at least six RGB pixels remaining. */
 for(;n-i>=6;i+=4){__m128i x=_mm_loadu_si128((const __m128i*)(rgb+3*i));_mm_storeu_si128((__m128i*)(dst+i),_mm_or_si128(_mm_shuffle_epi8(x,mask),a));}rg_pack_scalar(dst+i,rgb+3*i,n-i,alpha);
}
__attribute__((target("avx2"))) static void rg_pack_avx2(uint32_t *dst,const uint8_t *rgb,size_t n,uint32_t alpha){
 const __m128i mask128=_mm_setr_epi8(2,1,0,-1,5,4,3,-1,8,7,6,-1,11,10,9,-1);const __m256i mask=_mm256_broadcastsi128_si256(mask128),a=_mm256_set1_epi32((int)alpha);size_t i=0;
 for(;n-i>=10;i+=8){__m128i lo=_mm_loadu_si128((const __m128i*)(rgb+3*i)),hi=_mm_loadu_si128((const __m128i*)(rgb+3*i+12));__m256i x=_mm256_inserti128_si256(_mm256_castsi128_si256(lo),hi,1);_mm256_storeu_si256((__m256i*)(dst+i),_mm256_or_si256(_mm256_shuffle_epi8(x,mask),a));}rg_pack_ssse3(dst+i,rgb+3*i,n-i,alpha);
}
#endif
static inline unsigned rg_pack_cpu_tier(void){
#if (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
 __builtin_cpu_init();if(__builtin_cpu_supports("avx2")&&__builtin_cpu_supports("ssse3"))return 2;if(__builtin_cpu_supports("ssse3"))return 1;
#endif
 return 0;
}
static inline const char *rg_pack_tier_name(unsigned t){return t==2?"AVX2":t==1?"SSSE3":"generic x64/SSE2";}
static inline void rg_pack_pixels(uint32_t *dst,const uint8_t *rgb,size_t n,uint32_t alpha){
#if (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
 static int tier=-1;if(tier<0)tier=(int)rg_pack_cpu_tier();if(tier==2){rg_pack_avx2(dst,rgb,n,alpha);return;}if(tier==1){rg_pack_ssse3(dst,rgb,n,alpha);return;}
#endif
 rg_pack_scalar(dst,rgb,n,alpha);
}
#endif
