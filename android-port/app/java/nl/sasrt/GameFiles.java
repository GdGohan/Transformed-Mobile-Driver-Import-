package nl.sasrt;

import android.content.Context;
import android.net.Uri;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * The game's files, out of the player's own copies: the PC version, which is copied, and the iOS version, of which
 * only the touch buttons and the race screen are taken. Tells what is there, looks at what the player chooses
 * (PcVersion, IosVersion), and has it copied (FileCopier).
 */
final class GameFiles {
  /** How far the copying is. */
  interface Progress {
    /** The file that is copied now, or what is made, and how far all files together are. */
    void at(String what, long bytes, long of);

    /** The start screen's pictures are there. */
    void hasLook();

    /** And its sound. */
    void hasSound();
  }

  /** The end of the names of the files with speech, by the game's number of the language. */
  private static final String[] SPEECH = {"Eng", "Fra", "Ger", "Ita", "Spa"};

  private final Context context;
  final File folder;
  final Art art;
  private final List<Supply> open = new ArrayList<>();

  /** What was chosen and still has to be taken, by the name it gets here; null when there is none. */
  Map<String, SuppliedFile> pc;
  Map<String, SuppliedFile> ios;

  /**
   * What the player chose that was good, and whether each is a folder: the copy that the phone makes goes on with it.
   */
  final Map<Uri, Boolean> chosen = new LinkedHashMap<>();

  private boolean isFirstScreenMade;

  GameFiles(Context context) {
    this.context = context;
    folder = context.getExternalFilesDir(null);
    art = new Art(context);
  }

  // ---- what is there

  /** The first of the PC version's files that is not there, or null. */
  String missing() {
    for (String name : PcVersion.NEEDED) {
      if (!new File(folder, name).isFile()) {
        return name;
      }
    }
    return null;
  }

  /** Whether the game can start. */
  boolean isReady() {
    return missing() == null && art.hasMenu() && art.hasTouch();
  }

  /** Whether all of the player's files are here, though an update wants to make something of them again. */
  boolean isComplete() {
    return missing() == null && art.hasIos();
  }

  /** Whether the speech in a language is there (by the game's number of it); the game can do with the English. */
  boolean hasSpeech(int language) {
    return new File(folder, "Data/sound/Streams" + SPEECH[language] + ".pck").isFile();
  }

  boolean isRightProgram(File program) throws IOException {
    return Image.fits(context, Files.readAllBytes(program.toPath()));
  }

  // ---- what the player chose

  boolean isPcChosen() {
    return pc != null;
  }

  boolean isIosChosen() {
    return ios != null;
  }

  /** Whether there is something to copy, and nothing is lacking after that. */
  boolean canCopy() {
    return (pc != null || ios != null) && (pc != null || missing() == null) && (ios != null || art.hasIos());
  }

  /** Looks for either version, or both, in a folder or a file; says what is wrong, or null. */
  String look(Uri uri, boolean isFolder) {
    try {
      Supply supply = isFolder ? Supply.ofFolder(context, uri) : Supply.ofFile(context, uri);
      open.add(supply);
      Map<String, SuppliedFile> pcFound = PcVersion.find(supply.files);
      Map<String, SuppliedFile> iosFound = IosVersion.find(supply.files);
      if (pcFound == null || iosFound == null) {
        openInner(supply, pcFound == null && iosFound == null);
        if (pcFound == null) {
          pcFound = PcVersion.find(supply.files);
        }
        if (iosFound == null) {
          iosFound = IosVersion.find(supply.files);
        }
      }
      if (pcFound == null && iosFound == null) {
        return Words.say("This is not the PC version or the iOS version of Sonic & All-Stars Racing Transformed.");
      }
      return choose(uri, isFolder, pcFound, iosFound);
    } catch (IOException | RuntimeException e) {
      return Words.say("That did not work: %s", e.getMessage());
    }
  }

  /** What is packed in the supply; that it can't be opened matters only when nothing else was found. */
  private static void openInner(Supply supply, boolean isNeeded) throws IOException {
    try {
      supply.openInner();
    } catch (IOException e) {
      if (isNeeded) {
        throw e;
      }
    }
  }

  /** Takes over what is good of the two; says what is wrong with the other, or null. */
  private String choose(Uri uri, boolean isFolder, Map<String, SuppliedFile> pcFound,
      Map<String, SuppliedFile> iosFound) throws IOException {
    String pcProblem = pcFound == null ? null : PcVersion.problem(context, pcFound);
    boolean isPcGood = pcFound != null && pcProblem == null;
    if (isPcGood) {
      pc = pcFound;
    }
    String iosProblem = iosFound == null ? null : IosVersion.problem(iosFound);
    boolean isIosGood = iosFound != null && iosProblem == null;
    if (isIosGood) {
      ios = iosFound;
    }
    if (isPcGood || isIosGood) {
      chosen.put(uri, isFolder);
      isFirstScreenMade = false;
    }
    return pcProblem != null ? pcProblem : iosProblem;
  }

  /** The iOS version's icon, or null. */
  byte[] icon() {
    try {
      return ios == null ? null : IosVersion.icon(ios);
    } catch (IOException | RuntimeException e) {
      Log.w("sasrt", "no icon", e);
      return null;
    }
  }

  /** Forgets what was chosen. */
  void drop() {
    for (Supply supply : open) {
      supply.close();
    }
    open.clear();
    pc = null;
    ios = null;
  }

  // ---- taking it

  /** In the shared app: makes the first screen of the copy with the player's icon out of what was chosen. */
  void makeFirstScreen(Progress progress) {
    if (!isFirstScreenMade) {
      isFirstScreenMade = FirstScreen.make(context, pc, progress);
    }
  }

  /**
   * Copies what was chosen, and makes all that the app makes of it; says what went wrong, or null. Also for after an
   * update, when nothing was chosen.
   */
  String take(Progress progress) {
    try {
      String problem = new FileCopier(this, context.getFilesDir(), progress).run();
      drop();
      if (problem != null) {
        return problem;
      }
      String missing = missing();
      return missing == null ? null : PcVersion.isCutOff(missing);
    } catch (IOException | RuntimeException e) {
      return Words.say("Copying failed: %s", e.getMessage());
    }
  }
}
