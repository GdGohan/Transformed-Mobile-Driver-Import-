package nl.sasrt;

import android.content.Context;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;

/** The look of the game's own menus and the iOS version's buttons and race screen, made on the phone out of the player's own files (host/art.cpp). None of it comes with the app. */
final class Art {
  /** Goes up when an update of the app makes them in another way: they are then made anew, out of the files that are on the phone. */
  private static final int VERSION = 3;
  /** What is kept of the iOS version. */
  static final String[] IOS = {"ioshud_elements/ioshud_elements_en", "iostrack_intro/iostrack_intro_en", "iostrack_intro/iostrack_intro_fr", "iostrack_intro/iostrack_intro_ge", "iostrack_intro/iostrack_intro_it", "iostrack_intro/iostrack_intro_sp",
    "pausemenu/pausemenu_en", "pausemenu/pausemenu_fr", "pausemenu/pausemenu_ge", "pausemenu/pausemenu_it", "pausemenu/pausemenu_sp",
    "ioscommonprojects/ioscommonprojects_en", "ioscommonprojects/ioscommonprojects_fr", "ioscommonprojects/ioscommonprojects_ge", "ioscommonprojects/ioscommonprojects_it", "ioscommonprojects/ioscommonprojects_sp"};
  static { System.loadLibrary("sasrt"); }
  private static native String menu(String data, String out);
  private static native String touch(String data, String ios, String out);
  /** Where a file is in a pack: the pack's number, the place in it and the size; null when it is not there. */
  static native long[] find(byte[] toc, String name);
  /** How large each part of a pack has to be, by its list; null when that is not one. */
  static native long[] sizes(byte[] toc);
  static native void unpack64(int from, long at, long size, int to);

  private final File own;
  Art(Context c) { this(c.getFilesDir()); }
  Art(File folder) { own = folder; }
  File menu() { return new File(own, "menu"); }
  File ios(String name) { return new File(own, "ios/" + name.substring(name.indexOf('/') + 1) + ".sip"); }
  private File stamp(String what) { return new File(own, what + "." + VERSION); }
  boolean hasMenu() { return stamp("menu_made").isFile(); }
  boolean hasTouch() { return stamp("touch_made").isFile(); }
  boolean hasIos() { for (String n : IOS) if (!ios(n).isFile()) return false; return true; }
  /** Makes the start screen's pictures and letters; needs only the PC version's Frontend pack. */
  void makeMenu(File data) throws IOException { menu().mkdirs(); say(menu(data.getPath(), menu().getPath())); GameFiles.settle(menu()); mark("menu_made"); }
  /** Makes the touch buttons, the race screen and the pause menu; needs also what is kept of the iOS version. */
  void makeTouch(File data) throws IOException { say(touch(data.getPath(), new File(own, "ios").getPath(), own.getPath())); GameFiles.settle(new File(own, "touch_ios.tex"), new File(own, "hud_ios.bin"), new File(own, "intro_ios.bin"), new File(own, "pause_ios.bin")); mark("touch_made"); }
  /** The menu's pictures came from the shared app, out of the same files (Ready): they need not be made again once those are copied. */
  void given() throws IOException { Files.write(new File(own, "menu_given").toPath(), new byte[0]); mark("menu_made"); }
  boolean wasGiven() { return new File(own, "menu_given").delete(); }
  void forgetTouch() { stamp("touch_made").delete(); }
  private static void say(String wrong) throws IOException { if (wrong != null) throw new IOException(wrong); }
  private void mark(String what) throws IOException { for (int v = 1; v < VERSION; v++) new File(own, what + "." + v).delete(); Files.write(stamp(what).toPath(), new byte[0]); }
}
