package nl.sasrt.settings;

import static nl.sasrt.common.Words.say;

import android.content.Context;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

/**
 * Where the player has put the touch buttons of one of the two layouts, and how large they are. In a file of its own, as
 * the player moves them in the game's process (ButtonEditor).
 */
public final class ButtonPlaces {
  // As the game numbers them (TouchEdits.h).
  public static final int WHEEL = 0;
  public static final int BUTTONS = 6;
  private static final String WHEEL_STAYS = "wheelstays";

  private final File file;
  public final boolean isWindows;
  /** From the button's own place, in widths and heights of the 16:9 area. */
  public final float[] across = new float[BUTTONS];
  public final float[] down = new float[BUTTONS];
  /** 1: its own size. */
  public final float[] size = new float[BUTTONS];
  /** Of the mobile layout: the wheel doesn't come to the thumb. */
  public boolean wheelStays;

  public ButtonPlaces(Context context, boolean isWindows) {
    this.isWindows = isWindows;
    file = file(context, isWindows);
    restore();
    try {
      if (file.exists()) {
        read(Files.readAllLines(file.toPath()));
      }
    } catch (IOException | IllegalArgumentException e) {
      Log.w("sasrt", "the buttons' places: " + e);
      restore();
    }
  }

  private static File file(Context context, boolean isWindows) {
    return new File(context.getFilesDir(), isWindows ? "buttons_windows.txt" : "buttons_mobile.txt");
  }

  /** Whether the player changed anything: otherwise there is no file. */
  static boolean areChanged(Context context, boolean isWindows) {
    return file(context, isWindows).exists();
  }

  private void read(List<String> lines) {
    for (String line : lines) {
      if (line.equals(WHEEL_STAYS)) {
        wheelStays = true;
        continue;
      }
      String[] parts = line.split(":");
      int button = Integer.parseInt(parts[0]);
      if (button >= 0 && button < BUTTONS && parts.length == 4) {
        across[button] = Float.parseFloat(parts[1]);
        down[button] = Float.parseFloat(parts[2]);
        size[button] = Float.parseFloat(parts[3]);
      }
    }
  }

  public void restore() {
    Arrays.fill(across, 0);
    Arrays.fill(down, 0);
    Arrays.fill(size, 1);
    wheelStays = false;
  }

  private boolean isChanged(int button) {
    return across[button] != 0 || down[button] != 0 || size[button] != 1;
  }

  private boolean isChanged() {
    for (int i = 0; i < BUTTONS; i++) {
      if (isChanged(i)) {
        return true;
      }
    }
    return wheelStays;
  }

  /** "button:across:down:size" of each that was changed. */
  private String text(String separator) {
    StringBuilder text = new StringBuilder();
    for (int i = 0; i < BUTTONS; i++) {
      if (isChanged(i)) {
        text.append(text.length() == 0 ? "" : separator)
            .append(String.format(Locale.ROOT, "%d:%.4f:%.4f:%.3f", i, across[i], down[i], size[i]));
      }
    }
    return text.toString();
  }

  public void save() {
    String text = text("\n") + (wheelStays ? "\n" + WHEEL_STAYS : "");
    try {
      if (isChanged()) {
        Files.write(file.toPath(), text.trim().getBytes());
      } else {
        file.delete();
      }
    } catch (IOException e) {
      Log.w("sasrt", "the buttons' places: " + e);
    }
  }

  /** For the game; ends with a space when there is anything. */
  String environment() {
    String places = text(";");
    return (places.isEmpty() ? "" : "SART_BUTTONS=" + places + " ") + (wheelStays ? "SART_WHEELSTAYS=1 " : "");
  }

  public String name(int button) {
    return say(new String[] {"Steering wheel", isWindows ? "Drift" : "Drift and stunts", "Item", "Pause", "Stunts",
        "Look back"}[button]);
  }
}
