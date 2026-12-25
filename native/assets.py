from playwright.sync_api import sync_playwright
from PIL import Image
import base64,io,re,subprocess
html=open('../Humming-5.4.html').read()
for file,data in zip(['pika','male'],re.findall(r'(?:base64,|atob\(\x27)(UklG[A-Za-z0-9+/=]+)',html)):
 subprocess.run(['ffmpeg','-loglevel','error','-y','-i','pipe:','-ac','1','-ar','32000','-f','s16le',file+'.raw'],input=base64.b64decode(data),check=True)
with sync_playwright() as p:
 b=p.chromium.launch(executable_path='/usr/bin/chromium',args=['--no-sandbox'])
 t=b.new_page()
 t.set_content(html,wait_until='domcontentloaded')
 with open('skin.raw','wb') as out:
  for i in range(4):
   data=t.evaluate('''i=>{bank=i; a.slice(7,15).forEach(o=>o.t.x=-1000);rt.scrub(i);ctx.drawImage(src,0,0,640,360);return panel.toDataURL()}''',i)
   im=Image.open(io.BytesIO(base64.b64decode(data.split(',')[1]))).convert('RGB').resize((1024,440),Image.Resampling.LANCZOS)
   out.write(im.tobytes('raw','BGR'))
   im.resize((512,220)).save('/tmp/skin.png')
