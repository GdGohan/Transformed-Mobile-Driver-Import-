package nl.sasrt.settings;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.Display;
import java.io.File;
import java.util.Arrays;
import java.util.List;
import nl.sasrt.common.Words;
import nl.sasrt.files.Art;

/**
 * What the player can set: five levels of the picture, each with changes of the player's own, the languages, the
 * touch controls, the quick start, the frame counter and everything unlocked. Kept in the app's preferences called
 * "menu".
 */
public final class Options {
  public static final String[] LEVELS = {"verylow", "low", "medium", "high", "ultra"};
  public static final int VERY_LOW = 0;
  public static final int LOW = 1;
  public static final int HIGH = 3;

  private static final String STORE = "menu";
  private static final String LEVEL_KEY = "chosenlevel";
  /** Up to version 1.12: the number of the level, when there was none under Low. */
  private static final String OLD_LEVEL_KEY = "level";
  private static final String CONTROLS_KEY = "touchcontrols";
  /** What tells the game to open everything, and GameActivity to give it another save. */
  public static final String ALL_UNLOCKED = "SART_UNLOCKALL=1";
  /** Among them when the player wants to see how many frames a second there are. */
  public static final String SHOWS_RATE = "SASRT_SHOWFPS=1";

  private static final String QUICK_START_KEY = "quickstart";
  private static final String UNLOCK_ALL_KEY = "unlockall";
  private static final String SHOW_RATE_KEY = "showfps";
  private static final String SHAKE_KEY = "shake";
  private static final String TEST_OFFERED_KEY = "asked";

  public final Setting[] settings;
  /** The levels as they come: for each a value for every setting. */
  final int[][] defaults;
  public final LanguageChoice launcherLanguage;
  public final LanguageChoice gameLanguage;
  public final FrameRates frameRates = new FrameRates(this);
  private final Context context;
  private final Art art;
  private final SharedPreferences store;
  private final File testResult;
  /** Of a test that still runs, or was left: the last result stays until there is a new one. */
  private final File newTestResult;
  private int chosenLevel;

  public Options(Context context, Display display) {
    this.context = context;
    store = store(context);
    art = new Art(context);
    testResult = new File(context.getFilesDir(), "test.txt");
    newTestResult = new File(context.getFilesDir(), "newtest.txt");
    settings = SettingList.forScreen(display);
    defaults = SettingList.levels();
    launcherLanguage = LanguageChoice.ofLauncher(store);
    gameLanguage = LanguageChoice.ofGame(store);
    chosenLevel = keptLevel();
  }

  private static SharedPreferences store(Context context) {
    return context.getSharedPreferences(STORE, Context.MODE_PRIVATE);
  }

  /** Has the start screen speak the chosen language: before anything else is made, as the settings have names. */
  public static void chooseWords(Context context) {
    Words.choose(store(context).getString(LanguageChoice.LAUNCHER_KEY, ""));
  }

  // ---- the levels

  private int keptLevel() {
    int kept = Arrays.asList(LEVELS).indexOf(store.getString(LEVEL_KEY, ""));
    return kept >= 0 ? kept : store.getInt(OLD_LEVEL_KEY, HIGH - 1) + 1;
  }

  public static String levelName(int level) {
    return Words.say(new String[] {"VERY LOW", "LOW", "MEDIUM", "HIGH", "ULTRA"}[level]);
  }

  public int chosenLevel() {
    return chosenLevel;
  }

  public void choose(int level) {
    chosenLevel = level;
    store.edit().putString(LEVEL_KEY, LEVELS[level]).apply();
  }

  /** Where the player's change of a setting is kept. */
  private String key(int level, int setting) {
    return LEVELS[level] + "." + settings[setting].key;
  }

  int get(int level, int setting) {
    return store.getInt(key(level, setting), defaults[level][setting]);
  }

  public String label(int level, int setting) {
    return settings[setting].labels[index(level, setting)];
  }

  /** Which of the setting's values it has. */
  public int index(int level, int setting) {
    return settings[setting].indexOf(get(level, setting));
  }

  public boolean isChanged(int level, int setting) {
    return get(level, setting) != defaults[level][setting];
  }

  public boolean isChanged(int level) {
    for (int i = 0; i < settings.length; i++) {
      if (isChanged(level, i)) {
        return true;
      }
    }
    return false;
  }

  /** Sets the chosen level's setting one value further or back; false at the end. */
  public boolean step(int setting, int by) {
    int[] values = settings[setting].values;
    int index = index(chosenLevel, setting) + by;
    if (index < 0 || index >= values.length) {
      return false;
    }
    SharedPreferences.Editor editor = store.edit();
    if (values[index] == defaults[chosenLevel][setting]) {
      editor.remove(key(chosenLevel, setting));
    } else {
      editor.putInt(key(chosenLevel, setting), values[index]);
    }
    editor.apply();
    return true;
  }

  /** The level as it comes. */
  public void restore(int level) {
    SharedPreferences.Editor editor = store.edit();
    for (int i = 0; i < settings.length; i++) {
      editor.remove(key(level, i));
    }
    editor.apply();
  }

  /** The level as it comes, but with the resolution that suits the phone. */
  public void optimize(DeviceTest test, int level) {
    int resolution = frameRates.bestResolution(test, level);
    restore(level);
    if (resolution != defaults[level][SettingList.RESOLUTION]) {
      store.edit().putInt(key(level, SettingList.RESOLUTION), resolution).apply();
    }
  }

  public boolean isOptimized(DeviceTest test, int level) {
    for (int i = 0; i < settings.length; i++) {
      if (i != SettingList.RESOLUTION && isChanged(level, i)) {
        return false;
      }
    }
    return get(level, SettingList.RESOLUTION) == frameRates.bestResolution(test, level);
  }

  // ---- the touch controls: with the buttons, race screen and pause menu of the mobile (iOS) version, or of the
  // Windows version

  /** Also when the player's iOS version is one of which the app can't make them. */
  public boolean hasWindowsControls() {
    return art.lacksTouch() || store.getBoolean(CONTROLS_KEY, false);
  }

  public void setWindowsControls(boolean windows) {
    store.edit().putBoolean(CONTROLS_KEY, windows).apply();
  }

  public String controlsLabel() {
    return hasWindowsControls() ? "Windows" : "Android/iOS";
  }

  /** Of the touch controls that are chosen. */
  public ButtonPlaces buttonPlaces() {
    return new ButtonPlaces(context, hasWindowsControls());
  }

  /** Whether the player moved buttons of the touch controls that are chosen, or changed their size. */
  public boolean hasOwnButtonPlaces() {
    return ButtonPlaces.areChanged(context, hasWindowsControls());
  }

  // ---- the quick start: straight to the title screen, without the logos and the movie before it

  public boolean hasQuickStart() {
    return store.getBoolean(QUICK_START_KEY, false);
  }

  public void setQuickStart(boolean on) {
    store.edit().putBoolean(QUICK_START_KEY, on).apply();
  }

  // ---- everything unlocked, on a save of its own (GameActivity)

  public boolean hasAllUnlocked() {
    return store.getBoolean(UNLOCK_ALL_KEY, false);
  }

  public void setAllUnlocked(boolean on) {
    store.edit().putBoolean(UNLOCK_ALL_KEY, on).apply();
  }

  // ---- how many frames a second there are, over the picture (FrameCounter)

  public boolean showsRate() {
    return store.getBoolean(SHOW_RATE_KEY, false);
  }

  public void setShowsRate(boolean on) {
    store.edit().putBoolean(SHOW_RATE_KEY, on).apply();
  }

  // ---- how strong a controller shakes

  public static final int SHAKE_STEP = 10;
  public static final int MOST_SHAKE = 200;

  /** A percentage of what the game asks for; 0: not at all. */
  public int shakeStrength() {
    return store.getInt(SHAKE_KEY, 100);
  }

  public void setShakeStrength(int percent) {
    store.edit().putInt(SHAKE_KEY, percent).apply();
  }

  // ---- for the game

  /** The settings as the game takes them, with this level as the player has it. */
  public String environment(int level) {
    return environment(level, false);
  }

  /** The same, but with the level as it comes: without the player's changes. */
  public String environmentAsItComes(int level) {
    return environment(level, true);
  }

  private String environment(int level, boolean asItComes) {
    StringBuilder text = new StringBuilder();
    for (int i = 0; i < settings.length; i++) {
      int value = asItComes ? defaults[level][i] : get(level, i);
      text.append(settings[i].variable).append('=').append(value).append(' ');
    }
    text.append("SART_TOUCHMODE=").append(hasWindowsControls() ? "windows" : "mobile").append(' ');
    text.append(buttonPlaces().environment());
    if (hasQuickStart()) {
      text.append("SART_SKIPINTRO=1 ");
    }
    if (hasAllUnlocked()) {
      text.append(ALL_UNLOCKED).append(' ');
    }
    if (showsRate()) {
      text.append(SHOWS_RATE).append(' ');
    }
    if (shakeStrength() != 100) {
      text.append("SASRT_SHAKE=").append(shakeStrength()).append(' '); // (host/windows/input.cpp)
    }
    text.append("SART_LANGUAGE=").append(gameLanguage.language());
    return text.toString();
  }

  // ---- the device's test

  /** What is chosen while a race is loaded; the test has these of the Very low level all the time. */
  private static final List<String> LOADED = 
      Arrays.asList("SART_TEXTURELEVEL", "SART_TEXTUREFILTER", "SART_MODELLEVEL");

  /** A level as it comes, but as the test draws it. */
  int[] valuesInTest(int level) {
    int[] values = defaults[level].clone();
    for (int i = 0; i < values.length; i++) {
      if (LOADED.contains(settings[i].variable)) {
        values[i] = defaults[VERY_LOW][i];
      }
    }
    return values;
  }

  /** For the game, to do the test: it starts at the lowest level, and has all of them to go through. */
  public String testEnvironment() {
    StringBuilder text = new StringBuilder(environmentAsItComes(VERY_LOW));
    text.append(" SART_HIDEHUD=1"); // (the app has a bar and a button of its own)
    text.append(" SART_WATERLEVEL=3"); // (room for the finest waves, which is made once)
    text.append(" SASRT_TESTSTOP=").append(frameRates.slowestInTest()).append(" SASRT_TESTLEVELS=");
    for (int level = 0; level < LEVELS.length; level++) {
      text.append(level == 0 ? "" : ";").append(LEVELS[level]).append(':');
      String separator = "";
      for (int i = 0; i < settings.length; i++) {
        if (i != SettingList.FRAME_RATE && !LOADED.contains(settings[i].variable)) {
          text.append(separator).append(settings[i].variable).append('=').append(defaults[level][i]);
          separator = ",";
        }
      }
    }
    return text.toString();
  }

  /** Whether the player was asked at the first start to do the test. */
  public boolean wasTestOffered() {
    return store.getBoolean(TEST_OFFERED_KEY, false);
  }

  public void setTestOffered() {
    store.edit().putBoolean(TEST_OFFERED_KEY, true).apply();
  }

  /** Where the game writes what it measures in a test that begins now. */
  public File newTestResult() {
    newTestResult.delete();
    return newTestResult;
  }

  /** Whether the player ended the test that has just ended: its file is there, but empty (GameActivity). */
  public boolean wasTestStopped() {
    return newTestResult.exists() && newTestResult.length() == 0;
  }

  /** What the test found that has just ended, which takes the place of the last result; null when it found nothing. */
  public DeviceTest takeTestResult() {
    DeviceTest found = DeviceTest.read(newTestResult);
    if (found != null) {
      newTestResult.renameTo(testResult);
    }
    return found;
  }

  /** What the test found, or null when there was none (yet). */
  public DeviceTest test() {
    return DeviceTest.read(testResult);
  }
}
