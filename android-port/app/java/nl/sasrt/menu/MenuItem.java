package nl.sasrt.menu;

import android.graphics.RectF;
import java.util.function.IntConsumer;
import nl.sasrt.sound.Sound;

/** Something on a page that can be pressed. */
final class MenuItem {
  final RectF area = new RectF();
  /** Its place among the page's items. */
  final int index;
  /** What it does, for the line at the bottom. */
  final String help;
  /** Null: this one makes no sound. */
  String sound = Sound.SELECT;
  /** What a press does; null for a setting with values. */
  final Runnable action;

  // ---- for a setting
  /** Goes one value back (-1) or further (1). */
  IntConsumer step;
  /** Where its arrows are: back between the first two, further from the last on. */
  float lowerFrom;
  float lowerUntil;
  float higherFrom;
  /** Whether it lies in the list that scrolls. */
  boolean isInList;

  MenuItem(int index, String help, Runnable action) {
    this.index = index;
    this.help = help;
    this.action = action;
  }

  void press() {
    if (sound != null) {
      Sound.make(sound);
    }
    action.run();
  }
}
