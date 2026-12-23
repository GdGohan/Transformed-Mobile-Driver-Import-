package nl.sasrt;

import java.io.File;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** The start screen's sound: the game's own menu music and menu sounds, played as the game does (host/sound.cpp).
 * It plays from the player's own files, and is silent until those are there. */
final class Sound {
  static final String NAVIGATE = "Play_FE_Navigate", SELECT = "Play_FE_Select", BACK = "Play_FE_Back", PAGE = "Play_Small_Pane_On", PAGE_OFF = "Play_Small_Pane_Off", ASK = "Play_Blue_Box_Open", ASK_OFF = "Play_Blue_Box_Close";
  static final String COIN = "Play_HUD_Coin", REELS = "Play_HUD_Fruitmachine_Spin", REELS_OFF = "Stop_HUD_Fruitmachine_Spin", WIN = "Play_HUD_Fruitmachine_Win", LOSE = "Play_HUD_Fruitmachine_Lose";  // (the slot machine)
  static final String[] REEL = {"Play_HUD_Fruitmachine_stop01", "Play_HUD_Fruitmachine_stop02", "Play_HUD_Fruitmachine_stop03"};
  static final String COPYING = "Loading", MENU = "MainMenu", OPTIONS = "Options";  // (the music, by the game's own names; Loading is here the whole piece, of which the game itself plays only the first quarter: host/sound.cpp)
  private static final ExecutorService ORDER = Executors.newSingleThreadExecutor();  // (one after the other, and never waited for by the screen)
  private static boolean loaded;
  private static native void start(String sounds, String options);
  private static native void stop();
  private static native void music(String state);
  private static native void play(String event);
  /** Starts with this music, out of the start screen's own small packages (Sounds), or else out of the folder with the game's files. */
  static void on(File own, File game, String music) {
    ORDER.execute(() -> {
      File small = Sounds.folder(own);
      if (Sounds.there(small)) { if (!loaded) { System.loadLibrary("sasrt"); loaded = true; } music(music); start(small.getPath(), game.getPath()); return; }
      for (String n : new String[] {"Data/sound/SoundBanks.pck", "Data/sound/StreamsMulti.pck", "ASN_App_PcDx9_Final.exe"}) if (!new File(game, n).isFile()) return;
      if (!loaded) { System.loadLibrary("sasrt"); loaded = true; }
      music(music); start(game.getPath(), game.getPath());
    });
  }
  static void off() { ORDER.execute(() -> { if (loaded) stop(); }); }
  static void turn(String which) { ORDER.execute(() -> { if (loaded) music(which); }); }
  static void make(String event) { ORDER.execute(() -> { if (loaded) play(event); }); }
}
