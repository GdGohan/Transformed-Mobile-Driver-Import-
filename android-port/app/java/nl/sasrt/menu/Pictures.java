package nl.sasrt.menu;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.File;
import java.io.IOException;
import nl.sasrt.settings.Options;

/** The start screen's own pictures, out of the game's menus (Art). SlotMachine and Parts have theirs themselves. */
final class Pictures {
  final Bitmap background;
  final Bitmap logo;
  final Bitmap gear;
  final Bitmap card;
  final Bitmap flag;
  final Bitmap star;
  final Bitmap globe;
  final Bitmap ribbon;
  /** One for each level. */
  final Bitmap[] medals = new Bitmap[Options.LEVELS.length];
  final Bitmap saveBack;
  final Bitmap saveRing;
  final Bitmap saveStar;
  final Bitmap saveDisk;

  Pictures(File folder) throws IOException {
    background = load(folder, "back");
    logo = load(folder, "logo");
    gear = load(folder, "gear");
    card = load(folder, "card");
    flag = load(folder, "flag");
    star = load(folder, "star");
    globe = load(folder, "globe");
    ribbon = load(folder, "ribbon");
    for (int i = 0; i < medals.length; i++) {
      medals[i] = load(folder, "medal" + i);
    }
    saveBack = load(folder, "save_back");
    saveRing = load(folder, "save_ring");
    saveStar = load(folder, "save_star");
    saveDisk = load(folder, "save_disk");
  }

  /** Reads a picture as it is, and ready to be drawn much smaller. */
  static Bitmap load(File folder, String name) throws IOException {
    BitmapFactory.Options asItIs = new BitmapFactory.Options();
    asItIs.inScaled = false;
    Bitmap picture = BitmapFactory.decodeFile(new File(folder, name + ".png").getPath(), asItIs);
    if (picture == null) {
      throw new IOException(name);
    }
    picture.setHasMipMap(true);
    return picture;
  }
}
