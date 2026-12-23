package nl.sasrt;

import android.app.Activity;
import android.content.Context;
import android.content.pm.ActivityInfo;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.view.Display;

/** The app's picture always lies on its side. On a phone Android turns the screen for an app that asks for it. On a large screen (a tablet, a phone that was folded open) it may
 * not: held upright, it would show the app small, in the middle. There the app takes the screen as it is, and turns its own picture by a quarter: x goes down the screen and y to the left. */
final class Lying {
  static boolean large(Activity a) { return whole(a).getResources().getConfiguration().smallestScreenWidthDp >= 600; }
  /** Asks for what suits the screen: from onCreate, and when the screen has become another one. */
  static void ask(Activity a) { a.setRequestedOrientation(large(a) ? ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR : ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE); }
  /** The screen itself, not the part of it that Android has given the app. */
  static Display screen(Activity a) { return a.getApplicationContext().getSystemService(DisplayManager.class).getDisplay(Display.DEFAULT_DISPLAY); }
  private static Context whole(Activity a) { return a.getApplicationContext().createDisplayContext(screen(a)); }
  static String size(Activity a) { Point p = new Point(); screen(a).getRealSize(p); return Math.max(p.x, p.y) + "x" + Math.min(p.x, p.y); }
}
