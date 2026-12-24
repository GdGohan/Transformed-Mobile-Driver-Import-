package nl.sasrt;

import android.util.Log;
import nl.sasrt.common.Words;
import nl.sasrt.install.AppInstaller;
import nl.sasrt.install.Own;
import nl.sasrt.install.Updater;
import nl.sasrt.menu.MenuView;

/**
 * Once the game's files are there: replaces the app by the one with the icon of the player's iOS version (Own). Android
 * closes the app for it, and the player opens it again.
 *
 * <p>The player can't go on without: as long as the app that runs is not that one, each start ends here. Only with an
 * iOS version whose icon this app does not know there is nothing to install.
 */
final class IconTaker {
  /** The time to read what is said before the app closes. */
  private static final long READING = 5000;

  private final LauncherActivity launcher;
  private final InstallPermission permission;

  IconTaker(LauncherActivity launcher, InstallPermission permission) {
    this.launcher = launcher;
    this.permission = permission;
  }

  /** Otherwise: what to do when there is nothing to replace. */
  void takeOr(Runnable otherwise) {
    if (Own.isRunning(launcher) || !Own.isPossible(launcher)) {
      otherwise.run();
      return;
    }
    MenuView menu = launcher.menu();
    menu.status.isTakingIcon = true;
    menu.status.copied = 1;
    menu.status.copying = Words.say("Everything is ready");
    menu.showCopying(menu.usesPad());
    if (permission.isGiven()) {
      launcher.keepScreenOn(true);
      launcher.later.postDelayed(this::install, READING);
    } else {
      letPlayerInstall();
    }
  }

  /** Shows the button for it. */
  private void letPlayerInstall() {
    MenuView menu = launcher.menu();
    menu.status.install = () -> permission.askAndDo(this::install);
    menu.invalidate();
  }

  private void install() {
    if (launcher.isDestroyed()) {
      return;
    }
    MenuView menu = launcher.menu();
    menu.status.install = null;
    menu.status.problem = null;
    menu.invalidate();
    launcher.keepScreenOn(true);
    new Thread(() -> {
      Updater.installOwn(launcher.getApplicationContext(), end -> launcher.later.post(() -> onInstaller(end)));
    }).start();
  }

  /** What Android's installer says (AppInstaller). When it worked, this app is gone by then. */
  private void onInstaller(String end) {
    if (end == AppInstaller.IS_ASKING || end.equals(AppInstaller.IS_THERE) || launcher.isDestroyed()) {
      return;
    }
    Log.w("sasrt", "the icon: " + end);
    launcher.keepScreenOn(false);
    launcher.menu().status.problem = Words.say("The app was not installed.");
    letPlayerInstall();
  }
}
