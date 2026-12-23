from PIL import Image, ImageDraw, ImageFilter
S=1024
img=Image.new('RGBA',(S,S),(0,0,0,0))
# soft diagonal gradient background
bg=Image.new('RGBA',(S,S))
px=bg.load()
for y in range(S):
    for x in range(S):
        t=(x+y)/(2*S)
        r=int(8+(16-8)*t); g=int(31+(61-31)*t); b=int(39+(65-39)*t)
        px[x,y]=(r,g,b,255)
mask=Image.new('L',(S,S),0)
ImageDraw.Draw(mask).rounded_rectangle((32,32,S-32,S-32),radius=190,fill=255)
img.paste(bg,(0,0),mask)
d=ImageDraw.Draw(img,'RGBA')
cx,cy=512,492
# concentric tap ripples
for rad,w,a in [(330,46,80),(250,40,135),(168,38,210)]:
    d.ellipse((cx-rad,cy-rad,cx+rad,cy+rad),outline=(74,224,160,a),width=w)
d.ellipse((cx-84,cy-84,cx+84,cy+84),fill=(184,255,230,255))
d.ellipse((cx-38,cy-38,cx+38,cy+38),fill=(74,224,160,255))
# touch pointer: stylised finger/cursor pointing at the bullseye
poly=[(560,590),(697,755),(620,777),(672,903),(603,933),(550,807),(485,875)]
# draw softer shadow then crisp white pointer
shadow=Image.new('RGBA',(S,S),(0,0,0,0)); sd=ImageDraw.Draw(shadow); sd.polygon([(x+16,y+18) for x,y in poly],fill=(0,0,0,125)); shadow=shadow.filter(ImageFilter.GaussianBlur(18)); img=Image.alpha_composite(img,shadow); d=ImageDraw.Draw(img,'RGBA')
d.polygon(poly,fill=(245,252,250,255))
# small accent line at bottom
d.rounded_rectangle((278,894,746,918),radius=12,fill=(74,224,160,180))
img=img.resize((256,256),Image.LANCZOS)
img.save('autoclick/icon.png')
print('saved',img.size)
