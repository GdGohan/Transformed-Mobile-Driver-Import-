package nl.sasrt;

import android.content.Context;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Map;

/**
 * In the shared app: makes what the copying screen of the copy with the player's icon needs (Ready), out of the PC
 * version that was chosen.
 */
final class FirstScreen {
  private static final long SPACE_TO_LEAVE = 200L << 20;

  /**
   * Whether it was made; if not, the copy does it itself. It is not made out of an archive that is only read from front
   * to back: that would take as long as the copying itself.
   */
  static boolean make(Context context, Map<String, SuppliedFile> pc, GameFiles.Progress progress) {
    File work = new File(context.getCacheDir(), "work");
    File made = Ready.file(context);
    made.delete();
    SafeFiles.wipe(work);
    if (pc == null || pc.get(PcVersion.PROGRAM).isInOrder()) {
      return false;
    }
    try {
      long size = pc.get(PcVersion.FRONTEND_LIST).size + pc.get(PcVersion.FRONTEND_PART).size;
      if (context.getCacheDir().getUsableSpace() < size + SPACE_TO_LEAVE) {
        return false;
      }
      SoundMaker sound = new SoundMaker(pc, work);
      sound.start();
      try {
        copyFrontend(pc, work, size, progress);
        new Art(work).makeMenu(new File(work, "Data"));
      } finally {
        sound.waitForIt();
      }
      if (sound.problem != null) {
        throw new IOException(sound.problem);
      }
      Ready.pack(work, made);
      return true;
    } catch (IOException | RuntimeException e) {
      Log.w("sasrt", "not ready", e);
      return false;
    } finally {
      SafeFiles.wipe(work);
    }
  }

  /** Works at the same time as the pictures: out of a .zip each takes some ten seconds. */
  private static final class SoundMaker {
    Exception problem;
    private final Thread thread;

    SoundMaker(Map<String, SuppliedFile> pc, File work) {
      thread = new Thread(() -> {
        try {
          Sounds.make(
              pc.get(Sounds.BANKS)::open, pc.get(Sounds.STREAMS)::open, PcVersion.readProgram(pc), Sounds.folder(work));
        } catch (IOException | RuntimeException e) {
          problem = e;
        }
      });
    }

    void start() {
      thread.start();
    }

    void waitForIt() throws IOException {
      try {
        thread.join();
      } catch (InterruptedException e) {
        throw new IOException(e);
      }
    }
  }

  private static void copyFrontend(Map<String, SuppliedFile> pc, File folder, long size, GameFiles.Progress progress)
      throws IOException {
    byte[] block = new byte[1 << 20];
    long done = 0;
    for (String name : new String[] {PcVersion.FRONTEND_LIST, PcVersion.FRONTEND_PART}) {
      File file = new File(folder, name);
      file.getParentFile().mkdirs();
      try (InputStream in = pc.get(name).open(); OutputStream out = new FileOutputStream(file)) {
        int count;
        while ((count = in.read(block)) > 0) {
          out.write(block, 0, count);
          done += count;
          progress.at(null, done, size);
        }
      }
    }
  }
}
