"""Small versions of the frames SART_ONEPASS=2 saved, three a row: <folder>/small.png.  usage: python lit_sheet.py <folder> ..."""
import pathlib,struct,sys,zlib
import numpy as np
def png(path,a):
    h,w,_=a.shape; c=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    pathlib.Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(b''.join(b'\0'+r.tobytes() for r in a),3))+c(b'IEND',b''))
for d in sys.argv[1:]:
    rows=[]
    for p in sorted(pathlib.Path(d).glob('lit*_apart.raw'),key=lambda p:int(p.stem[3:-6])):
        b=p.read_bytes()
        if len(b)<9: continue
        w,h=struct.unpack('<II',b[:8])
        if len(b)<8+w*h*4: continue
        a=np.frombuffer(b,np.uint8,offset=8).reshape(h,w,4)[::4,::4,2::-1]; rows.append(a); print(d,p.stem,a.shape)
    if not rows: print(d,'nothing'); continue
    while len(rows)%3: rows.append(np.zeros_like(rows[0]))
    png(d+'/small.png',np.concatenate([np.concatenate(rows[i:i+3],1) for i in range(0,len(rows),3)]))
