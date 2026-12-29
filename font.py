from PIL import Image,ImageDraw,ImageFont
f=ImageFont.truetype("arialbd.ttf",14)
with open("firmware/src/message.h","w") as out:
 print("const unsigned char message[]={",file=out)
 for s in ["КАЛИБРОВКА","ЗАВЕРШИЛАСЬ","НЕУДАЧЕЙ,","ОБРАТИТЕСЬ","В СЕРВИС"]:
  im=Image.new("1",(128,20))
  ImageDraw.Draw(im).text((64,10),s,font=f,anchor="mm",fill=1)
  assert f.getlength(s)<128
  print(",".join(map(str,im.tobytes()))+",",file=out)
 print("};",file=out)
