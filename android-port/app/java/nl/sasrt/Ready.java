package nl.sasrt;

import android.content.Context;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.file.Files;

/** All that the copying screen needs, its pictures, letters, music and sounds: the shared app makes it out of what the player chose, and the copy with the player's icon (Own) takes it over, so that this opens with it at once.
 * One file goes over: for each file its name, its size and what is in it. */
final class Ready {
  static final String NAME = "ready";
  static File file(Context c) { return new File(c.getCacheDir(), "ready.bin"); }
  /** In the shared app: puts these folders (menu, sound) together. */
  static void pack(File from, File to) throws IOException {
    File part = new File(to.getPath() + ".part");
    try (DataOutputStream out = new DataOutputStream(new BufferedOutputStream(new FileOutputStream(part), 1 << 18))) { for (String n : new String[] {"menu", "sound"}) add(out, new File(from, n), n); out.writeUTF(""); }
    if (!part.renameTo(to)) throw new IOException(to.getName());
  }
  private static void add(DataOutputStream out, File f, String n) throws IOException {
    if (f.isDirectory()) { File[] all = f.listFiles(); java.util.Arrays.sort(all); for (File x : all) add(out, x, n + "/" + x.getName()); return; }
    byte[] d = Files.readAllBytes(f.toPath()); out.writeUTF(n); out.writeInt(d.length); out.write(d);
  }
  /** In the copy, before its first screen: takes it over from the shared app, when that has it. */
  static void take(Context c, Art art) {
    File own = c.getFilesDir();
    if (art.hasMenu() || !Own.installed(c, Own.SHARED) || Own.key(c) == null) return;
    long since = android.os.SystemClock.uptimeMillis();
    try (ParcelFileDescriptor p = c.getContentResolver().openFileDescriptor(Uri.parse("content://" + Own.SHARED + ".key/" + NAME), "r")) {
      if (p == null) return;
      DataInputStream in = new DataInputStream(new BufferedInputStream(new java.io.FileInputStream(p.getFileDescriptor()), 1 << 18));
      File books = null; byte[] last = null;
      for (String n; !(n = in.readUTF()).isEmpty(); ) {
        if (!n.matches("(menu|sound)(/[\\w-]+)*/[\\w.-]+") || n.contains("..")) throw new IOException(n);
        byte[] d = new byte[in.readInt()]; in.readFully(d);
        File f = new File(own, n);
        if (n.endsWith("/books.bin")) { books = f; last = d; continue; }  // (this one says that the sound is there)
        f.getParentFile().mkdirs(); Files.write(f.toPath(), d);
      }
      GameFiles.settle(new File(own, "menu"), new File(own, "sound"));
      if (books != null) GameFiles.write(books, last);
      art.given();
      android.util.Log.i("sasrt", "the copying screen taken over in " + (android.os.SystemClock.uptimeMillis() - since) + " ms");
    } catch (IOException | RuntimeException e) { android.util.Log.w("sasrt", "nothing ready: " + e); }  // (then it makes it itself, while it copies)
  }
}
