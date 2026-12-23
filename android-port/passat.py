"""python passat.py <log> <frame> [least ms]: the passes in the list of that frame"""
import re,sys
on=0
for l in open(sys.argv[1],errors='replace'):
    if 'PASSTIMES frame' in l:
        on=int(re.search(r'frame (\d+)',l)[1])==int(sys.argv[2])
        if on: print(l.split('PASSTIMES')[1].strip())
    elif on and 'PASS ' in l:
        c=l.split('PASS ')[1].split()
        if float(c[0])>=float(sys.argv[3] if len(sys.argv)>3 else .15): print(c[0][:5],c[2],' '.join(c[5:]).replace('VK_FORMAT_','').replace('_UNORM','').replace('_UFLOAT_PACK32','').replace('_SFLOAT','F')[:120])
