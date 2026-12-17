"""Synthetic tile/sprite pixels and source-coordinate widescreen invariants."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CC=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'))
ENV=dict(os.environ,PATH=str(CC.parent)+os.pathsep+os.environ.get('PATH',''))
class RendererTests(unittest.TestCase):
 def execute(self,body):
  source=r'''#include <assert.h>
#include "gx_renderer.h"
static GXBoard b;static GXRenderer r;static uint8_t m[0x1000000],ttl[0x200000],spr[0x1800000],terrain[0x200000];static uint32_t normal[384*224];
static void w16(unsigned a,unsigned v){m[a]=v>>8;m[a+1]=v;}
static void w32(unsigned a,unsigned v){w16(a,v>>16);w16(a+2,v);}
int main(void){r.ttl=ttl;r.sprites=spr;r.terrain=terrain;
'''+body+'return 0;}'
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'test.c').write_text(source)
   build=subprocess.run([str(CC),'-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-I',str(ROOT/'src'),str(p/'test.c'),'-o',str(p/'test.exe')],env=ENV,capture_output=True)
   self.assertEqual(build.returncode,0,build.stderr.decode(errors='replace'));run=subprocess.run([str(p/'test.exe')],env=ENV,capture_output=True,timeout=10);self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
 def test_hud_edge_groups_move_without_moving_center_or_background(self):
  self.execute(r'''
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   for(unsigned i=0;i<512*224;i++)r.image[i]=0x123456;
   for(unsigned y=0;y<32;y++){for(unsigned x=8;x<88;x++)r.hud_layer[y*384+x]=0xff0000;for(unsigned x=288;x<376;x++)r.hud_layer[y*384+x]=0x00ff00;}
   for(unsigned y=8;y<16;y++)for(unsigned x=208;x<216;x++)r.hud_layer[y*384+x]=0x0000ff;
   gx_hud_compose(&r,2);assert(r.image[8]==0xff0000&&r.image[416]==0x00ff00&&r.image[503]==0x00ff00);
   assert(r.image[140]==0x123456&&r.image[8*512+272]==0x0000ff&&r.image[100*512+100]==0x123456&&r.hud_moved_pixels==32*(80+88));
  ''')
 def test_hud_opaque_black_moves_and_transparent_pixels_preserve_scene(self):
  self.execute(r'''
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   for(unsigned i=0;i<512*224;i++)r.image[i]=0xabcdef;
   for(unsigned y=168;y<200;y++){for(unsigned x=16;x<100;x++)r.hud_layer[y*384+x]=0;for(unsigned x=280;x<368;x++)r.hud_layer[y*384+x]=0xeeeeee;}
   gx_hud_compose(&r,3);assert(r.image[180*512+16]==0&&r.image[180*512+408]==0xeeeeee);
   assert(r.image[180*512+150]==0xabcdef&&r.image[180*512+300]==0xabcdef&&r.image[180*512+15]==0xabcdef);
  ''')
 def test_hud_crossing_text_boundary_keeps_whole_left_group(self):
  self.execute(r'''
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   for(unsigned y=0;y<32;y++){for(unsigned x=8;x<88;x++)r.hud_layer[y*384+x]=0xff0000;for(unsigned x=288;x<376;x++)r.hud_layer[y*384+x]=0x00ff00;}
   r.hud_layer[10*384+127]=0xffffff;r.hud_layer[10*384+128]=0xffffff;
   gx_hud_compose(&r,2);assert(r.image[8]==0&&r.image[72]==0xff0000&&r.image[416]==0x00ff00);
   assert(r.image[10*512+191]==0xffffff&&r.image[10*512+192]==0xffffff&&r.hud_guard_rejects==1);
  ''')
 def test_hud_crossing_vertical_band_and_unpaired_content_are_not_split(self):
  self.execute(r'''
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   for(unsigned y=168;y<200;y++){for(unsigned x=16;x<100;x++)r.hud_layer[y*384+x]=0xff0000;for(unsigned x=280;x<368;x++)r.hud_layer[y*384+x]=0x00ff00;}
   r.hud_layer[159*384+20]=0xffffff;r.hud_layer[160*384+20]=0xffffff;
   gx_hud_compose(&r,3);assert(r.image[180*512+16]==0&&r.image[180*512+80]==0xff0000);
   assert(r.image[159*512+84]==0xffffff&&r.image[160*512+84]==0xffffff);
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   memset(r.image,0,sizeof r.image);for(unsigned y=0;y<8;y++)for(unsigned x=8;x<32;x++)r.hud_layer[y*384+x]=0xffffff;
   gx_hud_compose(&r,2);assert(r.image[8]==0&&r.image[72]==0xffffff);
  ''')
 def test_centered_violation_banner_stays_complete_with_scores_at_edges(self):
  self.execute(r'''
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   for(unsigned y=0;y<32;y++){for(unsigned x=8;x<88;x++)r.hud_layer[y*384+x]=0xff0000;for(unsigned x=288;x<376;x++)r.hud_layer[y*384+x]=0x00ff00;}
   for(unsigned y=38;y<80;y++)for(unsigned x=56;x<328;x++)r.hud_layer[y*384+x]=0xffffff;
   gx_hud_compose(&r,2);assert(r.image[8]==0xff0000&&r.image[416]==0x00ff00&&r.hud_guard_rejects==0);
   for(unsigned y=38;y<80;y++){assert(r.image[y*512+119]==0&&r.image[y*512+120]==0xffffff&&r.image[y*512+391]==0xffffff&&r.image[y*512+392]==0);}
  ''')
 def test_top_caption_crossing_hud_band_keeps_its_connected_group(self):
  self.execute(r'''
   for(unsigned i=0;i<384*224;i++)r.hud_layer[i]=UINT32_MAX;
   for(unsigned y=0;y<32;y++){for(unsigned x=8;x<88;x++)r.hud_layer[y*384+x]=0xff0000;for(unsigned x=288;x<376;x++)r.hud_layer[y*384+x]=0x00ff00;}
   r.hud_layer[35*384+20]=0xffffff;r.hud_layer[36*384+20]=0xffffff;
   gx_hud_compose(&r,2);assert(r.image[8]==0&&r.image[72]==0xff0000&&r.image[416]==0x00ff00);
   assert(r.image[35*512+84]==0xffffff&&r.image[36*512+84]==0xffffff);
  ''')
 def test_scene_policy_keeps_selection_in_4_3(self):
  self.execute(r'''m[0xd50000+45*2]=28;assert(gx_render_width(m,1)==384);m[0xd50000+45*2]=92;assert(gx_render_width(m,1)==384);m[0xd50000+45*2]=95;assert(gx_render_width(m,1)==512&&gx_render_width(m,0)==384);''')
 def test_ranking_panel_does_not_enter_wide_but_court_cut_keeps_wide(self):
  self.execute(r"""
   GXAspect a={0};
   m[0xd50000+45*2]=0x5f;assert(gx_present_width(&a,m,1)==512);
   m[0xd50000+45*2]=0x1f;assert(gx_present_width(&a,m,1)==512);
   GXAspect menu={0};assert(gx_present_width(&menu,m,1)==384);
   m[0xd50000+45*2]=0x5f;assert(gx_present_width(&a,m,1)==512);
  """)
 def test_full_shadow_priority_keeps_quarter_statistics_foreground(self):
  self.execute(r"""
   m[0xd50000+37*2]=26;
   m[0xd50000+13*2]=20;
   assert(gx_sprite_priority(m,0x400)==0);
   assert(gx_sprite_draw_priority(m,0x400)>gx_mixreg(m,13));
   assert(gx_sprite_draw_priority(m,0x800)==gx_sprite_priority(m,0x800));
   w16(0xd4a01c,0x20);
   assert(gx_sprite_draw_priority(m,0x400)==gx_sprite_priority(m,0x400));
   w16(0xd4a01c,0);m[0xd48005]=0x20;
   assert(gx_sprite_draw_priority(m,0x400)==gx_sprite_priority(m,0x400));
  """)
 def test_captured_bank_transitions_pair_with_lookahead(self):
  self.execute(r"""
   static uint8_t next[0x1000000];
   m[0xd50000+45*2]=0x5f;assert(gx_court_bank_delay(m));
   m[0xd4a018]=0xa1;m[0xd4a019]=0x00;m[0xd4a01a]=0x03;
   next[0xd4a018]=0x04;next[0xd4a019]=0x99;
   gx_court_complete_bank(m,next);
   assert(m[0xd4a018]==0xa4&&m[0xd4a019]==0&&m[0xd4a01a]==3);
   next[0xd4a018]=0x01;gx_court_complete_bank(m,next);assert(m[0xd4a018]==0xa1);
   m[0xd50000+45*2]=0x3f;assert(!gx_court_bank_delay(m));
  """)
 def test_v049_court_variants_and_stats_veil(self):
  self.execute(r"""
   m[0xd50000+45*2]=0xf7;assert(gx_court_bank_delay(m));
   m[0xd50000+45*2]=0xff;assert(gx_court_bank_delay(m));
   m[0xd50000+45*2]=0xf3;assert(gx_court_bank_delay(m));
   w16(0xd20000,0xcf00);w16(0xd20008,0x10);w16(0xd2000a,0x10);
   w16(0xd2000c,0x400);
   const uint8_t *sprite=m+0xd20000;
   assert(!gx_stats_veil(m,sprite));
   m[0xd50000+45*2]=0x3f;
   assert(!gx_court_bank_delay(m)&&gx_stats_veil(m,sprite));
   w16(0xd20002,1);assert(!gx_stats_veil(m,sprite));
  """)
 def test_sprite_depth_rejects_farther_pixels_even_when_drawn_later(self):
  self.execute(r"""
   uint8_t depth=255;
   assert(gx_sprite_depth_write(&depth,30));
   assert(!gx_sprite_depth_write(&depth,31)&&depth==30);
   assert(gx_sprite_depth_write(&depth,29)&&depth==29);
   w16(0xd4a01c,16);assert(gx_sprite_depth(m,0x8010)==239);
  """)
 def test_quarter_stats_follow_captured_mixer_sequence(self):
  self.execute(r"""
   GXAspect a={512,0};
   static const unsigned masks[]={0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf7,0xf3,0xf3,0xf7,0xf7,0xf7,0x2,0x2,0x2,0x2,0x2,0x2,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1e,0x1c,0x1c,0x18,0x1e,0x1e,0x1e,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f};
   unsigned stats=0;
   for(unsigned i=0;i<sizeof masks/sizeof masks[0];i++){
    m[0xd50000+45*2]=masks[i];
    unsigned width=gx_present_width(&a,m,1);
    if(masks[i]==0x3f){assert(width==384);stats++;}
   }
   assert(stats==23);
   m[0xd50000+45*2]=0x5f;assert(gx_present_width(&a,m,1)==512);
  """)
 def test_dunks_and_short_input_disables_keep_wide_format(self):
  self.execute(r'''
   GXAspect a={0};m[0xd50000+45*2]=28;assert(gx_present_width(&a,m,1)==384);
   for(unsigned i=0;i<3;i++){m[0xd50000+45*2]=(unsigned[]){95,87,83}[i];assert(gx_render_width(m,1)==512&&gx_present_width(&a,m,1)==512);}
   /* Eight captured match sequences dropped layer B for ~32 displayed frames. */
   for(unsigned phase=0;phase<8;phase++){
    m[0xd50000+45*2]=0x5d;
    for(unsigned frame=0;frame<32;frame++)assert(gx_present_width(&a,m,1)==512);
    m[0xd50000+45*2]=0x5f;assert(gx_present_width(&a,m,1)==512);
   }
   m[0xd50000+45*2]=92;for(unsigned i=0;i<5;i++)assert(gx_present_width(&a,m,1)==512);
   m[0xd50000+45*2]=95;assert(gx_present_width(&a,m,1)==512);
   m[0xd50000+45*2]=92;for(unsigned i=0;i<5;i++)assert(gx_present_width(&a,m,1)==512);assert(gx_present_width(&a,m,1)==384);
   m[0xd50000+45*2]=95;assert(gx_present_width(&a,m,1)==512&&gx_present_width(&a,m,0)==384);
  ''')
 def test_opaque_screen_masks_do_not_cover_extended_court(self):
  self.execute(r'''
   memset(ttl,255,64);for(unsigned i=0;i<512*224;i++)r.image[i]=0x123456;
   gx_render_tile_layer(&r,&b,m,m+0xe80000,512,0);
   for(unsigned y=0;y<224;y++){assert(r.image[y*512]==0x123456&&r.image[y*512+63]==0x123456&&r.image[y*512+64]==0&&r.image[y*512+447]==0&&r.image[y*512+448]==0x123456&&r.image[y*512+511]==0x123456);}
   for(unsigned i=0;i<384*224;i++)r.image[i]=0x123456;
   gx_render_tile_layer(&r,&b,m,m+0xe80000,384,0);for(unsigned i=0;i<384*224;i++)assert(r.image[i]==0);
  ''')
 def test_planar_pixel_order_and_transparency(self):
  self.execute(r'''
   ttl[7]=0x80;ttl[0]=0x40;assert(gx_ttl_pen(ttl,0,0,0)==128&&gx_ttl_pen(ttl,0,1,0)==1&&gx_ttl_pen(ttl,0,2,0)==0);
   spr[5]=0x80;spr[6]=0x80;assert(gx_sprite_pen(spr,0,0,0)==32&&gx_sprite_pen(spr,0,8,0)==1&&gx_sprite_pen(spr,0,1,0)==0);
  ''')
 def test_real_widening_keeps_center_exact_and_adds_source_pixels(self):
  self.execute(r'''
   m[0xd50000+45*2]=1;w16(0xe00000+2*(0^1),256);w16(0xe00000+2*(3^1),2048);w16(0xe00000+2*(4^1),2048);
   for(unsigned i=0;i<256;i++){terrain[i]=(uint8_t)(1+(i%254));w32(0xe80000+4*(0x1800+i),i*0x010101u);}
   gx_render_terrain(&r,m,m+0xe80000,384);memcpy(normal,r.image,sizeof normal);memset(r.image,0,sizeof r.image);gx_render_terrain(&r,m,m+0xe80000,512);
   unsigned margins=0;for(unsigned y=0;y<224;y++){for(unsigned x=0;x<384;x++)assert(normal[y*384+x]==r.image[y*512+x+64]);for(unsigned x=0;x<64;x++)margins+=r.image[y*512+x]!=0;}
   assert(margins>0&&r.terrain_pixels>0);
  ''')
 def test_sprite_priority_uses_GX_color_bus_before_terrain_comparison(self):
  self.execute(r'''
   m[0xd50000+45*2]=16;m[0xd50000+16*2]=36;m[0xd50000+19*2]=7;w16(0xd4a01c,2);w16(0xd20000,0x8000);w16(0xd20004,967);w16(0xd20006,100);w16(0xd20008,64);w16(0xd2000a,64);w16(0xd2000c,128);
   for(unsigned y=0;y<16;y++){spr[y*12]=255;spr[y*12+6]=255;}w32(0xe80004,0x123456);terrain[0]=1;w32(0xe80000+4*0x1801,0xff0000);
   assert(gx_sprite_priority(m,128)==32);gx_renderer_frame(&r,&b,m,384);assert(r.image[10*384+11]==0x123456&&r.terrain_pixels>0&&r.sprite_pixels==256);
  ''')
 def test_sprite_scale_and_full_shadow_do_not_use_magenta_palette(self):
  self.execute(r'''
   w16(0xd20000,0x8000);w16(0xd20004,967);w16(0xd20006,100);w16(0xd20008,64);w16(0xd2000a,64);w16(0xd4a01c,2);m[0xd50000+19*2]=255;
   for(unsigned y=0;y<16;y++){spr[y*12]=255;spr[y*12+6]=255;}w32(0xe80004,0x123456);
   gx_render_sprite(&r,m,m+0xd20000,m+0xe80000,384,0);assert(r.sprite_pixels==256&&r.image[10*384+11]==0x123456);
   for(unsigned i=0;i<384*224;i++){r.image[i]=0x808080;}w16(0xd2000c,0x0400);gx_render_sprite(&r,m,m+0xd20000,m+0xe80000,384,0);assert(r.image[10*384+11]==0x404040);
  ''')
if __name__=='__main__':unittest.main(verbosity=2)
