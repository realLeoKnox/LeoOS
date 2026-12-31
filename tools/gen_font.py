"""Run from project root: python3 tools/gen_font.py font.otf timetable.json"""
import sys,json,re
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
font=ImageFont.truetype(sys.argv[1],64)
chars=set(map(chr,range(32,127))) | set('数学实验楼张三计算机科学英语大学物理教学')
for path in ('main/main.c','main/ui.h','main/portrait.inc','main/voice.c','main/dialogue.inc','main/desktop.c','main/leo.inc','main/voice_layer.inc','main/forecast.h','main/weather_view.inc'):
    chars.update(re.findall('[^\\x00-\\x7f]',Path(path).read_text()))
for c in json.load(open(sys.argv[2]))['data']['courses']:
    for k in ('teacher','location','course_name'):
        chars.update(c.get(k) or '')
    for d in c.get('changes',[]): chars.update(d.get('location') or '')
chars=sorted(c for c in chars if c.isprintable())
with open('main/font16.h','w') as out:
    print('/* Noto Sans CJK SC subset, see OFL.txt */\n#pragma once\n#include <stdint.h>',file=out)
    print('#define FONT16_COUNT',len(chars),file=out)
    print('typedef struct { uint32_t cp; uint8_t adv; uint8_t bits[128]; } font16_glyph_t;\nstatic const font16_glyph_t font16_glyphs[FONT16_COUNT]={',file=out)
    for ch in chars:
        adv=8 if ord(ch)<128 else 16
        l,t,r,b=font.getbbox(ch)
        width=max(adv*4,r-l+5)
        im=Image.new("L",(width,64))
        y=(64-t-b)//2 if adv==16 else (64-sum(font.getbbox("0")[1::2]))//2
        ImageDraw.Draw(im).text(((width-l-r)//2,y),ch,font=font,fill=255,stroke_width=1)
        tile=im.resize((adv,16),Image.Resampling.LANCZOS)
        values=[min(15,round(v/16)) for v in tile.tobytes()]
        bits=bytes(a*16+b for a,b in zip(values[::2],values[1::2]))
        print('  {0x%04X,%d,{%s}},'%(ord(ch),adv,','.join(map(str,bits))),file=out)
    print('};',file=out)
print(len(chars),'glyphs')
