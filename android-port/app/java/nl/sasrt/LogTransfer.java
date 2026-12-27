package nl.sasrt;

import android.content.Intent;
import android.net.Uri;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import nl.sasrt.common.SafeFiles;
import nl.sasrt.common.Words;

/** What the game wrote down of its last start (run.log), put where the player can add it to a report. */
final class LogTransfer {
  private static final String NAME = "run.log";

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

  void saveTo(Uri file) {
    new Thread(() -> {
      String end;
      try {
        SafeFiles.write(launcher, file, Files.readAllBytes(log().toPath()));
        end = Words.say("The log is saved. Add that file to your report on GitHub.");
      } catch (IOException | RuntimeException e) {
        end = Words.say("That did not work: %s", e.getMessage());
      }
      String told = end;
      launcher.later.post(() -> launcher.tell(Words.say("SAVE LOG"), told));
    }).start();
  }
}
