"""Generate a two-times glyph atlas for the native pause panel."""
from PIL import Image,ImageFont,ImageDraw
from pathlib import Path
root=Path(__file__).resolve().parent
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf',28)
sheet=Image.new('L',(512,560))
for i in range(32,256):
    if i<127 or i>=160:
        x=(i%16)*32
        y=(i//16-2)*40
        glyph=Image.new('L',(31,38))
        ImageDraw.Draw(glyph).text((0,29),chr(i),fill=255,font=font,anchor='ls')
        sheet.paste(glyph,(x,y+1))
        sheet.putpixel((x,y),round(font.getlength(chr(i))))
sheet.save(root/'menu.bmp')
