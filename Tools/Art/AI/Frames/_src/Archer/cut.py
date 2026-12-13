"""손그림 궁수 원화(Approved/Archer.png)를 generate_art 와 같은 방식으로 바탕만 지우고, 베테랑과 같은 톤(채도·밝기 0.9)으로"""
import os, sys
sys.path.insert(0, r'D:\source\repos\YJJWave\Tools\Art')
here = os.path.dirname(os.path.abspath(__file__))
os.chdir(r'D:\source\repos\YJJWave\Tools\Art')
import generate_art as g
from PIL import ImageEnhance
g.ai_art = lambda f: os.path.join(g.AI_DIR, 'Approved', f)
img = g.art_source('Archer').convert('RGBA')
img = img.crop(img.getbbox())
a = img.getchannel('A')
t = ImageEnhance.Brightness(ImageEnhance.Color(img.convert('RGB')).enhance(0.9)).enhance(0.9).convert('RGBA'); t.putalpha(a)
img.save(os.path.join(here, 'cut.png')); t.save(os.path.join(here, 'tone.png')); print(t.size)
