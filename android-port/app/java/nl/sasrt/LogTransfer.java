package nl.sasrt;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import nl.sasrt.common.SafeFiles;
import nl.sasrt.common.Words;
import nl.sasrt.install.Updater;

/** What the game wrote down of its last start (run.log), put where the player can add it to a report. */
final class LogTransfer {
  private static final String NAME = "run.log";
  private static final int MOST_ENDS = 5;

  private final LauncherActivity launcher;

  LogTransfer(LauncherActivity launcher) {
    this.launcher = launcher;
  }

  private File log() {
    return new File(launcher.getExternalFilesDir(null), NAME);
  }

  void offer() {
    if (log().length() == 0) {
      launcher.tell(Words.say("SAVE LOG"), Words.say("There is no log yet. Start the game first."));
      return;
    }
    Intent newFile = new Intent(Intent.ACTION_CREATE_DOCUMENT)
                         .addCategory(Intent.CATEGORY_OPENABLE)
                         .setType("application/octet-stream")
                         .putExtra(Intent.EXTRA_TITLE, NAME);
    launcher.openChooser(newFile, LauncherActivity.SAVE_LOG);
  }

  /**
   * What the game cannot write down itself: on what it runs, and how its last starts ended. When Android stops it, for the
   * memory for instance, the log just breaks off.
   */
  private String aboutDevice() {
    ActivityManager manager = launcher.getSystemService(ActivityManager.class);
    ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
    manager.getMemoryInfo(memory);
    StringBuilder text = new StringBuilder();
    text.append(String.format(Locale.ROOT, "\n---- app %s, %s %s, Android %s, memory %d MB, of it free now %d MB\n",
        Updater.version(launcher), Build.MANUFACTURER, Build.MODEL, Build.VERSION.RELEASE, memory.totalMem >> 20,
        memory.availMem >> 20));
    int ends = 0;
    for (ApplicationExitInfo end : manager.getHistoricalProcessExitReasons(null, 0, 0)) { // (the last one first)
      if (end.getProcessName().endsWith(":game") && ++ends <= MOST_ENDS) { // (as the manifest calls it)
        String time = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT).format(new Date(end.getTimestamp()));
        text.append(String.format(Locale.ROOT, "game ended %s: %s, status %d, in memory %d MB, %s\n", time,
            nameOf(end.getReason()), end.getStatus(), end.getRss() >> 10, end.getDescription()));
      }
    }
    return text.toString();
  }

  private static String nameOf(int reason) {
    switch (reason) {
      case ApplicationExitInfo.REASON_EXIT_SELF:
        return "by itself";
      case ApplicationExitInfo.REASON_SIGNALED:
        return "by a signal";
      case ApplicationExitInfo.REASON_LOW_MEMORY:
        return "NOT ENOUGH MEMORY";
      case ApplicationExitInfo.REASON_CRASH_NATIVE:
      case ApplicationExitInfo.REASON_CRASH:
        return "CRASH";
      case ApplicationExitInfo.REASON_ANR:
        return "DID NOT ANSWER";
      default:
        return "reason " + reason;
    }
  }

  void saveTo(Uri file) {
    new Thread(() -> {
      String end;
      try {
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        all.write(Files.readAllBytes(log().toPath()));
        all.write(aboutDevice().getBytes(StandardCharsets.UTF_8));
        SafeFiles.write(launcher, file, all.toByteArray());
        end = Words.say("The log is saved. Add that file to your report on GitHub.");
      } catch (IOException | RuntimeException e) {
        end = Words.say("That did not work: %s", e.getMessage());
      }
      String told = end;
      launcher.later.post(() -> launcher.tell(Words.say("SAVE LOG"), told));
    }).start();
  }
}
