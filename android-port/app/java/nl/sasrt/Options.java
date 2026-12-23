package nl.sasrt;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Point;
import android.view.Display;
import java.io.File;
import java.nio.file.Files;

/** What the player can set: four levels, each with changes of the player's own, and what the phone's test says of them. */
final class Options {
  /** One setting. What each value costs is the share of a frame's time on the video chip at the High level, measured in races on a warm phone. */
  static final class Row {
    final String key, variable, name, help; final int[] values; final String[] labels; final double[] cost;
    Row(String key, String variable, String name, String help, int[] values, String[] labels, double[] cost) { this.key = key; this.variable = variable; this.name = name; this.help = help; this.values = values; this.labels = labels; this.cost = cost; }
    int at(int value) { for (int i = 0; i < values.length; i++) if (values[i] == value) return i; return 0; }
  }
  static final class Test { double gpu, cpu; }  // milliseconds a frame, at the High level

  static final String[] LEVELS = {"low", "medium", "high", "ultra"};
  static String name(int level) { return say(new String[] {"LOW", "MEDIUM", "HIGH", "ULTRA"}[level]); }
  static final int HIGH = 2;
  /** How much longer a phone that has become hot takes for a frame than one that runs the test cool. */
  private static final double WARM_GPU = 1.4, WARM_CPU = 1.2;

  final Row[] rows;
  private final int[][] level;
  private final SharedPreferences store;
  private final File result;
  final int width, height;
  int chosen;

  Options(Context c, Display display) {
    store = c.getSharedPreferences("menu", Context.MODE_PRIVATE);
    result = new File(c.getFilesDir(), "test.txt");
    Point p = new Point();
    display.getRealSize(p);
    width = Math.max(p.x, p.y); height = Math.min(p.x, p.y);
    float fastest = 60;
    for (Display.Mode m : display.getSupportedModes()) fastest = Math.max(fastest, m.getRefreshRate());
    int[] sizes = {50, 60, 70, 75, 85, 100};
    String[] shown = new String[sizes.length];
    for (int i = 0; i < sizes.length; i++) shown[i] = sizes[i] == 100 ? Words.say("Native %s", width + "x" + height) : sizes[i] + "%  " + part(width, sizes[i]) + "x" + part(height, sizes[i]);
    int[] rates = fastest > 115 ? new int[] {60, 90, 120} : fastest > 85 ? new int[] {60, 90} : new int[] {60};
    String[] off = {say("Off"), say("On")};
    rows = new Row[] {
      new Row("scene", "SASRT_SCENE", say("Resolution"), say("How sharp the 3D world is. Buttons and texts always stay at full resolution."), sizes, shown, null),
      new Row("rate", "SART_FRAMECAP", say("Frames a second"), say("More than 60 is smoother, but takes far more battery and heats the device up sooner."), rates, texts(rates), null),
      new Row("shadow", "SART_SHADOWLEVEL", say("Shadows"), say("How sharp the shadows are drawn."), new int[] {0, 1, 2, 3}, new String[] {say("Low"), say("Medium"), say("High"), say("Very high")}, ms(-.2, -.15, 0, .7)),
      new Row("edges", "SART_SHADOWQUALITY", say("Shadow edges"), say("How smooth the edges of shadows are."), new int[] {1, 2}, new String[] {say("Normal"), say("Extra soft")}, ms(0, .2)),
      new Row("occlusion", "SART_AMBIENTOCCLUSION", say("Ambient occlusion"), say("Soft shade in corners and under cars. Fine and Finest cost a lot."), new int[] {0, 1, 2, 3}, new String[] {say("Off"), say("Normal"), say("Fine"), say("Finest")}, ms(-1.9, 0, 6.9, 21.6)),
      new Row("antialias", "SART_ANTIALIAS", say("Smooth edges"), say("Takes the steps off edges (FXAA)."), new int[] {0, 1}, off, ms(0, 0)),
      new Row("filter", "SART_TEXTUREFILTER", say("Texture filter"), say("Keeps the road sharp in the distance."), new int[] {0, 1, 2, 3, 4}, new String[] {say("Off"), "2x", "4x", "8x", "16x"}, ms(-.3, -.2, 0, .4, .9)),
      new Row("texture", "SART_TEXTURELEVEL", say("Textures"), say("Lower saves memory, but makes everything blurrier."), new int[] {0, 1, 2}, new String[] {say("Low"), say("Medium"), say("Full")}, ms(0, 0, 0)),
      new Row("model", "SART_MODELLEVEL", say("Detailed cars"), say("How many cars get their detailed model."), new int[] {0, 1, 2}, new String[] {say("Few"), say("Normal"), say("All")}, ms(-1, 0, 0)),
      new Row("water", "SART_WATERLEVEL", say("Water"), say("How fine the waves are."), new int[] {0, 1, 2, 3}, new String[] {say("Low"), say("Medium"), say("High"), say("Very high")}, ms(0, 0, 0, 0)),
      new Row("reflections", "SART_REFLECTIONS", say("Water reflections"), say("The scenery and the cars show in the water."), new int[] {0, 1}, off, ms(0, .75)),
      new Row("blur", "SART_MOTIONBLUR", say("Motion blur"), say("Blurs the picture at high speed."), new int[] {0, 1}, off, ms(0, 0)),
    };
    //  resolution, frames, shadows, edges, occlusion, anti-aliasing, filter, textures, models, water, reflections, blur
    // (only what makes a race measurably faster is lower in Low: smaller shadows, no FXAA and a lesser texture filter gain next to nothing, so they stay)
    level = new int[][] {
      {60, 60, 2, 1, 0, 1, 2, 2, 0, 2, 0, 0},
      {75, 60, 2, 1, 1, 1, 2, 2, 1, 2, 0, 0},
      {100, 60, 2, 1, 1, 1, 2, 2, 1, 2, 0, 0},
      {100, 60, 3, 2, 2, 1, 4, 2, 2, 3, 1, 0}};
    chosen = store.getInt("level", HIGH);
  }

  // ---- the languages: of the start screen and of the game, each the phone's own ("") until the player chooses another
  static final String[] GAME_LANGUAGES = {"en", "fr", "de", "it", "es"};  // (in the order of the game's own setting)
  static void chooseWords(Context c) { Words.choose(c.getSharedPreferences("menu", Context.MODE_PRIVATE).getString("launcherlanguage", "")); }
  /** What can be chosen: the first is the phone's. */
  static String[] languages(boolean game) { String[] all = game ? GAME_LANGUAGES : Words.CODES, l = new String[all.length + 1]; l[0] = ""; System.arraycopy(all, 0, l, 1, all.length); return l; }
  private static String key(boolean game) { return game ? "gamelanguage" : "launcherlanguage"; }
  String launcherCode() { String c = languages(false)[languageAt(false)]; return c.isEmpty() ? Words.CODES[Words.phone()] : c; }
  int languageAt(boolean game) { return Math.max(0, java.util.Arrays.asList(languages(game)).indexOf(store.getString(key(game), ""))); }
  boolean stepLanguage(boolean game, int by) {
    int i = languageAt(game) + by;
    if (i < 0 || i >= languages(game).length) return false;
    store.edit().putString(key(game), languages(game)[i]).apply();
    return true;
  }
  /** The game's language by its own number: the phone's where the game has it, else English. */
  int gameLanguage() {
    String code = languages(true)[languageAt(true)];
    return Math.max(0, java.util.Arrays.asList(GAME_LANGUAGES).indexOf(code.isEmpty() ? java.util.Locale.getDefault().getLanguage() : code));
  }
  static String gameLanguageName(int language) { return Words.name(Words.of(GAME_LANGUAGES[language])); }
  /** Whether the phone's language is one of those; without a choice it is English when not. */
  static boolean followsPhone(boolean game) { return java.util.Arrays.asList(game ? GAME_LANGUAGES : Words.CODES).contains(java.util.Locale.getDefault().getLanguage()); }
  String languageLabel(boolean game) {
    int i = languageAt(game);
    return i > 0 ? Words.name(Words.of(languages(game)[i])) : say(followsPhone(game) ? "Device (%s)" : "Automatic (%s)", game ? gameLanguageName(gameLanguage()) : Words.name(Words.phone()));
  }
  // ---- the touch controls: with the buttons, race screen and pause menu of the mobile (iOS) version, or of the Windows version
  private static final String CONTROLS = "touchcontrols";
  boolean windowsControls() { return store.getBoolean(CONTROLS, false); }
  void setWindowsControls(boolean windows) { store.edit().putBoolean(CONTROLS, windows).apply(); }
  String controlsLabel() { return windowsControls() ? "Windows" : "Android/iOS"; }

  /** Milliseconds more than at the High level, as shares of the frame they were measured with. */
  private static double[] ms(double... v) { for (int i = 0; i < v.length; i++) v[i] /= FRAME; return v; }
  private static final double FRAME = 19.16;
  private static String say(String english, Object... with) { return Words.say(english, with); }
  private static String[] texts(int[] v) { String[] t = new String[v.length]; for (int i = 0; i < t.length; i++) t[i] = String.valueOf(v[i]); return t; }
  /** The same rounding as the game's (SeWindow_Tasks_Create.cpp, PhoneSceneScale). */
  private static int part(int size, int percent) { return (int) Math.floor(size * percent / 400f + 0.5f) * 4; }

  int get(int level, int row) { return store.getInt(LEVELS[level] + "." + rows[row].key, this.level[level][row]); }
  boolean changed(int level, int row) { return get(level, row) != this.level[level][row]; }
  boolean changed(int level) { for (int i = 0; i < rows.length; i++) if (changed(level, i)) return true; return false; }
  void choose(int level) { chosen = level; store.edit().putInt("level", level).apply(); }
  /** One value further or back; false at the end. */
  boolean step(int row, int by) {
    Row r = rows[row];
    int i = r.at(get(chosen, row)) + by;
    if (i < 0 || i >= r.values.length) return false;
    String key = LEVELS[chosen] + "." + r.key;
    if (r.values[i] == level[chosen][row]) store.edit().remove(key).apply(); else store.edit().putInt(key, r.values[i]).apply();
    return true;
  }
  void restore(int level) { SharedPreferences.Editor e = store.edit(); for (Row r : rows) e.remove(LEVELS[level] + "." + r.key); e.apply(); }
  /** The level as it comes, but with the sharpest resolution, up to its own, that by the test keeps to its frames a second on a hot phone;
   *  where none does, the sharpest that is about as fast as the lowest. */
  void optimize(Test t, int level) { int s = optimal(t, level); restore(level); if (s != this.level[level][0]) store.edit().putInt(LEVELS[level] + "." + rows[0].key, s).apply(); }
  boolean optimized(Test t, int level) { for (int i = 1; i < rows.length; i++) if (changed(level, i)) return false; return get(level, 0) == optimal(t, level); }
  private int optimal(Test t, int level) {
    int[] own = this.level[level], sizes = rows[0].values; int least = rate(t, true, sizes[0], own);
    for (int i = sizes.length - 1; i > 0; i--) if (sizes[i] <= own[0] && rate(t, true, sizes[i], own) >= Math.min(own[1] - 1, least - 1)) return sizes[i];
    return sizes[0];
  }
  String label(int level, int row) { return rows[row].labels[rows[row].at(get(level, row))]; }

  /** The settings of a level as the game takes them. */
  String environment(int level) { return environment(level, false); }
  /** The same, or the level as it comes: without the player's changes. */
  String environment(int level, boolean asItComes) {
    StringBuilder s = new StringBuilder();
    for (int i = 0; i < rows.length; i++) s.append(rows[i].variable).append('=').append(asItComes ? this.level[level][i] : get(level, i)).append(' ');
    s.append("SART_TOUCHMODE=").append(windowsControls() ? "windows" : "mobile").append(' ');
    return s.append("SART_LANGUAGE=").append(gameLanguage()).toString();
  }

  // ---- the phone's test
  boolean asked() { return store.getBoolean("asked", false); }
  void setAsked() { store.edit().putBoolean("asked", true).apply(); }
  File resultFile() { return result; }
  /** What the test found, or null when there was none (yet). */
  Test test() {
    try {
      Test t = new Test();
      for (String l : Files.readAllLines(result.toPath())) { String[] p = l.split("="); if (p[0].equals("gpu")) t.gpu = Double.parseDouble(p[1]); if (p[0].equals("cpu")) t.cpu = Double.parseDouble(p[1]); }
      return t.gpu > 0 && t.cpu > 0 ? t : null;
    } catch (Exception e) { return null; }
  }
  /** How long the video chip needs for a frame at a level, as a share of what it needs at the High one. */
  double share(int level) { return share(get(level, 0), values(level)); }
  private int[] values(int level) { int[] v = new int[rows.length]; for (int i = 0; i < v.length; i++) v[i] = get(level, i); return v; }
  private double share(int size, int[] values) {
    double s = size / 100.0, whole = 1;
    for (int i = 0; i < rows.length; i++) if (rows[i].cost != null) whole += rows[i].cost[rows[i].at(values[i])];
    return FIXED + (whole - FIXED) * s * s;
  }
  static final double FIXED = 0.28;  // the part that does not go with the number of pixels
  int rate(Test t, int level, boolean warm) { return rate(t, warm, get(level, 0), values(level)); }
  private int rate(Test t, boolean warm, int size, int[] values) {
    double gpu = t.gpu * share(size, values) * (warm ? WARM_GPU : 1), cpu = t.cpu * (warm ? WARM_CPU : 1);
    return (int) Math.round(Math.min(values[1], 1000 / Math.max(gpu, cpu)));
  }
  /** The best level that keeps to its frames a second on a hot phone too; when none does, the best one that is about as fast as the lowest. */
  int advised(Test t) {
    int least = rate(t, 0, true);
    for (int i = LEVELS.length - 1; i > 0; i--) { int r = rate(t, i, true); if (r >= Math.min(get(i, 1), 59) || i <= HIGH && r >= least - 1) return i; }
    return 0;
  }
  /** Whether the processor holds the phone back at every level, so that a lower one would not be faster. */
  boolean processorBound(Test t) { return t.cpu * WARM_CPU > 1000 / 59.0 && t.cpu * WARM_CPU >= t.gpu * share(HIGH) * WARM_GPU; }
}
