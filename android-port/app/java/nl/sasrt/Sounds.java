package nl.sasrt;

import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.Set;

/** The start screen's own small sound packages, some 15 MB: the few banks and pieces of music that it plays (Sound), out of the player's PC version. With these it has its sound before the large packages are there. */
final class Sounds {
  interface From { InputStream open() throws IOException; }
  /** By the game's own numbers: Init, ASN_Music, ASN_UI_FE, ASN_UI_Ingame and ASN_Weapons (what menu_music.py finds that the start screen's sounds reach). */
  private static final Set<Integer> BANKS = numbers(1355168291L, 4253180977L, 2849596262L, 3534788818L, 268955271L);
  /** The loading music, the main menu's, the options', and the short pieces between them. */
  private static final Set<Integer> STREAMS = numbers(918020351L, 361425586L, 571956658L, 416319396L, 45820256L, 653190132L, 704311217L, 46609634L, 498303737L, 728903439L, 355394724L);
  private static Set<Integer> numbers(long... n) { java.util.HashSet<Integer> s = new java.util.HashSet<>(); for (long x : n) s.add((int) x); return s; }
  static final String[] NAMES = {"Data/sound/SoundBanks.pck", "Data/sound/StreamsMulti.pck", "Data/sound/books.bin"};

  static File folder(File own) { return new File(own, "sound"); }
  /** Whether they are in this folder; the code books come last. */
  static boolean there(File folder) { return new File(folder, NAMES[2]).isFile(); }
  static void make(From banks, From streams, byte[] program, File folder) throws IOException {
    new File(folder, NAMES[2]).delete();
    new File(folder, "Data/sound").mkdirs();
    part(banks, true, new File(folder, NAMES[0]));
    part(streams, false, new File(folder, NAMES[1]));
    GameFiles.settle(new File(folder, NAMES[0]), new File(folder, NAMES[1]));
    GameFiles.write(new File(folder, NAMES[2]), books(program));
  }

  /** The same package with only some of it: a head, the names of the languages, the banks' places and the streams' places (number, unit, size, place, language). */
  private static void part(From from, boolean banks, File to) throws IOException {
    try (InputStream in = from.open(); OutputStream out = new BufferedOutputStream(new FileOutputStream(to), 1 << 18)) {
      byte[] first = in.readNBytes(8);
      if (first.length < 8 || first[0] != 'A' || first[1] != 'K' || first[2] != 'P' || first[3] != 'K') throw damaged();
      int size = le(first).getInt(4);
      if (size < 20 || size > 1 << 24) throw damaged();
      byte[] head = in.readNBytes(size);  // (from the version on)
      if (head.length < size) throw damaged();
      ByteBuffer h = le(head);
      int languages = h.getInt(4), a = h.getInt(8), b = h.getInt(12), at = languages + a + b + 16 < size ? 20 : 16, table = at + languages + (banks ? 0 : a);
      Set<Integer> want = banks ? BANKS : STREAMS;
      ArrayList<long[]> found = new ArrayList<>();
      for (int i = 0, n = h.getInt(table); i < n; i++) {
        int o = table + 4 + i * 20, id = h.getInt(o);
        if (want.contains(id)) found.add(new long[] {id, (h.getInt(o + 12) & 0xffffffffL) * Math.max(1, h.getInt(o + 4)), h.getInt(o + 8), h.getInt(o + 16)});
      }
      if (found.size() != want.size()) throw damaged();
      found.sort(Comparator.comparingLong(f -> f[1]));
      int sizes = 4 + 20 * found.size(), whole = 24 + languages + sizes + 4;
      long place = whole + 15 & ~15;
      ByteBuffer w = le(new byte[(int) place]);
      w.put(first, 0, 4).putInt(16 + languages + sizes + 4).putInt(1).putInt(languages).putInt(banks ? sizes : 4).putInt(banks ? 4 : sizes).put(head, at, languages);
      if (!banks) w.putInt(0);
      w.putInt(found.size());
      for (long[] f : found) { w.putInt((int) f[0]).putInt(16).putInt((int) f[2]).putInt((int) (place >> 4)).putInt((int) f[3]); place += f[2] + 15 & ~15; }
      if (banks) w.putInt(0);
      out.write(w.array());
      long now = 8 + size;
      for (long[] f : found) {
        if (f[2] < 0 || f[2] > 1 << 26 || f[1] < now) throw damaged();
        for (long left = f[1] - now; left > 0; ) { long k = in.skip(left); if (k <= 0) { if (in.read() < 0) throw damaged(); k = 1; } left -= k; }
        byte[] d = in.readNBytes((int) f[2]);
        if (d.length != f[2]) throw damaged();
        out.write(d); out.write(new byte[(int) (-f[2] & 15)]);
        now = f[1] + f[2];
      }
    }
  }
  /** The music's code books out of the game's program (as Books in host/sound.cpp): 599 pointers, 71991 bytes from the first to the last. */
  private static byte[] books(byte[] program) throws IOException {
    ByteBuffer b = le(program);
    int pe = b.getInt(0x3c), count = b.getShort(pe + 6), first = pe + 24 + b.getShort(pe + 20), base = b.getInt(pe + 52);
    for (int o = 0; o + 2396 <= program.length; o += 4) {
      int a = b.getInt(o);
      if (b.getInt(o + 598 * 4) - a != 71991) continue;
      boolean good = true;
      for (int i = 0; i < 598 && good; i++) good = b.getInt(o + i * 4) < b.getInt(o + i * 4 + 4);
      int data = 0;
      for (int i = 0; i < count && good; i++) { int s = first + i * 40, from = b.getInt(s + 12), v = a - base; if (v >= from && v - from < b.getInt(s + 16)) data = v - from + b.getInt(s + 20); }
      if (data == 0 || data + 71991 > program.length) continue;
      ByteBuffer w = le(new byte[2396 + 71991]);
      for (int i = 0; i < 599; i++) w.putInt(b.getInt(o + i * 4) - a);
      return w.put(program, data, 71991).array();
    }
    throw damaged();
  }
  private static ByteBuffer le(byte[] b) { return ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN); }
  private static IOException damaged() { return new IOException(Words.say("the file is damaged")); }
  static From file(File f) { return () -> new FileInputStream(f); }
}
