package nl.sasrt;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RadialGradient;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import android.view.View;
import android.widget.OverScroller;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.function.IntConsumer;

/** The start screen, in the style of the game's own menus: its background, logo, medals, icons and letters, its slanted tabs and glowing edges.
 * Everything is laid out in units of a 720th of the screen's height; on a screen narrower than 16 : 9, such as a tablet's, of a 1280th of its width, with what is left above and below. */
final class MenuView extends View {
  interface Host { void play(); void test(); void chooseFolder(); void chooseFile(); void take(); void update(); void leave(); void languageChanged(); void turnMusic(); void exportSave(); void importSave(); }
  static final int HOME = 0, SETTINGS = 1, TEST = 2, FILES = 3, CREDITS = 4;
  private static final int CYAN = 0xff19d3ff, SOFT = 0xffb9dcf5, GOLD = 0xffffc42e;

  private static final class Item { final RectF r = new RectF(); String help = "", sound = Sound.SELECT; Runnable go; IntConsumer side; float arrows, lower, higher; boolean list; float shift; }
  private static final class Asked { String title, text; String[] buttons; Runnable[] does; }

  private final Host host;
  private final Options options;
  private final GameFiles files;
  private final Letters bold, din;
  private final Bitmap back, logo, gear, card, flag, star, globe, ribbon; private final Bitmap[] medals = new Bitmap[4];
  private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG), line = new Paint(Paint.ANTI_ALIAS_FLAG), text = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
  private final Path path = new Path();
  private final RectF box = new RectF();
  private float vw, unit, above, left, right;
  private boolean turned;  // the screen stands upright, and the picture lies on it (Lying)
  private int page = HOME;
  private long since;
  boolean making;  // (instead of the copying: the app with the player's own icon)
  private ArrayList<Item> items = new ArrayList<>(), last = new ArrayList<>();
  private Item pressed;
  private int focus;
  private boolean pad;
  private final RectF list = new RectF();
  private float scroll, most;
  private Asked asked;
  String copying, problem, looking;  // (what is being copied now; what went wrong; what the player's choice is being looked at for)
  boolean fetching;                  // it is an update that is being fetched, not the game's files
  Updater.Release update;            // a newer version of the app
  private final Parts parts;           // the game's own windows and buttons; without them they are drawn
  final boolean plain;               // without the game's own pictures and letters, as these are not there yet
  final SlotMachine slot;
  private final Bitmap saveBack, saveRing, saveStar, saveDisk;
  float copied;

  MenuView(Context c, Host h, Options o, GameFiles f) throws IOException {
    super(c);
    host = h; options = o; files = f;
    File a = f.art.menu();
    plain = !f.art.hasMenu();
    bold = plain ? new Letters(true) : new Letters(a, "bold"); din = plain ? new Letters(false) : new Letters(a, "din");
    fling = new OverScroller(c);
    line.setStyle(Paint.Style.STROKE);
    setFocusable(true); setFocusableInTouchMode(true);
    parts = plain ? null : new Parts(a);
    if (plain) { back = logo = gear = card = flag = star = globe = ribbon = saveBack = saveRing = saveStar = saveDisk = null; slot = null; page = FILES; return; }
    back = picture(a, "back"); logo = picture(a, "logo"); gear = picture(a, "gear"); card = picture(a, "card"); flag = picture(a, "flag"); star = picture(a, "star"); globe = picture(a, "globe"); ribbon = picture(a, "ribbon");
    for (int i = 0; i < 4; i++) medals[i] = picture(a, "medal" + i);
    slot = new SlotMachine(a, bold);
    saveBack = picture(a, "save_back"); saveRing = picture(a, "save_ring"); saveStar = picture(a, "save_star"); saveDisk = picture(a, "save_disk");
  }
  static Bitmap picture(File a, String n) throws IOException {
    BitmapFactory.Options o = new BitmapFactory.Options();
    o.inScaled = false;
    Bitmap b = BitmapFactory.decodeFile(new File(a, n + ".png").getPath(), o);
    if (b == null) throw new IOException(n);
    b.setHasMipMap(true);
    return b;
  }
  private static String say(String english, Object... with) { return Words.say(english, with); }

  // ---- pages
  int page() { return page; }
  void show(int p) { if (plain) p = FILES; if (p != page) Sound.make(p == HOME ? Sound.PAGE_OFF : Sound.PAGE); page = p; host.turnMusic(); helpKept = null; focus = p == SETTINGS ? options.chosen : 0; general = false; scroll = p == CREDITS ? ABOVE : 0; still = 0; pace = 1; fling.abortAnimation(); awake(p == CREDITS); since = System.nanoTime(); invalidate(); }
  Object ask(String title, String text, String[] buttons, Runnable... does) { Sound.make(Sound.ASK); asked = new Asked(); asked.title = title; asked.text = text; asked.buttons = buttons; asked.does = does; focus = 0; since = System.nanoTime(); invalidate(); return asked; }
  /** Whether this question is still there. */
  boolean asks(Object question) { return asked == question; }
  private boolean general;  // the settings page shows the settings that go for every level
  private int at() { return general ? 4 : options.chosen; }
  boolean pad() { return pad; }
  /** Back where the language was changed, now in the new one. */
  void showLanguages(boolean withPad) { page = SETTINGS; general = true; pad = withPad; focus = 5; since = 0; invalidate(); }
  private long resting;
  /** Takes no presses for a moment: those were still for the slot machine. */
  void rest() { resting = System.nanoTime() + 800_000_000L; pressed = null; }
  /** The copying goes on in this screen, which took the place of another. */
  void showCopying(boolean withPad) { page = FILES; pad = withPad; since = 0; invalidate(); }
  boolean asking() { return asked != null; }
  /** Whether going back did something. */
  boolean goBack() {
    if (asked != null) { Sound.make(Sound.BACK); answer(asked.buttons.length - 1); return true; }
    if (page == HOME || plain || copying != null) return copying != null || looking != null;
    int from = page;
    Sound.make(Sound.BACK);
    show(from == TEST ? SETTINGS : HOME); if (page == HOME) focus = from == CREDITS ? 4 : from == FILES ? 2 : 1;
    return true;
  }
  private void answer(int i) { Sound.make(Sound.ASK_OFF); Asked a = asked; asked = null; focus = page == SETTINGS ? at() : 0; invalidate(); if (a.does.length > i && a.does[i] != null) a.does[i].run(); }

  // ---- drawing
  @Override protected void onSizeChanged(int w, int h, int ow, int oh) { turned = h > w; if (turned) { int k = w; w = h; h = k; } unit = Math.min(h / 720f, w / 1280f); if (unit == 0) return; vw = w / unit; above = (h / unit - 720) / 2; }
  @Override protected void onDraw(Canvas c) {
    if (unit == 0) return;
    android.view.DisplayCutout cut = getRootWindowInsets() == null ? null : getRootWindowInsets().getDisplayCutout();
    int one = cut == null ? 0 : turned ? cut.getSafeInsetTop() : cut.getSafeInsetLeft(), other = cut == null ? 0 : turned ? cut.getSafeInsetBottom() : cut.getSafeInsetRight();
    left = Math.max(64, one == 0 ? 0 : one / unit + 24); right = vw - Math.max(64, other == 0 ? 0 : other / unit + 24);
    if (fling.computeScrollOffset()) { scroll = clamp(fling.getCurrY()); postInvalidateOnAnimation(); }
    float t = Math.min(1, (System.nanoTime() - since) / 2.2e8f), in = 1 - (1 - t) * (1 - t) * (1 - t);
    if (t < 1) postInvalidateOnAnimation();
    c.save();
    if (turned) { c.translate(getWidth(), 0); c.rotate(90); }
    c.scale(unit, unit); c.translate(0, above);
    background(c);
    last = items; items = new ArrayList<>();
    boolean over = asked != null;
    c.save();
    if (!over) { c.translate((1 - in) * 46, 0); }
    if (page == HOME) home(c); else if (page == SETTINGS) graphics(c); else if (page == TEST) test(c); else if (page == CREDITS) credits(c); else files(c);
    c.restore();
    if (over) { items = new ArrayList<>(); question(c, in); }
    if (focus >= items.size()) focus = Math.max(0, items.size() - 1);
    if (!over) bottom(c);
    c.restore();
  }

  private void background(Canvas c) {
    if (plain) { fill(c, 0, -above, vw, 720 + above, 0xff0b2f8a, 0xff1560c8, 0xff061440); return; }
    float w = back.getWidth(), h = back.getHeight() * 9 / 8f, k = Math.max(vw / 16, (720 + 2 * above) / 9);  // (the picture is 16 wide and 9 high)
    box.set(vw / 2 - 8 * k, 360 - 4.5f * k, vw / 2 + 8 * k, 360 + 4.5f * k);
    paint.setAlpha(255); paint.setShader(null);
    c.drawBitmap(back, null, box, paint);
    fill(c, 0, -above, vw, 720 + above, 0xcc061c5e, 0x66103f9a, 0xe6051038);
  }
  private void fill(Canvas c, float l, float t, float r, float b, int... colours) {
    paint.setShader(new LinearGradient(0, t, 0, b, colours, null, Shader.TileMode.CLAMP));
    c.drawRect(l, t, r, b, paint); paint.setShader(null);
  }
  private void title(Canvas c, String t, String s) { bold(c, t, left + 6, 72, 34, 0, 255); din(c, s, left + 8, 100, 15.5f, 0, SOFT); }
  private void bold(Canvas c, String s, float x, float y, float high, int align, int alpha) { text.setColorFilter(null); text.setAlpha(alpha); bold.draw(c, s, x, y, high, align, text); }
  private void din(Canvas c, String s, float x, float y, float high, int align, int colour) { tint(colour); din.draw(c, s, x, y, high, align, text); }
  private void tint(int colour) { text.setAlpha(Color.alpha(colour)); text.setColorFilter((colour & 0xffffff) == 0xffffff ? null : new PorterDuffColorFilter(colour | 0xff000000, PorterDuff.Mode.MULTIPLY)); }
  /** A text made smaller where it would not fit. */
  private void fitted(Canvas c, Letters l, String s, float x, float y, float high, float width, int align, int colour) { float w = l.width(s, high); tint(colour); l.draw(c, s, x, y, w > width ? high * width / w : high, align, text); }
  private void image(Canvas c, Bitmap b, float x, float y, float high, int alpha) {
    float w = high * b.getWidth() / b.getHeight() / 2;
    paint.setShader(null); paint.setAlpha(alpha); box.set(x - w, y - high / 2, x + w, y + high / 2); c.drawBitmap(b, null, box, paint); paint.setAlpha(255);
  }

  /** The glowing edge of what is chosen. */
  private void glow(Canvas c, Path p) {
    line.setShader(null);
    for (int i = 4; i > 0; i--) { line.setColor(CYAN); line.setAlpha(26 + (4 - i) * 14); line.setStrokeWidth(3 + i * 3.4f); c.drawPath(p, line); }
    line.setColor(CYAN); line.setStrokeWidth(3); c.drawPath(p, line);
  }
  private void edge(Canvas c, RectF r) {
    if (parts != null) { parts.frame(c, r); return; }
    path.reset(); path.addRoundRect(r.left - 3, r.top - 3, r.right + 3, r.bottom + 3, 10, 10, Path.Direction.CW); glow(c, path);
  }
  /** The menus' see-through blue panel with its fine stripes, and its title bar when it has a title. */
  private void panel(Canvas c, float l, float t, float r, float b, String title) {
    if (parts != null) { parts.window(c, l, t, r, b, title != null); if (title != null) fitted(c, bold, title, (l + r) / 2, t + 34, 19, r - l - 40, 1, Color.WHITE); return; }
    path.reset(); path.addRoundRect(l, t, r, b, 12, 12, Path.Direction.CW);
    paint.setShader(new LinearGradient(0, t, 0, b, 0xd90b4f8c, 0xd90a74b8, Shader.TileMode.CLAMP)); c.drawPath(path, paint); paint.setShader(null);
    c.save(); c.clipPath(path);
    line.setColor(0x12ffffff); line.setStrokeWidth(1.6f);
    for (float x = l - (b - t); x < r; x += 7) c.drawLine(x, b, x + (b - t), t, line);
    if (title != null) { fill(c, l, t, r, t + 50, 0xe60a2a5c, 0xe6124a86); line.setColor(0x9948c4f2); line.setStrokeWidth(1.6f); c.drawLine(l, t + 50, r, t + 50, line); }
    c.restore();
    line.setColor(0xff0a3e74); line.setStrokeWidth(7); c.drawPath(path, line);
    line.setColor(0xff37b7ea); line.setStrokeWidth(2.4f); c.drawPath(path, line);
    if (title != null) fitted(c, bold, title, (l + r) / 2, t + 34, 19, r - l - 40, 1, Color.WHITE);
  }
  /** A bar as the menus' buttons are: steel, or deep blue and lit in the middle when it is the one to press. */
  private void bar(Canvas c, RectF r, boolean lit, boolean down) {
    if (parts != null) { parts.bar(c, r, lit || down); return; }
    path.reset(); path.addRoundRect(r, 7, 7, Path.Direction.CW);
    if (lit) paint.setShader(new RadialGradient(r.centerX(), r.centerY(), r.width() * .55f, down ? 0xff5c7cf0 : 0xff3a55c8, 0xff070d38, Shader.TileMode.CLAMP));
    else paint.setShader(new LinearGradient(0, r.top, 0, r.bottom, new int[] {down ? 0xe66f86c4 : 0xd9566a9e, down ? 0xe64a62a6 : 0xd92b3d74, 0xe6141f4c}, new float[] {0, .3f, 1}, Shader.TileMode.CLAMP));
    c.drawPath(path, paint);
    paint.setShader(new LinearGradient(0, r.top, 0, r.top + r.height() * .45f, 0x66ffffff, 0x0affffff, Shader.TileMode.CLAMP));
    box.set(r.left + 3, r.top + 2.5f, r.right - 3, r.top + r.height() * .42f); c.drawRoundRect(box, 5, 5, paint); paint.setShader(null);
    line.setColor(lit ? 0xff7fb4ff : 0x80a9c3ee); line.setStrokeWidth(1.6f); c.drawPath(path, line);
  }
  private Item item(float l, float t, float r, float b, String help, Runnable go) { Item i = new Item(); i.r.set(l, t, r, b); i.help = help; i.go = go; items.add(i); return i; }
  private boolean down(int i) { return pressed != null && i < last.size() && last.get(i) == pressed || pressed != null && i < items.size() && items.get(i).r.equals(pressed.r); }
  private boolean aimed(int i) { return pad && focus == i; }
  private void button(Canvas c, float l, float t, float r, float b, String label, boolean lit, String help, Runnable go) {
    int n = items.size(); Item i = item(l, t, r, b, help, go);
    bar(c, i.r, lit, down(n));
    if (aimed(n) || lit && !pad) edge(c, i.r);
    fitted(c, bold, label, (l + r) / 2, (t + b) / 2 + 6.5f, 17, r - l - 28, 1, Color.WHITE);
  }

  // the main menu: the logo, how it is set now, and the four tabs
  private void home(Canvas c) {
    logo(c);
    int l = options.chosen;
    Bitmap[] icons = {flag, gear, card, globe};
    String[] names = {say("PLAY"), say("SETTINGS"), say("FILES"), say("UPDATES")};
    String[] helps = {say("Start the game at this level") + ": " + Options.name(l) + ", " + options.label(l, 0) + ", " + say("up to %s frames a second", options.label(l, 1)), say("Picture quality, language and device test"), say("Your own copies of the game"), say("Looks whether there is a new version of this app")};
    Runnable[] does = {host::play, () -> show(SETTINGS), () -> show(FILES), host::update};
    float w = (right - left) / 4;
    for (int i = 0; i < 4; i++) tab(c, left + w * i, 520, w - 6, names[i], icons[i], i == 0, helps[i], does[i]);
    if (update != null) image(c, star, ball[0] + 26, ball[1] - 26, 34, 255);  // (there is a new one: by the last tab)
    button(c, right - 220, 46, right, 98, say("CREDITS"), false, say("Who made this app and the game"), () -> show(CREDITS));
    din(c, say("Version %s", Updater.version(getContext())), right, 700, 13, 2, SOFT);
  }
  static long spun;  // when the logo came in; 0: it still has to
  /** The logo's entrance as the game's title screen has it, taken from there picture by picture: second, turned by (degrees), size. */
  private static final float[] SPIN = {0, 0, 0, .1f, 180, .27f, .2f, 365, .52f, .3f, 560, .8f, .333f, 627, .9f, .38f, 690, 1, .433f, 723, 1, .467f, 728, 1, .5f, 723, 1, .533f, 718, 1, .567f, 714, 1, .6f, 718, 1, .633f, 721, 1, .667f, 724, 1, .7f, 721, 1, .733f, 717, 1, .767f, 716, 1, .8f, 718, 1, .85f, 719.3f, 1, .9f, 720, 1};
  private void logo(Canvas c) {
    float x = vw / 2, y = 268, high = Math.min(390, (right - left) / 2);
    if (spun == 0 && asked == null) spun = System.nanoTime();
    float s = spun == 0 ? 0 : (System.nanoTime() - spun) / 1e9f - .35f;  // (Android is still opening the app at first)
    int n = SPIN.length;
    if (s >= SPIN[n - 3]) { image(c, logo, x, y, high, 255); return; }
    if (spun != 0) postInvalidateOnAnimation();
    if (s <= 0) return;
    int i = 0; while (s >= SPIN[i + 3]) i += 3;
    float k = (s - SPIN[i]) / (SPIN[i + 3] - SPIN[i]), turn = SPIN[i + 1] + (SPIN[i + 4] - SPIN[i + 1]) * k, size = SPIN[i + 2] + (SPIN[i + 5] - SPIN[i + 2]) * k;
    c.save(); c.rotate(turn, x, y); image(c, logo, x, y, high * size, 255); c.restore();
  }
  private final float[] ball = new float[3];
  /** A tab of the main menu: slanted on the left, round where its picture is, cut off on the right. */
  private void tab(Canvas c, float l, float t, float w, String name, Bitmap icon, boolean main, String help, Runnable go) {
    int n = items.size(); item(l, t - 14, l + w, t + 78, help, go);
    boolean lit = pad ? focus == n : main || down(n);
    parts.tab(c, l, t, l + w, 66, lit, lit, ball); float cx = ball[0], cy = ball[1], r = ball[2];
    image(c, icon, cx, cy, 45 * r, 255); parts.shine(c, cx, cy, 31 * r);
    fitted(c, bold, name, l + 38, t + 43, 20, cx - 44 - l - 38, 0, Color.WHITE);
  }

  // the levels and the general settings on the left, the settings of the chosen one on the right
  private void graphics(Canvas c) {
    title(c, say("SETTINGS"), say("Choose a level and change it"));
    Options.Test t = options.test();
    int best = t == null ? -1 : options.advised(t);
    float w = 342, h = 96;
    framed.setEmpty();
    for (int i = 0; i < 5; i++) {
      final int l = i; float y = 122 + i * (h + 5.5f), m = y + h / 2; boolean on = at() == i;
      Item it = item(left, y, left + w, y + h, i < 4 ? about(i) : say("Language and touch controls"), () -> { general = l == 4; if (l < 4) options.choose(l); scroll = 0; invalidate(); }); it.sound = Sound.NAVIGATE;
      bar(c, it.r, on, down(i));
      if (pad ? aimed(i) : on) framed.set(it.r);
      if (i == 4) {
        round(c, left + 58, m, 33, on); image(c, gear, left + 58, m, 46, 255); parts.shine(c, left + 58, m, 33);
        fitted(c, bold, say("GENERAL"), left + 116, y + 46, 19, w - 130, 0, Color.WHITE);
        fitted(c, din, say("Language") + ": " + options.languageLabel(false), left + 117, y + 66, 13.5f, w - 130, 0, SOFT);
        fitted(c, din, say("Touch controls") + ": " + options.controlsLabel(), left + 117, y + 83, 13.5f, w - 130, 0, SOFT);
        continue;
      }
      image(c, medals[i], left + 58, m, 82, 255); float high = y + (t == null ? 54 : 46);  // (below the gloss)
      fitted(c, bold, Options.name(i), left + 116, high, 19, w - 186, 0, Color.WHITE);
      float x = left + 116 + Math.min(w - 186, bold.width(Options.name(i), 19)) + 18;
      if (options.changed(i)) { image(c, star, x, high - 7, 21, 255); x += 27; }
      if (i == best) image(c, ribbon, x + 2, high - 7, 26, 255);
      fitted(c, din, options.label(i, 0), left + 117, high + (t == null ? 23 : 20), t == null ? 14 : 13.5f, w - 130, 0, SOFT);
      if (t != null) fitted(c, din, say("cool %s · hot %s", options.rate(t, i, false), options.rate(t, i, true)), left + 117, high + 37, 13.5f, w - 130, 0, SOFT);
    }
    if (!framed.isEmpty()) edge(c, framed);
    framed.setEmpty();
    float pl = left + w + 22, rh = 48; int l = options.chosen, n = general ? GENERAL_ROWS : options.rows.length;
    boolean changed = !general && options.changed(l), tuned = !general && t != null && options.optimized(t, l);
    panel(c, pl, 122, right, 624, general ? say("GENERAL") : changed ? say(tuned ? "%s  OPTIMIZED" : "%s  CHANGED", Options.name(l)) : Options.name(l));
    // back to the level as it comes, or as it suits this phone; lit when that is how it stands
    if (!general) {
      float half = (right - pl - 36 - 12) / 2; boolean plain = !changed;
      reset(c, pl + 18, pl + 18 + half, say("RESET TO DEFAULT"), plain, say("Puts everything in this level back to how it came"), () -> { options.restore(l); invalidate(); });
      reset(c, right - 18 - half, right - 18, say("RESET TO OPTIMIZED"), tuned, say(t == null ? "This needs the device test first" : "Resets this level, with a resolution that stays smooth on your device, even when it is hot"), () -> { if (t == null) host.test(); else options.optimize(t, l); invalidate(); });
    }
    list.set(pl + 4, general ? 174 : 236, right - 4, 620);
    most = Math.max(0, n * (rh + 8) + 12 - list.height()); scroll = clamp(scroll); float y = list.top + (general ? 10 : 4) - scroll, r = right - (most > 0 ? 40 : 18);
    c.save(); c.clipRect(list);
    for (int i = 0; i < n; i++, y += rh + 8) {
      final int k = i;
      if (general) generalRow(c, i, pl + 18, y, r, y + rh);
      else row(c, pl + 18, y, r, y + rh, options.rows[i].name, options.rows[i].help, options.label(l, i), options.rows[i].at(options.get(l, i)), options.rows[i].values.length, options.changed(l, i), by -> options.step(k, by));
    }
    if (!framed.isEmpty()) edge(c, framed);
    c.restore();
    if (most > 0) parts.scroll(c, right - 36, list.top + 2, (list.height() - 8) / 451, scroll / most);
    button(c, right - 250, 46, right, 98, say("DEVICE TEST"), false, say("Let your device drive a short race to find the best level"), () -> show(TEST));  // (last: the levels are found by their number)
  }
  /** The settings that are the same at every level. */
  private static final int GENERAL_ROWS = 3;
  private void generalRow(Canvas c, int i, float l, float t, float r, float b) {
    if (i == 2) {
      String help = say("The buttons, race screen and pause menu of the mobile game, or those of the Windows version. With a controller you always get the Windows ones.");
      row(c, l, t, r, b, say("Touch controls"), help, options.controlsLabel(), options.windowsControls() ? 1 : 0, 2, false, by -> {
        boolean windows = by > 0;
        if (windows == options.windowsControls()) return false;
        options.setWindowsControls(windows);
        return true;
      });
      return;
    }
    final boolean game = i == 1;
    row(c, l, t, r, b, say(game ? "Game language" : "Launcher language"), languageHelp(game), options.languageLabel(game), options.languageAt(game), Options.languages(game).length, false, by -> {
      boolean changed = options.stepLanguage(game, by);
      if (changed && !game) post(host::languageChanged);
      return changed;
    });
  }
  private String languageHelp(boolean game) {
    boolean follows = Options.followsPhone(game);
    if (!game) return say(follows ? "The language of this start screen. Device follows your device." : "The language of this start screen. It does not have your device's language, so Automatic is English.");
    if (!files.speech(options.gameLanguage())) return say("The speech in this language is not on the device yet and stays English. You can get it at Files.");
    return say(follows ? "Texts and speech in the game. Device follows your device." : "Texts and speech in the game. It does not have your device's language, so Automatic is English.");
  }
  private final RectF framed = new RectF();  // (the glowing edge goes over what is next to it)
  /** The round place of a picture, as on the tabs. */
  private void round(Canvas c, float x, float y, float r, boolean lit) {
    parts.ball(c, x, y, r, lit);
  }
  /** The green mark of the level that suits the phone best. */
  private void tick(Canvas c, float x, float y, float r) {
    paint.setShader(new RadialGradient(x - r * .3f, y - r * .4f, r * 1.4f, 0xff8dffa0, 0xff0f9a3c, Shader.TileMode.CLAMP)); c.drawCircle(x, y, r, paint); paint.setShader(null);
    line.setColor(Color.WHITE); line.setStrokeWidth(r * .14f); c.drawCircle(x, y, r, line);
    line.setStrokeWidth(r * .28f); path.reset(); path.moveTo(x - r * .46f, y + r * .04f); path.lineTo(x - r * .12f, y + r * .4f); path.lineTo(x + r * .5f, y - r * .36f); c.drawPath(path, line);
  }
  private String about(int l) {
    return say(new String[] {"For lighter devices, or to play as long as possible on one charge", "Stays smooth, even when the device gets hot", "Native resolution, with the PC version's graphics", "Everything at its best. Only for the fastest devices"}[l]);
  }
  private void reset(Canvas c, float l, float r, String label, boolean is, String help, Runnable go) {
    int n = items.size(); Item it = item(l, 180, r, 230, help, go);
    bar(c, it.r, is, down(n));
    if (aimed(n) || is && !pad) edge(c, it.r);
    fitted(c, bold, label, (l + r) / 2, 210.5f, 14.5f, r - l - 24, 1, Color.WHITE);
  }
  private interface Step { boolean by(int way); }
  private void row(Canvas c, float l, float t, float r, float b, String name, String help, String label, int at, int count, boolean changed, Step step) {
    int n = items.size(); float mid = l + (r - l) * .46f, y = (t + b) / 2;
    Item it = item(l, t, r, b, help, null); it.list = true; it.lower = mid + 58; it.higher = r - 62; it.arrows = mid - 8; it.side = by -> { if (step.by(by)) { Sound.make(Sound.NAVIGATE); performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK); invalidate(); } };
    if (b < list.top || t > list.bottom) return;
    boolean lit = aimed(n) || !pad && help.equals(helpKept); bar(c, it.r, lit, false);
    if (lit) framed.set(it.r);  // (without a pad: the one explained below)
    fitted(c, bold, name.toUpperCase(java.util.Locale.ROOT), l + 20, y + 5.5f, 15.5f, mid - l - 56, 0, Color.WHITE);
    if (changed) image(c, star, mid - 20, y, 20, 255);
    parts.arrow(c, mid + 30, y, -1, at > 0); parts.arrow(c, r - 34, y, 1, at < count - 1);
    parts.value(c, mid + 54, t + 6, r - 58, b - 6);
    fitted(c, din, label, (mid + 54 + r - 58) / 2, y + 6, 17, r - mid - 140, 1, Color.WHITE);
  }

  // the phone's test
  private void test(Canvas c) {
    title(c, say("DEVICE TEST"), say("Which level suits your device?"));
    Options.Test t = options.test();
    float pl = left, pr = right, mid = left + 440;
    panel(c, pl, 122, mid, 624, say("HOW IT WORKS"));
    tint(Color.WHITE);
    float y = din.wrap(c, say("The device drives part of a race by itself on one of the heaviest tracks and measures how long each frame takes.\n\nTakes about a minute. Your progress in the game stays as it is.\n\nLet it cool down first when it is hot."), pl + 28, 208, 390, 17, 28, 0, text);
    button(c, pl + 24, 548, mid - 24, 606, t == null ? say("START TEST") : say("TEST AGAIN"), t == null, say("Start the test"), host::test);
    panel(c, mid + 22, 122, pr, 624, say("RESULT"));
    float l = mid + 22;
    if (t == null) { tint(SOFT); din.wrap(c, say("No result yet. After the test you see here how many frames a second to expect at each level."), (l + pr) / 2, 340, pr - l - 120, 19, 32, 1, text); return; }
    int best = options.advised(t); float x1 = l + (pr - l) * .52f, x2 = l + (pr - l) * .70f;
    din(c, say("cool"), x1, 202, 16, 1, SOFT); din(c, say("hot"), x2, 202, 16, 1, SOFT);
    for (int i = 0; i < 4; i++) {
      final int k = i; float a = 214 + i * 88, b = a + 80;
      if (i == best) { box.set(l + 18, a + 2, pr - 18, b - 2); parts.mark(c, box, 0xff8dffb0); }
      image(c, medals[i], l + 58, a + 40, 66, 255);
      fitted(c, bold, Options.name(i), l + 104, a + (i == best ? 37 : 49), 19, x1 - l - 160, 0, Color.WHITE);
      if (i == best) { image(c, ribbon, l + 115, a + 57, 24, 255); fitted(c, bold, say("BEST FIT"), l + 130, a + 62.5f, 11.5f, x1 - l - 176, 0, Color.WHITE); }
      int cool = options.rate(t, i, false), hot = options.rate(t, i, true);
      bold(c, String.valueOf(cool), x1, a + 51, 24, 1, 255); text.setColorFilter(null); bold.draw(c, String.valueOf(hot), x2, a + 51, 24, 1, text);
      // the chosen one looks as what is chosen does in the game's menus: deep blue with a glowing edge
      boolean on = options.chosen == i; int n = items.size();
      Item it = item(pr - 176, a + 14, pr - 28, a + 66, about(i), () -> { options.choose(k); invalidate(); });
      bar(c, it.r, on, down(n));
      if (pad ? aimed(n) : on) edge(c, it.r);
      fitted(c, bold, say(on ? "CHOSEN" : "CHOOSE"), it.r.centerX(), it.r.centerY() + 7.5f, 15, it.r.width() - 22, 1, Color.WHITE);
    }
    boolean processor = options.processorBound(t);
    din(c, processor ? say("The processor sets the pace here: a lower level does not make it faster.") : say("Frames a second in the heaviest races, estimated from the test."), (l + pr) / 2, 600, 14.5f, 1, processor ? GOLD : SOFT);
  }

  // the credits: as those of the game (its movie of them), whose names stand in assets/credits.txt, with the makers of this version before them
  private static final float ABOVE = -560, LINE = 31.46f, RATE = 120;  // (how far below its place the first line comes in; the movie's lines are that far apart, and go that far in a second)
  private static final long REST = 3_000_000_000L;
  private String[] names;
  private long still, rolled;  // until when it does not go on by itself, after the player moved it
  private float pace;
  private boolean held, stays;
  private void awake(boolean on) { if (stays != on) { stays = on; post(() -> setKeepScreenOn(on)); } }
  private String[] names() {
    StringBuilder s = new StringBuilder(">" + say("Android version") + "\nJustMLC\n\n>Re-Transformed\nTyaap\n\n\n");
    try (java.io.InputStream in = getContext().getAssets().open("credits.txt")) { s.append(new String(in.readAllBytes(), java.nio.charset.StandardCharsets.UTF_8)); } catch (IOException e) { throw new RuntimeException(e); }
    return s.toString().split("\n");  // (a heading has a > before it, as in the iOS version's own list; a second column a tab)
  }
  private void credits(Canvas c) {
    if (names == null) names = names();
    most = 110 + (names.length - 1) * LINE - 360;  // (the last line ends in the middle)
    long now = System.nanoTime(); float dt = Math.min(.1f, (now - rolled) / 1e9f); rolled = now;
    if (held || !fling.isFinished()) { still = now + REST; pace = 0; }
    else if (now >= still && asked == null) { pace = Math.min(1, pace + dt / .6f); scroll = Math.min(most, scroll + RATE * pace * dt); }
    awake(scroll < most);
    if (scroll < most) postInvalidateOnAnimation();
    paint.setShader(new LinearGradient(0, 0, vw * .62f, 0, 0xd9000010, 0x00000010, Shader.TileMode.CLAMP)); c.drawRect(-60, -above, vw, 720 + above, paint); paint.setShader(null);
    float high = Math.min(300, (right - left) * .27f), x = left + 104; image(c, logo, right - 40 - high * logo.getWidth() / logo.getHeight() / 2, 340, high, 255);
    for (int i = Math.max(0, (int) ((scroll - 110 - above) / LINE)); i < names.length; i++) {
      float y = 110 + i * LINE - scroll; if (y > 745 + above) break;
      String s = names[i]; if (s.isEmpty()) continue;
      if (s.charAt(0) == '>') { din(c, s.substring(1), x, y, 18.5f, 0, 0xff91f1fc); continue; }
      int two = s.indexOf('\t'); din(c, two < 0 ? s : s.substring(0, two), x, y, 18.5f, 0, Color.WHITE); if (two >= 0) din(c, s.substring(two + 1), x + 323, y, 18.5f, 0, Color.WHITE);
    }
    parts.scroll(c, right - 12, 149, 1, scroll / most);  // (as large and as high as on the game's own pages)
  }

  // the game's files: where they come from, and whether they are there
  private void files(Canvas c) {
    if (copying != null) { if (plain) simple(c); else copying(c); return; }
    title(c, say("FILES"), say("From your own copies of the game"));
    boolean there = files.missing() == null, ios = files.art.hasIos(), can = files.canStart(); float m = vw / 2, half = Math.min(m - left, 560);
    source(c, m - half, m - 11, say("PC VERSION"), say("The folder of Sonic & All-Stars Racing Transformed from your PC, or a .zip, .7z or .rar of it. About 8 GB."), files.pcChosen(), there);
    source(c, m + 11, m + half, say("IOS VERSION"), say("The .ipa of the iOS version, or a folder, .zip, .7z or .rar with it. The touch buttons and the race screen come from it."), files.iosChosen(), ios);
    int language = options.gameLanguage(); boolean mute = there && !files.speech(language);  // (the speech of the game's language)
    String s = looking != null ? looking : problem != null ? problem : can ? "" : there && ios ? mute ? say("The game is ready. Only the speech (%s) is still missing: choose your PC version again. Only what is missing is copied.", Options.gameLanguageName(language)) : say("The game is ready. There is nothing to do.") : say("Choose both. What you chose stays as it is.");
    tint(problem != null && looking == null ? GOLD : Color.WHITE); din.wrap(c, s, m, can && looking == null ? 526 : 548, half * 2 - 20, 17, 26, 1, text);
    if (can && looking == null) button(c, m - 230, problem == null ? 526 : 572, m + 230, problem == null ? 588 : 628, say("START COPYING"), true, say("Copies what the game needs and gets everything ready"), host::take);
    if (looking == null && Own.is(getContext())) {  // (last: the first thing here is choosing the files; not in the shared app, whose progress does not go over)
      button(c, right - 532, 46, right - 272, 98, say("EXPORT SAVE"), false, say("Puts your progress in a file, for another device or the PC version"), host::exportSave);
      button(c, right - 260, 46, right, 98, say("LOAD SAVE"), false, say("Takes your progress from such a file, also from the PC version"), host::importSave);
    }
  }
  private void source(Canvas c, float l, float r, String name, String about, boolean chosen, boolean there) {
    panel(c, l, 122, r, 490, name);
    tint(Color.WHITE); din.wrap(c, about, l + 26, 208, r - l - 52, 17, 28, 0, text);
    String s = chosen ? say("Found") : there ? say("On the device") : say("Still needed"); boolean good = chosen || there;
    if (good) tick(c, l + 38, 382, 13);
    din(c, s, l + (good ? 62 : 26), 388, 18, 0, good ? 0xff8dffb0 : GOLD);
    float m = (l + r) / 2; boolean lit = !good && looking == null;
    button(c, l + 20, 414, m - 7, 470, say("CHOOSE FILE"), lit, say("Choose a file on the device"), () -> { if (looking == null) host.chooseFile(); });
    button(c, m + 7, 414, r - 20, 470, say("CHOOSE FOLDER"), lit, say("Choose a folder on the device"), () -> { if (looking == null) host.chooseFolder(); });
  }
  /** The first piece of the copying, for which the game's own pictures are not there yet. */
  private void simple(Canvas c) {
    float m = vw / 2, l = m - 300, r = m + 300; int n = copying.indexOf("   ");
    panel(c, l, 200, r, 520, making ? say("YOUR OWN APP") : fetching ? say("UPDATE") : say("COPYING"));
    fitted(c, din, n < 0 ? copying : copying.substring(0, n), m, 312, 20, 540, 1, Color.WHITE); if (n >= 0) fitted(c, din, copying.substring(n + 3), m, 344, 17, 540, 1, SOFT);
    paint.setColor(0xb3050d33); c.drawRoundRect(l + 40, 376, r - 40, 404, 6, 6, paint); paint.setColor(CYAN); c.drawRoundRect(l + 43, 379, l + 43 + 514 * copied, 401, 4, 4, paint); paint.setColor(Color.BLACK);
    tint(SOFT); din.wrap(c, making ? say("Your device makes the app with the icon of your iOS version. Android asks whether it may be installed.") : fetching ? say("Downloading. Keep the app open.") : say("Copying. Keep the app open."), m, 448, 540, 17, 26, 1, text);
  }

  // while the files are copied: the slot machine of the game's loading screen, and how far it is
  private void copying(Canvas c) {
    float side = Math.max(300, Math.min(520, (right - left) * .37f)), k = Math.min((right - left - side - 40) / SlotMachine.WIDE, 556 / SlotMachine.HIGH);
    float free = right - left - side - SlotMachine.WIDE * k, x = left + free / 3, y = 336 - SlotMachine.HIGH * k / 2, l = right - side - free / 3, r = l + side, m = (l + r) / 2;
    item(x, y, x + SlotMachine.WIDE * k, y + SlotMachine.HIGH * k, say("Three the same and you win. It is only for fun."), slot::spin).sound = null;
    c.save(); c.translate(x, y); c.scale(k, k); slot.draw(c); c.restore();
    panel(c, l, 96, r, 576, fetching ? say("UPDATE") : say("COPYING"));
    saving(c, m, 250, 1.35f);
    int n = copying.indexOf("   "); String file = n < 0 ? copying : copying.substring(0, n), done = n < 0 ? "" : copying.substring(n + 3);
    fitted(c, din, file, m, 372, 18, side - 50, 1, Color.WHITE); fitted(c, din, done, m, 400, 16, side - 50, 1, SOFT);
    float x0 = l + 66, x1 = r - 66, at = x0 + (x1 - x0) * copied;  // (as the game's own sliders)
    parts.slider(c, l + 30, r - 30, 450, 1.3f, (at - l - 30) / (side - 60)); parts.knob(c, at, 450, 1.3f); bold(c, (int) (copied * 100) + "%", at, 458, 19, 1, 255);
    tint(SOFT); din.wrap(c, fetching ? say("Downloading. Keep the app open.") : say("Copying. Keep the app open."), m, 528, side - 40, 16, 24, 1, text);
    postInvalidateOnAnimation();
  }
  /** The game's saving icon: a ring with a diskette that comes and goes, and a star that runs around it (once in 80 frames). */
  private void saving(Canvas c, float x, float y, float k) {
    float f = System.nanoTime() / 1000000 % 1333 / 1333f * 80, shown = f < 40 ? .6f : .6f * Math.abs(f - 60) / 20;
    image(c, saveBack, x, y, 130 * k, 255); image(c, saveRing, x, y, 138 * k, 255); image(c, saveDisk, x, y, 48 * k, (int) (255 * shown));
    c.save(); c.rotate(f * 4.5f, x, y); image(c, saveStar, x, y, 115 * k, 255); c.restore();
  }

  /** The line at the bottom with what the chosen thing does, and the round button back. */
  private void bottom(Canvas c) {
    float x = left + 6;
    if (page != HOME && copying == null && !plain) {
      int n = items.size(); item(left - 14, 634, left + 66, 714, say("Back"), this::goBack).sound = null; float cx = left + 26, cy = 673;
      parts.back(c, cx, cy, 35, down(n) || aimed(n));
      x = left + 84;
    }
    if (page == CREDITS) return;
    line.setColor(0x99a9c3ee); line.setStrokeWidth(1.4f); c.drawLine(x, 646, right, 646, line);
    String s = pressed != null ? pressed.help : focus < items.size() ? items.get(pad ? focus : page == SETTINGS ? at() : 0).help : "";
    fitted(c, din, helpKept != null && !pad ? helpKept : s, x, 676, 17, right - x, 0, Color.WHITE);
  }

  // a question over the page, as the game's warnings
  private void question(Canvas c, float in) {
    paint.setColor(Color.argb((int) (186 * in), 2, 8, 34)); c.drawRect(0, -above, vw, 720 + above, paint); paint.setColor(Color.BLACK);
    int n = asked.buttons.length; float half = 330, l = vw / 2 - half, r = vw / 2 + half, k = .9f + .1f * in;
    float text2 = din.wrap(null, asked.text, vw / 2, 0, 2 * half - 80, 18, 27, 1, text), high = Math.max(330, 86 + text2 + 26 + n * 56 + 16), t = 360 - high / 2, b = t + high;
    c.save(); c.scale(k, k, vw / 2, 360);
    if (parts != null) { parts.window(c, l, t, r, b, true); fitted(c, bold, asked.title, vw / 2, t + 35, 20, r - l - 60, 1, Color.WHITE); }
    else { path.reset(); path.addRoundRect(l, t, r, b, 12, 12, Path.Direction.CW); paint.setColor(0xe6062a5c); c.drawPath(path, paint); paint.setColor(Color.BLACK); panel(c, l, t, r, b, asked.title); }
    tint(Color.WHITE); din.wrap(c, asked.text, vw / 2, t + 86, 2 * half - 80, 18, 27, 1, text);
    for (int i = 0; i < n; i++) { final int k2 = i; float y = b - 24 - (n - i) * 56 + 8; button(c, l + 34, y, r - 34, y + 42, asked.buttons[i], i == 0, "", () -> answer(k2)); }
    c.restore();
  }

  // ---- fingers
  private final OverScroller fling;
  private VelocityTracker speed;
  private float downX, downY, downScroll;
  private boolean dragging;
  private String helpKept;
  private float lowest() { return page == CREDITS ? ABOVE : 0; }
  private float clamp(float y) { return Math.max(lowest(), Math.min(most, y)); }
  private static void press(Item t) { if (t.sound != null) Sound.make(t.sound); t.go.run(); }
  private Item under(float x, float y) {
    for (int i = items.size() - 1; i >= 0; i--) { Item t = items.get(i); if (t.r.contains(x, y) && (!t.list || list.contains(x, y))) return t; }
    return null;
  }
  @Override public boolean onTouchEvent(MotionEvent e) {
    if (unit == 0) return true;
    float x = (turned ? e.getY() : e.getX()) / unit, y = (turned ? getWidth() - e.getX() : e.getY()) / unit - above;
    switch (e.getActionMasked()) {
      case MotionEvent.ACTION_DOWN:
        pad = false; fling.abortAnimation(); downX = x; downY = y; downScroll = scroll; dragging = false; held = true; pressed = System.nanoTime() < resting ? null : under(x, y);
        speed = VelocityTracker.obtain(); speed.addMovement(e); break;
      case MotionEvent.ACTION_MOVE:
        if (speed != null) speed.addMovement(e);
        if (!dragging && asked == null && (page == CREDITS || page == SETTINGS && most > 0 && list.contains(downX, downY)) && Math.abs(y - downY) > 12) { dragging = true; pressed = null; }
        if (dragging) scroll = clamp(downScroll + downY - y); else if (pressed != null && !pressed.r.contains(x, y)) pressed = null;
        break;
      case MotionEvent.ACTION_UP:
        if (dragging) { speed.addMovement(e); speed.computeCurrentVelocity(1000); fling.fling(0, (int) scroll, 0, (int) ((turned ? speed.getXVelocity() : -speed.getYVelocity()) / unit), 0, 0, (int) lowest(), (int) Math.ceil(most)); }
        else if (pressed != null) { Item t = pressed; for (int i = 0; i < items.size(); i++) if (items.get(i).r.equals(t.r)) focus = i;  // (where a pad goes on from)
          helpKept = t.help.isEmpty() ? null : t.help; if (t.side != null) { if (x >= t.arrows && x < t.lower) t.side.accept(-1); else if (x > t.higher) t.side.accept(1); else Sound.make(Sound.NAVIGATE); } else  // (only the arrows change something; elsewhere a touch explains it)
          if (t.go != null) { performHapticFeedback(HapticFeedbackConstants.CONTEXT_CLICK); int was = page; press(t); if (page != was) helpKept = null; } }
        // falls through
      case MotionEvent.ACTION_CANCEL:
        pressed = null; held = false; if (speed != null) { speed.recycle(); speed = null; } break;
      default: break;
    }
    invalidate();
    return true;
  }

  // ---- keys and pads
  @Override public boolean onKeyDown(int code, KeyEvent e) {
    int dx = code == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : code == KeyEvent.KEYCODE_DPAD_RIGHT ? 1 : 0, dy = code == KeyEvent.KEYCODE_DPAD_UP ? -1 : code == KeyEvent.KEYCODE_DPAD_DOWN ? 1 : 0;
    boolean go = code == KeyEvent.KEYCODE_BUTTON_A || code == KeyEvent.KEYCODE_DPAD_CENTER || code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_BUTTON_START;
    if (code == KeyEvent.KEYCODE_BUTTON_B) { if (!goBack()) host.leave(); return true; }
    if (dx == 0 && dy == 0 && !go) return super.onKeyDown(code, e);
    if (System.nanoTime() < resting) return true;
    if (!pad) { pad = true; if (!go) { invalidate(); return true; } }
    if (page == CREDITS && dy != 0 && asked == null) { fling.startScroll(0, (int) scroll, 0, (int) (clamp(scroll + dy * 190) - scroll), 220); invalidate(); return true; }
    if (items.isEmpty()) return true;
    Item now = items.get(Math.min(focus, items.size() - 1));
    if (go) { if (e.getRepeatCount() == 0) { if (now.go != null) press(now); } }
    else if (dx != 0 && now.side != null) now.side.accept(dx);
    else {
      int best = -1; float least = 1e9f;
      for (int i = 0; i < items.size(); i++) {
        RectF a = now.r, b = items.get(i).r; if (i == focus) continue;
        float ahead = dx != 0 ? dx * (b.centerX() - a.centerX()) : dy * (b.centerY() - a.centerY()), beside = dx != 0 ? Math.max(0, Math.max(b.top - a.bottom, a.top - b.bottom)) : Math.max(0, Math.max(b.left - a.right, a.left - b.right));
        if (ahead < 4) continue;
        float d = ahead + beside * 3; if (d < least) { least = d; best = i; }
      }
      if (best >= 0) { focus = best; Sound.make(Sound.NAVIGATE); Item t = items.get(best); if (t.list) { if (t.r.top < list.top + 8) scroll = clamp(scroll - (list.top + 8 - t.r.top)); if (t.r.bottom > list.bottom - 8) scroll = clamp(scroll + t.r.bottom - list.bottom + 8); } }
    }
    invalidate();
    return true;
  }
}
