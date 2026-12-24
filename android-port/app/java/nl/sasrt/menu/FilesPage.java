package nl.sasrt.menu;

import android.graphics.Canvas;
import android.graphics.Color;
import nl.sasrt.files.GameFiles;

/** The game's files: where they come from, and whether they are there; and the player's progress as a file. */
final class FilesPage extends MenuPage {
  private static final float TOP = 122;
  private static final float BOTTOM = 490;
  /** What there is to say about another iOS version when its buttons don't fit. */
  static final String NO_TOUCH =
      "This iOS version does not have the buttons that the app knows, so you get the Windows ones. Choose iOS version 2.0 for the iOS buttons.";

  private final GameFiles files;

  FilesPage(MenuView menu) {
    super(menu);
    files = menu.files;
  }

  @Override
  void draw(Canvas canvas) {
    painter.drawHeading(canvas, say("FILES"), say("From your own copies of the game"));
    boolean hasPc = files.missing() == null;
    boolean hasIos = files.art.hasIos();
    boolean isLooking = status.looking != null;
    boolean isSomethingToCopy = files.canCopy();
    boolean canCopy = isSomethingToCopy && !isLooking;
    float middle = layout.width / 2;
    float half = Math.min(middle - layout.left, 560);
    drawVersion(canvas, middle - half, middle - 11, say("PC VERSION"),
        say("The folder of Sonic & All-Stars Racing Transformed from your PC, or a .zip, .7z or .rar of it. About 8 GB."),
        files.isPcChosen(), hasPc);
    drawVersion(canvas, middle + 11, middle + half, say("IOS VERSION"),
        say("The .ipa of the iOS version, or a folder, .zip, .7z or .rar with it. The touch buttons and the race screen come from it."),
        files.isIosChosen(), hasIos);
    painter.setTextColour(status.problem != null && !isLooking ? MenuPainter.GOLD : Color.WHITE);
    String message = message(isSomethingToCopy, hasPc && hasIos);
    painter.wrap(canvas, message, middle, canCopy ? 526 : 548, half * 2 - 20, 17, 26, Letters.ROUND_X);
    if (canCopy) {
      float top = status.problem == null ? 526 : 572;
      float bottom = status.problem == null ? 588 : 628;
      button(canvas, middle - 230, top, middle + 230, bottom, say("START COPYING"), true,
          say("Copies what the game needs and gets everything ready"), menu.host::copyFiles);
    }
    if (!isLooking) {
      drawSaveButtons(canvas);
    }
  }

  /** What there is to do, or what went wrong. */
  private String message(boolean isSomethingToCopy, boolean hasBoth) {
    if (status.looking != null) {
      return status.looking;
    }
    if (status.problem != null) {
      return status.problem;
    }
    if (isSomethingToCopy) {
      return "";
    }
    if (!hasBoth) {
      return say("Choose both. What you chose stays as it is.");
    }
    if (files.art.lacksTouch()) {
      return say(NO_TOUCH);
    }
    if (files.hasSpeech(options.gameLanguage.language())) {
      return say("The game is ready. There is nothing to do.");
    }
    return say(
        "The game is ready. Only the speech (%s) is still missing: choose your PC version again. Only what is missing is copied.",
        options.gameLanguage.languageName());
  }

  /** One of the two versions, with whether it is there and the buttons to choose it. */
  private void drawVersion(
      Canvas canvas, float left, float right, String name, String about, boolean isChosen, boolean isThere) {
    painter.drawPanel(canvas, left, TOP, right, BOTTOM, name);
    painter.setTextColour(Color.WHITE);
    painter.wrap(canvas, about, left + 26, 208, right - left - 52, 17, 28, Letters.FROM_X);
    boolean isGood = isChosen || isThere;
    if (isGood) {
      painter.drawTick(canvas, left + 38, 382, 13);
    }
    String state = isChosen ? say("Found") : isThere ? say("On the device") : say("Still needed");
    painter.drawText(canvas, state, left + (isGood ? 62 : 26), 388, 18, Letters.FROM_X,
        isGood ? MenuPainter.GREEN : MenuPainter.GOLD);
    float middle = (left + right) / 2;
    boolean isLit = !isGood && status.looking == null;
    button(canvas, left + 20, 414, middle - 7, 470, say("CHOOSE FILE"), isLit, say("Choose a file on the device"),
        () -> chooseWith(menu.host::chooseFile));
    button(canvas, middle + 7, 414, right - 20, 470, say("CHOOSE FOLDER"), isLit, say("Choose a folder on the device"),
        () -> chooseWith(menu.host::chooseFolder));
  }

  /** Not while the app still looks at the last choice. */
  private void chooseWith(Runnable choose) {
    if (status.looking == null) {
      choose.run();
    }
  }

  /** The last items: the first thing on this page is choosing the files. */
  private void drawSaveButtons(Canvas canvas) {
    float right = layout.right;
    button(canvas, right - 532, 46, right - 272, 98, say("EXPORT SAVE"), false,
        say("Puts your progress in a file, for another device or the PC version"), menu.host::exportSave);
    button(canvas, right - 260, 46, right, 98, say("LOAD SAVE"), false,
        say("Takes your progress from such a file, also from the PC version"), menu.host::importSave);
  }
}
