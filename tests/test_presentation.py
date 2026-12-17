"""Presentation contracts for fullscreen and preserved aspect ratios."""
import os,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class PresentationTests(unittest.TestCase):
 def test_fullscreen_geometry_and_window_status_space(self):
  source=r'''#include <assert.h>
#include "gx_presentation.h"
int main(void){
 GXViewport v=gx_viewport(1920,1080,512,1);assert(v.x==0&&v.y==0&&v.w==1920&&v.h==1080);
 v=gx_viewport(2560,1440,512,1);assert(v.w==2560&&v.h==1440&&v.x==0&&v.y==0);
 v=gx_viewport(1920,1080,384,1);assert(v.x==240&&v.y==0&&v.w==1440&&v.h==1080);
 v=gx_viewport(1920,1200,512,1);assert(v.x==0&&v.y==60&&v.w==1920&&v.h==1080);
 v=gx_viewport(3440,1440,512,1);assert(v.x==440&&v.w==2560&&v.h==1440);
 v=gx_viewport(1024,602,512,0);assert(v.w==1024&&v.h==576&&v.y==0);
 v=gx_viewport(768,602,384,0);assert(v.w==768&&v.h==576);
 v=gx_viewport(0,0,512,1);assert(!v.w&&!v.h);v=gx_viewport(10,20,384,0);assert(!v.w&&!v.h);
 return 0;}
'''
  cc=(Path('C:/msys64/ucrt64/bin/gcc.exe') if os.name=='nt' else Path('/usr/bin/gcc'));env=dict(os.environ,PATH=str(cc.parent)+os.pathsep+os.environ.get('PATH',''))
  with tempfile.TemporaryDirectory(dir=ROOT/'private') as folder:
   p=Path(folder);(p/'test.c').write_text(source)
   subprocess.run([str(cc),'-std=c11','-O1','-Wall','-Wextra','-Werror','-I',str(ROOT/'src'),str(p/'test.c'),'-o',str(p/'test.exe')],env=env,check=True,capture_output=True)
   subprocess.run([str(p/'test.exe')],env=env,check=True,capture_output=True,timeout=10)
