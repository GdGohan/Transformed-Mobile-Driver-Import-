package nl.sasrt;

import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;

/** In the player's own copy of the app (Own): takes over from the shared app, and has Android take that away. */
final class TakeOver {
  private final LauncherActivity launcher;
  private final FileIntake fileIntake;

  TakeOver(LauncherActivity launcher, FileIntake fileIntake) {
    this.launcher = launcher;
    this.fileIntake = fileIntake;
  }

  /** At its first start: goes on with what was chosen in the shared app (OwnAppMaker). */
  void takeWhatWasChosen() {
    Own.key(launcher); // (kept for the updates, as long as the shared app is there)
    boolean[] isFolder = launcher.getIntent().getBooleanArrayExtra(OwnAppMaker.FOLDERS);
    ClipData clip = launcher.getIntent().getClipData();
    if (isFolder == null || clip == null || clip.getItemCount() != isFolder.length || launcher.files().isReady()) {
      return;
    }
    MenuView menu = launcher.menu();
    menu.status.copied = 0;
    menu.status.copying = Words.say("Getting ready..."); // (the copying screen at once)
    menu.showCopying(false);
    launcher.keepScreenOn(true);
    new Thread(() -> {
      String problem = lookAtAll(clip, isFolder);
      launcher.later.post(() -> goOn(problem));
    }).start();
  }

  /** What is wrong with the last of them that isn't good, or null. */
  private String lookAtAll(ClipData clip, boolean[] isFolder) {
    String problem = null;
    for (int i = 0; i < isFolder.length; i++) {
      String found = launcher.files().look(clip.getItemAt(i).getUri(), isFolder[i]);
      if (found != null) {
        problem = found;
      }
    }
    return problem;
  }

  private void goOn(String problem) {
    if (problem == null && launcher.files().canCopy()) {
      fileIntake.copy();
      return;
    }
    launcher.keepScreenOn(false);
    MenuView menu = launcher.menu();
    menu.status.copying = null;
    menu.status.problem = problem;
    menu.show(MenuView.Page.FILES);
  }

  /** The app that it was made of goes. Only Android asks about it, once at each start until it is gone. */
  void sendSharedAppAway() {
    if (!Own.isRunning(launcher) || !Own.isInstalled(launcher, Own.SHARED) || Own.key(launcher) == null) {
      return;
    }
    launcher.startActivity(new Intent(Intent.ACTION_DELETE, Uri.parse("package:" + Own.SHARED)));
    // both have the same name: without this it looks as if the new one goes
    launcher.showOverAll(Words.say("This is the old app. The new one stays."));
  }
}
