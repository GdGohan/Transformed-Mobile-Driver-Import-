package nl.sasrt;

import java.io.File;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * The start screen's sound: the game's own menu music and menu sounds, played as the game does
 * (host/sound/menu_sound.cpp). It plays from the player's own files, and is silent until those are there.
 */
final class Sound {
  // The menus' sounds, by the names of the game's events.
  static final String NAVIGATE = "Play_FE_Navigate";
  static final String SELECT = "Play_FE_Select";
  static final String BACK = "Play_FE_Back";
  static final String PAGE = "Play_Small_Pane_On";
  static final String PAGE_OFF = "Play_Small_Pane_Off";
  static final String QUESTION = "Play_Blue_Box_Open";
  static final String QUESTION_OFF = "Play_Blue_Box_Close";

  // The slot machine's.
  static final String COIN = "Play_HUD_Coin";
  static final String REELS = "Play_HUD_Fruitmachine_Spin";
  static final String REELS_OFF = "Stop_HUD_Fruitmachine_Spin";
  static final String WIN = "Play_HUD_Fruitmachine_Win";
  static final String LOSE = "Play_HUD_Fruitmachine_Lose";
  /** Each of the three reels as it stops. */
  static final String[] REEL_STOPS = {
      "Play_HUD_Fruitmachine_stop01", "Play_HUD_Fruitmachine_stop02", "Play_HUD_Fruitmachine_stop03"};

  // The music, by the game's own names. Loading is here the whole piece, of which the game itself plays only the first
  // quarter (host/sound/menu_sound.cpp).
  static final String MUSIC_COPYING = "Loading";
  static final String MUSIC_MENU = "MainMenu";
  static final String MUSIC_OPTIONS = "Options";

  /** One after the other, and never waited for by the screen. */
  private static final ExecutorService ORDER = Executors.newSingleThreadExecutor();

  private static boolean isLoaded;

  private static native void start(String sounds, String options);

  private static native void stop();

  private static native void music(String state);

  private static native void play(String event);

  /**
   * Starts with this music, out of the start screen's own small packages (Sounds), or else out of the folder with the
   * game's files.
   */
  static void on(File appFolder, File gameFolder, String music) {
    ORDER.execute(() -> {
      File small = Sounds.folder(appFolder);
      if (Sounds.areIn(small)) {
        begin(small, gameFolder, music);
      } else if (isGameIn(gameFolder)) {
        begin(gameFolder, gameFolder, music);
      }
    });
  }

  private static void begin(File sounds, File gameFolder, String music) {
    if (!isLoaded) {
      System.loadLibrary("sasrt");
      isLoaded = true;
    }
    music(music);
    start(sounds.getPath(), gameFolder.getPath());
  }

  private static boolean isGameIn(File folder) {
    for (String name : new String[] {Sounds.BANKS, Sounds.STREAMS, PcVersion.PROGRAM}) {
      if (!new File(folder, name).isFile()) {
        return false;
      }
    }
    return true;
  }

  static void off() {
    ORDER.execute(() -> {
      if (isLoaded) {
        stop();
      }
    });
  }

  /** Changes to other music. */
  static void turnTo(String music) {
    ORDER.execute(() -> {
      if (isLoaded) {
        music(music);
      }
    });
  }

  static void make(String event) {
    ORDER.execute(() -> {
      if (isLoaded) {
        play(event);
      }
    });
  }
}
