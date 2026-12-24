package nl.sasrt;

import android.content.Context;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.os.SystemClock;
import android.util.Log;
import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.util.Arrays;

/**
 * All that the copying screen needs, its pictures, letters, music and sounds: the shared app makes it out of what the
 * player chose (FirstScreen), and the copy with the player's icon (Own) takes it over, so that this opens with it at
 * once. One file goes over: for each file its name, its size and what is in it, and an empty name at the end.
 */
final class Ready {
  /** What the copy asks the shared app for (OwnKey). */
  static final String NAME = "ready";

  private static final String[] FOLDERS = {"menu", "sound"};
  /** Names that may come over: nothing may be written outside those two folders. */
  private static final String GOOD_NAME = "(menu|sound)(/[\\w-]+)*/[\\w.-]+";
  private static final int BUFFER_SIZE = 1 << 18;

  static File file(Context context) {
    return new File(context.getCacheDir(), "ready.bin");
  }

  /** In the shared app: puts the two folders together. */
  static void pack(File from, File to) throws IOException {
    File unfinished = new File(to.getPath() + SafeFiles.UNFINISHED);
    try (DataOutputStream out =
             new DataOutputStream(new BufferedOutputStream(new FileOutputStream(unfinished), BUFFER_SIZE))) {
      for (String folder : FOLDERS) {
        add(out, new File(from, folder), folder);
      }
      out.writeUTF("");
    }
    SafeFiles.rename(unfinished, to);
  }

  private static void add(DataOutputStream out, File file, String name) throws IOException {
    if (file.isDirectory()) {
      File[] inside = file.listFiles();
      Arrays.sort(inside);
      for (File each : inside) {
        add(out, each, name + "/" + each.getName());
      }
      return;
    }
    byte[] data = Files.readAllBytes(file.toPath());
    out.writeUTF(name);
    out.writeInt(data.length);
    out.write(data);
  }

  /** In the copy, before its first screen: takes it over from the shared app, when that has it. */
  static void take(Context context, Art art) {
    if (art.hasMenu() || !Own.isInstalled(context, Own.SHARED) || Own.key(context) == null) {
      return;
    }
    long since = SystemClock.uptimeMillis();
    Uri source = Uri.parse(Own.PROVIDER + "/" + NAME);
    try (ParcelFileDescriptor file = context.getContentResolver().openFileDescriptor(source, "r")) {
      if (file == null) {
        return;
      }
      unpack(new FileInputStream(file.getFileDescriptor()), context.getFilesDir());
      art.menuWasGiven();
      Log.i("sasrt", "the copying screen taken over in " + (SystemClock.uptimeMillis() - since) + " ms");
    } catch (IOException | RuntimeException e) {
      Log.w("sasrt", "nothing ready: " + e); // (then the copy makes it itself, while it copies)
    }
  }

  private static void unpack(FileInputStream from, File folder) throws IOException {
    DataInputStream in = new DataInputStream(new BufferedInputStream(from, BUFFER_SIZE));
    File codeBooks = null; // these are written last: they say that the sound is there (Sounds)
    byte[] codeBooksData = null;
    String name;
    while (!(name = in.readUTF()).isEmpty()) {
      if (!name.matches(GOOD_NAME) || name.contains("..")) {
        throw new IOException(name);
      }
      byte[] data = new byte[in.readInt()];
      in.readFully(data);
      File file = new File(folder, name);
      if (name.endsWith("/books.bin")) {
        codeBooks = file;
        codeBooksData = data;
        continue;
      }
      file.getParentFile().mkdirs();
      Files.write(file.toPath(), data);
    }
    SafeFiles.settle(new File(folder, FOLDERS[0]), new File(folder, FOLDERS[1]));
    if (codeBooks != null) {
      SafeFiles.write(codeBooks, codeBooksData);
    }
  }
}
