package nl.sasrt;

import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.util.Log;
import java.util.ArrayList;
import java.util.List;

/**
 * In the shared app, before anything is copied: has the phone make the app with the player's own icon (Own), which then
 * does the rest. This asks nothing itself: only Android does.
 */
final class OwnAppMaker {
  /** The extra of the intent that says of each chosen thing whether it is a folder; the things are in its clip data. */
  static final String FOLDERS = "folders";

  /** How much of the bar is for the first screen, and where it is when only the package has to be made. */
  private static final int FIRST_SCREEN_PERCENT = 60;
  private static final float FIRST_SCREEN_MADE = .8f;
  /** The shared app stays behind the new one while that comes up. */
  private static final long STAY = 2000;

  private final LauncherActivity launcher;
  private final InstallPermission permission;
  /** The app is installed, but this one is not in front to hand over to it. */
  private boolean isReady;

  OwnAppMaker(LauncherActivity launcher, InstallPermission permission) {
    this.launcher = launcher;
    this.permission = permission;
  }

  /** Instead: what to do when the iOS version has no icon that can be used. */
  void start(Runnable instead) {
    permission.askAndDo(() -> make(instead));
  }

  private void make(Runnable instead) {
    MenuView menu = launcher.menu();
    menu.status.problem = null;
    menu.status.copied = 0;
    menu.status.isMakingOwnApp = true;
    menu.status.copying = Words.say("Getting ready...");
    menu.show(MenuView.Page.FILES);
    launcher.keepScreenOn(true);
    new Thread(() -> {
      byte[] icon = launcher.files().icon();
      if (icon == null) {
        launcher.later.post(() -> {
          stopShowing();
          instead.run();
        });
        return;
      }
      launcher.files().makeFirstScreen(new FirstScreenProgress());
      showCopied(FIRST_SCREEN_MADE);
      Updater.makeOwn(launcher.getApplicationContext(), icon, end -> launcher.later.post(() -> onInstaller(end)));
    }).start();
  }

  private void stopShowing() {
    launcher.menu().status.isMakingOwnApp = false;
    launcher.menu().status.copying = null;
  }

  /** From any thread. */
  private void showCopied(float copied) {
    launcher.later.post(() -> {
      launcher.menu().status.copied = copied;
      launcher.menu().invalidate();
    });
  }

  private final class FirstScreenProgress implements GameFiles.Progress {
    private int shown;

    @Override
    public void at(String what, long bytes, long of) {
      int percent = (int) (bytes * FIRST_SCREEN_PERCENT / of);
      if (percent != shown) {
        shown = percent;
        showCopied(percent / 100f);
      }
    }

    @Override
    public void hasLook() {
    }

    @Override
    public void hasSound() {
    }
  }

  /** What Android's installer says: see AppInstaller. */
  private void onInstaller(String end) {
    if (launcher.isDestroyed()) {
      return;
    }
    MenuView menu = launcher.menu();
    if (end == AppInstaller.IS_ASKING) {
      menu.status.copied = 1;
      menu.status.copying = Words.say("Android is asking...");
      menu.invalidate();
      return;
    }
    launcher.keepScreenOn(false);
    if (end.equals(AppInstaller.IS_THERE)) {
      menu.status.copying = Words.say("Getting ready...");
      menu.invalidate();
      isReady = true;
      if (launcher.isInFront()) {
        handOver();
      }
      return;
    }
    stopShowing();
    menu.status.problem = end; // (the button to start is still there)
    menu.invalidate();
  }

  boolean handOverIfReady() {
    if (!isReady) {
      return false;
    }
    handOver();
    return true;
  }

  /** The own app goes on with what the player chose here. */
  void handOver() {
    isReady = false;
    launcher.files().drop();
    // just as its icon starts it: that then comes back to this screen, and does not open another
    Intent intent = new Intent(Intent.ACTION_MAIN)
                        .addCategory(Intent.CATEGORY_LAUNCHER)
                        .setClassName(Own.MINE, LauncherActivity.class.getName())
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_NO_ANIMATION);
    try {
      addChosen(intent);
    } catch (SecurityException e) {
      Log.w("sasrt", "hand over", e); // (the player then chooses them again there)
    }
    launcher.startActivity(intent);
    if (launcher.menu() == null) {
      launcher.finishAndRemoveTask();
    } else {
      launcher.later.postDelayed(launcher::finishAndRemoveTask, STAY);
    }
  }

  /** Lets the own app read what was chosen, and tells it what that is. */
  private void addChosen(Intent intent) {
    List<Uri> chosen = new ArrayList<>(launcher.files().chosen.keySet());
    boolean[] isFolder = new boolean[chosen.size()];
    ClipData clip = null;
    for (int i = 0; i < isFolder.length; i++) {
      Uri uri = chosen.get(i);
      isFolder[i] = launcher.files().chosen.get(uri);
      int allInIt = isFolder[i] ? Intent.FLAG_GRANT_PREFIX_URI_PERMISSION : 0;
      launcher.grantUriPermission(Own.MINE, uri, Intent.FLAG_GRANT_READ_URI_PERMISSION | allInIt);
      if (clip == null) {
        clip = ClipData.newRawUri("", uri);
      } else {
        clip.addItem(new ClipData.Item(uri));
      }
    }
    if (clip != null) {
      intent.putExtra(FOLDERS, isFolder).setClipData(clip);
    }
  }
}
