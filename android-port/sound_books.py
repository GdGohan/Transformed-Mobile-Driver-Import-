"""Takes the 598 Vorbis code books out of the user's own copy of the game (its program has the decoder linked in): offsets, then the books."""
import array, struct, sys
def books(exe):
    b = open(exe, 'rb').read(); pe = struct.unpack_from('<I', b, 0x3c)[0]; n, opt = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]; base = struct.unpack_from('<I', b, pe + 52)[0]
    secs = [struct.unpack_from('<8sIIII', b, pe + 24 + opt + 40 * i) for i in range(n)]
    def off(va):
        for s in secs:
            if s[2] <= va - base < s[2] + s[3]: return va - base - s[2] + s[4]
    for s in secs:
        a = array.array('I'); a.frombytes(b[s[4]:s[4] + s[3] // 4 * 4])
        for i in range(len(a) - 598):
            if a[i + 598] - a[i] == 71991 and off(a[i]) and all(a[k] < a[k + 1] for k in range(i, i + 598)): return struct.pack('<599I', *(v - a[i] for v in a[i:i + 599])) + b[off(a[i]):off(a[i]) + 71991]
if __name__ == '__main__':
    d = books(sys.argv[1]); open(sys.argv[2], 'wb').write(d); print(len(d), 'bytes')
