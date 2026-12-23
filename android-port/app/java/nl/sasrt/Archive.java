package nl.sasrt;

import android.os.ParcelFileDescriptor;
import java.io.Closeable;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

/** A .rar, .7z or .tar and the like (host/archive.cpp). It is read from front to back; to go back it begins anew, so its files are best taken in their order. */
final class Archive implements Closeable {
  static { System.loadLibrary("sasrt"); }
  private static native long open(int fd);
  private static native int next(long h);
  private static native byte[] name(long h);
  private static native long size(long h);
  private static native int read(long h, byte[] to, int at, int n);
  private static native void close(long h);

  private final ParcelFileDescriptor file;
  private long h;
  private int at = -1;  // which file it is at
  private Object user;  // the stream that reads now
  Archive(ParcelFileDescriptor f) throws IOException { file = f; begin(); }
  private void begin() throws IOException {
    close(h); at = -1;
    h = open(file.dup().detachFd());
    if (h == 0) throw new IOException(Words.say("this kind of file cannot be opened"));
  }
  /** On to the next file; whether there is one. */
  boolean next() throws IOException {
    user = null;
    int r = next(h);
    if (r == -2) throw new IOException(Words.say("the file has a password"));
    if (r < 0) throw new IOException(Words.say(at < 0 ? "this kind of file cannot be opened" : "the file is damaged"));
    at++;
    return r == 1;
  }
  int at() { return at; }
  String name() { return new String(name(h), StandardCharsets.UTF_8).replace('\\', '/'); }
  long size() { return size(h); }
  InputStream stream(int which, long size) throws IOException {
    if (at >= which || h == 0) begin();
    while (at < which) if (!next()) throw new IOException(Words.say("the file is damaged"));
    Object me = user = new Object();
    return new InputStream() {
      private long done;
      @Override public int read() throws IOException { byte[] b = new byte[1]; return read(b, 0, 1) == 1 ? b[0] & 255 : -1; }
      @Override public int read(byte[] b, int o, int n) throws IOException {
        if (n == 0) return 0;
        if (user != me) throw new IOException("read out of order");
        int k = Archive.read(h, b, o, n);
        if (k < 0 || k == 0 && done != size) throw new IOException(Words.say("the file is damaged"));
        done += k;
        return k == 0 ? -1 : k;
      }
    };
  }
  @Override public void close() throws IOException { close(h); h = 0; file.close(); }
}
