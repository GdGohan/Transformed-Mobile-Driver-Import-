package nl.sasrt;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import java.io.Closeable;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.zip.CRC32;
import java.util.zip.Inflater;
import java.util.zip.InflaterInputStream;

/** The files in what the player chose, whatever way they come: in a folder, or packed in a zip (an .ipa is one too), .rar, .7z or .tar, also when that lies in the folder or in another one. */
final class Supply implements Closeable {
  /** A piece of an open file. */
  private static final class Zone {
    final FileInputStream file; final int fd; final FileChannel channel; final long at, size;
    Zone(FileInputStream f, int d, long a, long s) { file = f; fd = d; channel = f.getChannel(); at = a; size = s; }
    ByteBuffer read(long from, int n) throws IOException {
      if (from < 0 || n < 0 || from + n > size) throw new IOException(Words.say("the file is damaged"));
      ByteBuffer b = ByteBuffer.allocate(n).order(ByteOrder.LITTLE_ENDIAN);
      while (b.hasRemaining()) if (channel.read(b, at + from + b.position()) <= 0) throw new IOException(Words.say("the file is damaged"));
      b.flip();
      return b;
    }
    InputStream stream(long from, long n) {
      return new InputStream() {
        long done;
        @Override public int read() throws IOException { byte[] b = new byte[1]; return read(b, 0, 1) == 1 ? b[0] & 255 : -1; }
        @Override public int read(byte[] b, int o, int len) throws IOException {
          if (len == 0) return 0;
          if (done >= n) return -1;
          int got = channel.read(ByteBuffer.wrap(b, o, (int) Math.min(len, n - done)), at + from + done);
          if (got > 0) done += got;
          return got;
        }
        @Override public long skip(long k) { long s = Math.max(0, Math.min(k, n - done)); done += s; return s; }
      };
    }
  }
  abstract static class Entry {
    final String path; final long size;
    int order = -1;  // the place in an archive that is read from front to back (Archive)
    Entry(String p, long s) { path = p; size = s; }
    abstract InputStream open() throws IOException;
    /** Where it lies as it is, or null when it is packed. */
    abstract Zone zone() throws IOException;
    private byte[] kept;  // (going back in an archive takes long)
    byte[] all(int most) throws IOException {
      if (kept != null) return kept;
      if (size > most) throw new IOException(path);
      try (InputStream in = open()) { byte[] b = in.readNBytes((int) size); if (b.length != size) throw new IOException(path); if (order >= 0) kept = b; return b; }
    }
  }

  final ArrayList<Entry> files = new ArrayList<>();
  private final ArrayList<Closeable> held = new ArrayList<>();
  private final Context context;
  private Supply(Context c) { context = c; }
  @Override public void close() { for (Closeable c : held) try { c.close(); } catch (IOException ignored) { } held.clear(); }

  static Supply folder(Context c, Uri tree) {
    Supply s = new Supply(c);
    s.walk(tree, DocumentsContract.getTreeDocumentId(tree), "", 0);
    return s;
  }
  static Supply file(Context c, Uri file) throws IOException {
    if (name(c, file).matches("(?i).*(\\.part\\d+\\.rar|\\.r\\d\\d|\\.z\\d\\d|\\.\\d\\d\\d)")) throw new IOException(Words.say("something packed in parts has to be unpacked first"));
    Supply s = new Supply(c);
    try { s.zip(s.whole(file, null), "", 0); } catch (IOException | RuntimeException e) { s.close(); throw e; }
    return s;
  }
  static String name(Context c, Uri file) {
    try (Cursor q = c.getContentResolver().query(file, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) { if (q != null && q.moveToNext() && q.getString(0) != null) return q.getString(0); } catch (RuntimeException ignored) { }
    return "";
  }

  // ---- a folder
  private void walk(Uri tree, String id, String path, int deep) {
    if (deep > 9 || files.size() > 30000) return;
    ArrayList<String[]> folders = new ArrayList<>();
    try (Cursor c = context.getContentResolver().query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id),
        new String[] {DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE, DocumentsContract.Document.COLUMN_SIZE}, null, null, null)) {
      while (c != null && c.moveToNext()) {
        String child = c.getString(0), name = c.getString(1);
        if (child == null || name == null) continue;
        if (DocumentsContract.Document.MIME_TYPE_DIR.equals(c.getString(2))) { folders.add(new String[] {child, path + name + "/"}); continue; }
        Uri u = DocumentsContract.buildDocumentUriUsingTree(tree, child);
        files.add(new Entry(path + name, c.getLong(3)) {
          @Override InputStream open() throws IOException { InputStream in = context.getContentResolver().openInputStream(u); if (in == null) throw new IOException(path); return in; }
          @Override Zone zone() throws IOException { return whole(u, this); }
        });
      }
    }
    for (String[] f : folders) walk(tree, f[0], f[1], deep + 1);
  }
  /** A file to read from any place in it; when Android only hands it over from front to back, a copy of it. */
  private Zone whole(Uri u, Entry entry) throws IOException {
    ParcelFileDescriptor p = context.getContentResolver().openFileDescriptor(u, "r");
    if (p == null) throw new IOException(u.getLastPathSegment());
    FileInputStream f = new ParcelFileDescriptor.AutoCloseInputStream(p);
    long size = p.getStatSize();
    if (size > 0) { held.add(f); return new Zone(f, p.getFd(), 0, size); }
    f.close();
    InputStream in = context.getContentResolver().openInputStream(u);
    if (in == null) throw new IOException(u.getLastPathSegment());
    return copy(in, entry == null ? -1 : entry.size);
  }
  private Zone copy(InputStream from, long size) throws IOException {
    File to = File.createTempFile("chosen", null, context.getCacheDir());
    try (InputStream in = from; OutputStream out = new FileOutputStream(to)) {
      if (size > context.getCacheDir().getUsableSpace() - (200L << 20)) throw new IOException(Words.say("there is not enough free space on the device."));
      byte[] b = new byte[1 << 20];
      for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
      FileInputStream f = new FileInputStream(to);
      held.add(f);
      return new Zone(f, ParcelFileDescriptor.dup(f.getFD()).detachFd(), 0, to.length());
    } finally { to.delete(); }  // (it goes when it is closed)
  }

  // ---- a zip
  private static long wide(ByteBuffer b, int at) { return b.getInt(at) & 0xffffffffL; }
  private void zip(Zone z, String path, int deep) throws IOException {
    if (z.size < 22) throw new IOException(Words.say("this kind of file cannot be opened"));
    if ((z.read(0, 4).getInt(0) & 0xffff) != 0x4b50) { archive(z, path); return; }
    int n = (int) Math.min(z.size, 65535 + 22), e = n - 22;
    ByteBuffer b = z.read(z.size - n, n);
    while (e >= 0 && b.getInt(e) != 0x06054b50) e--;
    if (e < 0) throw new IOException(Words.say("the file is damaged"));
    long size = wide(b, e + 12), at = wide(b, e + 16);
    if (e >= 20 && b.getInt(e - 20) == 0x07064b50) { ByteBuffer w = z.read(b.getLong(e - 12), 56); if (w.getInt(0) != 0x06064b50) throw new IOException(Words.say("the file is damaged")); size = w.getLong(40); at = w.getLong(48); }
    if (size > 64 << 20) throw new IOException(Words.say("the file is damaged"));
    ByteBuffer d = z.read(at, (int) size);
    ArrayList<Entry> inner = new ArrayList<>();
    for (int o = 0; o + 46 <= size && d.getInt(o) == 0x02014b50; ) {
      int flags = d.getShort(o + 8), method = d.getShort(o + 10) & 0xffff, crc = d.getInt(o + 16), name = d.getShort(o + 28) & 0xffff, extra = d.getShort(o + 30) & 0xffff, note = d.getShort(o + 32) & 0xffff;
      long packed = wide(d, o + 20), full = wide(d, o + 24), head = wide(d, o + 42);
      if (o + 46 + name + extra + note > size) throw new IOException(Words.say("the file is damaged"));
      String s = new String(d.array(), o + 46, name, StandardCharsets.UTF_8).replace('\\', '/');
      for (int x = o + 46 + name, end = x + extra; x + 4 <= end; ) {
        int kind = d.getShort(x) & 0xffff, len = d.getShort(x + 2) & 0xffff, y = x + 4, stop = Math.min(end, y + len);
        if (kind == 1) { if (full == 0xffffffffL && y + 8 <= stop) { full = d.getLong(y); y += 8; } if (packed == 0xffffffffL && y + 8 <= stop) { packed = d.getLong(y); y += 8; } if (head == 0xffffffffL && y + 8 <= stop) head = d.getLong(y); }
        x += 4 + len;
      }
      o += 46 + name + extra + note;
      if (s.endsWith("/")) continue;
      if ((flags & 1) != 0) throw new IOException(Words.say("the file has a password"));
      if (method != 0 && method != 8 && method != 9) { archive(z, path); return; }
      inner.add(packed(z, path + s, full, packed, head, method, crc));
    }
    files.addAll(inner);
  }
  // ---- a .rar, .7z, .tar and the like
  private void archive(Zone z, String path) throws IOException {
    if (z.at != 0) z = copy(z.stream(0, z.size), z.size);
    Archive a = new Archive(ParcelFileDescriptor.fromFd(z.fd));
    held.add(a);
    while (a.next()) {
      if (a.size() < 0) continue;
      int which = a.at();
      Entry e = new Entry(path + a.name().replaceFirst("^(\\./)+", ""), a.size()) {
        @Override Zone zone() { return null; }
        @Override InputStream open() throws IOException { return a.stream(which, size); }
      };
      e.order = which;
      files.add(e);
    }
  }
  private Entry packed(Zone z, String path, long full, long packed, long head, int method, int crc) {
    return new Entry(path, full) {
      private long start() throws IOException { ByteBuffer h = z.read(head, 30); if (h.getInt(0) != 0x04034b50) throw new IOException(Words.say("the file is damaged")); return head + 30 + (h.getShort(26) & 0xffff) + (h.getShort(28) & 0xffff); }
      @Override Zone zone() throws IOException { return method != 0 ? null : new Zone(z.file, z.fd, z.at + start(), full); }
      @Override InputStream open() throws IOException {
        InputStream in;
        if (method == 0) in = z.stream(start(), full);
        else if (method == 8) in = new InflaterInputStream(z.stream(start(), packed), new Inflater(true), 1 << 18) {
          private boolean more;
          @Override protected void fill() throws IOException { len = this.in.read(buf, 0, buf.length); if (len < 0) { if (more) throw new IOException(Words.say("the file is damaged")); more = true; buf[0] = 0; len = 1; } inf.setInput(buf, 0, len); }  // (a raw stream may want one byte more)
          @Override public void close() throws IOException { super.close(); inf.end(); }
        };
        else if (method == 9) {  // Deflate64: what Windows itself makes of large files
          ParcelFileDescriptor[] pipe = ParcelFileDescriptor.createPipe();
          int from = ParcelFileDescriptor.fromFd(z.fd).detachFd(), to = pipe[1].detachFd(); long begin = z.at + start();
          new Thread(() -> Art.unpack64(from, begin, packed, to)).start();  // (closes both)
          in = new ParcelFileDescriptor.AutoCloseInputStream(pipe[0]);
        } else throw new IOException(path);
        return new Checked(in, full, crc);
      }
    };
  }
  /** Tells when what comes out of a zip is not what went in. */
  private static final class Checked extends InputStream {
    private final InputStream in; private final long size; private final int crc; private final CRC32 sum = new CRC32(); private long done; private boolean whole = true;
    Checked(InputStream i, long s, int c) { in = i; size = s; crc = c; }
    @Override public int read() throws IOException { byte[] b = new byte[1]; return read(b, 0, 1) == 1 ? b[0] & 255 : -1; }
    @Override public int read(byte[] b, int o, int n) throws IOException {
      int got;
      try { got = in.read(b, o, n); } catch (java.util.zip.ZipException e) { throw new IOException(Words.say("the file is damaged")); }
      if (got > 0) { sum.update(b, o, got); done += got; }
      if (got < 0 && whole && (done != size || (int) sum.getValue() != crc)) throw new IOException(Words.say("the file is damaged"));
      return got;
    }
    @Override public void close() throws IOException { in.close(); }
  }

  private static final String PACKED = "(?i).*\\.(ipa|zip|rar|7z|tar|tgz|txz|tar\\.gz|tar\\.xz)";
  /** The zips and .ipa files among the files, opened too: their files come after the others. */
  void openInner() throws IOException {
    IOException wrong = null;
    for (Entry e : new ArrayList<>(files)) {
      if (!e.path.matches(PACKED) || e.size < 1 << 20) continue;
      try { Zone z = e.zone(); zip(z != null ? z : copy(e.open(), e.size), e.path + "/", 1); } catch (IOException x) { wrong = x; }
    }
    if (wrong != null && files.stream().noneMatch(e -> e.path.matches("(?i).*\\.(ipa|zip|rar|7z|tar|tgz|txz|gz|xz)/.*"))) throw wrong;
  }
}
