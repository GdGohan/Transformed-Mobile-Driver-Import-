package nl.sasrt;

import android.content.Context;
import android.net.Uri;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.util.Arrays;

/** The player's progress as a file of its own: put somewhere, or taken from there. It is the game's own file, the same as the PC version's (in Steam's folder userdata/.../212480/remote). */
final class SaveFile {
  static final String NAME = "ast_save.bin";
  private static final int SIZE = 600064;
  private final File now, before;
  SaveFile(Context c) { now = new File(c.getFilesDir(), "save/" + NAME); before = new File(c.getFilesDir(), "save_before.bin"); }
  boolean there() { return now.length() == SIZE; }
  /** Whether there is one that was replaced by another. */
  boolean kept() { return before.length() == SIZE; }

  /** What the game itself looks at before it takes a save: the size, the kind (2) and the sum of all that follows (SeMemoryCardManager.cpp). */
  static boolean good(byte[] d) {
    if (d.length != SIZE) return false;
    ByteBuffer b = ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN);
    int count = (b.getInt(12) >>> 2) + 4, sum = 0;
    if (b.getInt(4) != 2 || count <= 4 || count > SIZE / 4) return false;
    for (int i = 1; i < count; i++) sum += b.getInt(i * 4);
    return sum == b.getInt(0);
  }
  /** What is in the chosen file; null when that is not a save. */
  static byte[] read(Context c, Uri from) throws IOException {
    try (InputStream in = c.getContentResolver().openInputStream(from)) {
      if (in == null) throw new IOException(String.valueOf(from.getLastPathSegment()));
      byte[] d = in.readNBytes(SIZE + 1);
      return good(d) ? d : null;
    } catch (SecurityException e) { throw new IOException(e); }
  }
  /** Writes it there, and looks whether all of it came there. */
  void export(Context c, Uri to) throws IOException {
    byte[] d = Files.readAllBytes(now.toPath());
    try (OutputStream out = c.getContentResolver().openOutputStream(to, "wt")) { if (out == null) throw new IOException(String.valueOf(to.getLastPathSegment())); out.write(d); } catch (SecurityException e) { throw new IOException(e); }
    if (!Arrays.equals(d, read(c, to))) throw new IOException(NAME);
  }
  /** Takes this one; the one that was there is kept. */
  void take(byte[] d) throws IOException {
    if (now.isFile()) GameFiles.write(before, Files.readAllBytes(now.toPath()));
    GameFiles.write(now, d);
  }
  /** The kept one back, and the other kept in its place. */
  void back() throws IOException { take(Files.readAllBytes(before.toPath())); }
}
