package nl.sasrt;

import android.content.Context;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;

/** The translated game as it comes with the app: what is the same in the PC version's program was left out of it (take_out.py), and is put back here out of the player's own. */
final class Image {
  private static byte[] asset(Context c, String name) throws IOException { try (InputStream in = c.getAssets().open(name)) { return in.readAllBytes(); } }
  private static MessageDigest sha() { try { return MessageDigest.getInstance("SHA-256"); } catch (NoSuchAlgorithmException e) { throw new RuntimeException(e); } }
  /** Whether this is the program that the app needs. */
  static boolean fits(Context c, byte[] program) throws IOException {
    ByteBuffer h = ByteBuffer.wrap(asset(c, "holes.bin")).order(ByteOrder.LITTLE_ENDIAN);
    int n = h.getInt(); byte[] sum = new byte[32]; h.get(sum); h.position(68);
    MessageDigest d = sha();
    for (int i = 0; i < n; i++) { h.getInt(); int from = h.getInt(), size = h.getInt(); if (from + size > program.length) return false; d.update(program, from, size); }
    return Arrays.equals(sum, d.digest());
  }
  static void make(Context c, File program, File to) throws IOException {
    byte[] image = asset(c, "game.macho"), own = Files.readAllBytes(program.toPath());
    ByteBuffer h = ByteBuffer.wrap(asset(c, "holes.bin")).order(ByteOrder.LITTLE_ENDIAN);
    int n = h.getInt(); byte[] sum = new byte[32]; h.position(36); h.get(sum);
    for (int i = 0; i < n; i++) { int at = h.getInt(), from = h.getInt(), size = h.getInt(); if (from + size > own.length) throw new IOException(program.getName()); System.arraycopy(own, from, image, at, size); }
    if (!Arrays.equals(sum, sha().digest(image))) throw new IOException(program.getName());
    try (OutputStream out = new FileOutputStream(to)) { out.write(image); }
  }
}
