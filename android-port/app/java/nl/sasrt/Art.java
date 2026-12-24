package nl.sasrt;

import android.content.Context;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;

/**
 * The look of the game's own menus and the iOS version's buttons and race screen, made on the phone out of the player's
 * own files (host/art; what it makes is checked by test/art_test.py). None of it comes with the app.
 *
 * <p>An empty file marks what has been made, such as menu_made.3, with the version of the way it was made.
 */
final class Art {
  /**
   * Goes up when an update of the app makes them in another way: they are then made anew, out of the files that are on
   * the phone.
   */
  private static final int VERSION = 3;

  /** What is kept of the iOS version. */
  static final String[] IOS = {"ioshud_elements/ioshud_elements_en", "iostrack_intro/iostrack_intro_en",
      "iostrack_intro/iostrack_intro_fr", "iostrack_intro/iostrack_intro_ge", "iostrack_intro/iostrack_intro_it",
      "iostrack_intro/iostrack_intro_sp", "pausemenu/pausemenu_en", "pausemenu/pausemenu_fr", "pausemenu/pausemenu_ge",
      "pausemenu/pausemenu_it", "pausemenu/pausemenu_sp", "ioscommonprojects/ioscommonprojects_en",
      "ioscommonprojects/ioscommonprojects_fr", "ioscommonprojects/ioscommonprojects_ge",
      "ioscommonprojects/ioscommonprojects_it", "ioscommonprojects/ioscommonprojects_sp"};

  private static final String MENU_MADE = "menu_made";
  private static final String TOUCH_MADE = "touch_made";
  private static final String MENU_GIVEN = "menu_given";

  static {
    System.loadLibrary("sasrt");
  }

  // These two give what went wrong, or null.

  private static native String menu(String data, String out);

  private static native String touch(String data, String ios, String out);

  /** Where a file is in a pack: the pack's number, the place in it and the size; null when it is not there. */
  static native long[] find(byte[] toc, String name);

  /** How large each part of a pack has to be, by its list; null when that is not one. */
  static native long[] sizes(byte[] toc);

  /** Unpacks Deflate64 from one open file to another, and closes both. */
  static native void unpack64(int from, long place, long size, int to);

  private final File folder;

  Art(Context context) {
    this(context.getFilesDir());
  }

  Art(File folder) {
    this.folder = folder;
  }

  /** Where the start screen's pictures and letters are. */
  File menu() {
    return new File(folder, "menu");
  }

  /** Where one of the IOS files is kept. */
  File ios(String name) {
    return new File(folder, "ios/" + name.substring(name.indexOf('/') + 1) + ".sip");
  }

  boolean hasMenu() {
    return mark(MENU_MADE, VERSION).isFile();
  }

  boolean hasTouch() {
    return mark(TOUCH_MADE, VERSION).isFile();
  }

  boolean hasIos() {
    for (String name : IOS) {
      if (!ios(name).isFile()) {
        return false;
      }
    }
    return true;
  }

  /** Makes the start screen's pictures and letters; needs only the PC version's Frontend pack. */
  void makeMenu(File data) throws IOException {
    menu().mkdirs();
    failIf(menu(data.getPath(), menu().getPath()));
    SafeFiles.settle(menu());
    setMark(MENU_MADE);
  }

  /** Makes the touch buttons, the race screen and the pause menu; needs also what is kept of the iOS version. */
  void makeTouch(File data) throws IOException {
    failIf(touch(data.getPath(), new File(folder, "ios").getPath(), folder.getPath()));
    SafeFiles.settle(new File(folder, "touch_ios.tex"), new File(folder, "hud_ios.bin"),
        new File(folder, "intro_ios.bin"), new File(folder, "pause_ios.bin"));
    setMark(TOUCH_MADE);
  }

  /**
   * The menu's pictures came from the shared app, out of the same files (Ready): they need not be made again once those
   * are copied.
   */
  void menuWasGiven() throws IOException {
    Files.write(new File(folder, MENU_GIVEN).toPath(), new byte[0]);
    setMark(MENU_MADE);
  }

  /** Whether they came that way; it is told only once. */
  boolean takeMenuWasGiven() {
    return new File(folder, MENU_GIVEN).delete();
  }

  void forgetTouch() {
    mark(TOUCH_MADE, VERSION).delete();
  }

  private static void failIf(String problem) throws IOException {
    if (problem != null) {
      throw new IOException(problem);
    }
  }

  private File mark(String what, int version) {
    return new File(folder, what + "." + version);
  }

  private void setMark(String what) throws IOException {
    for (int older = 1; older < VERSION; older++) {
      mark(what, older).delete();
    }
    Files.write(mark(what, VERSION).toPath(), new byte[0]);
  }
}
