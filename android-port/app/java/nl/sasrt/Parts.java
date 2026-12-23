package nl.sasrt;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.Rect;
import android.graphics.RectF;
import java.io.File;
import java.io.IOException;
import java.util.HashMap;

/** The windows, buttons, tabs and sliders of the game's own menus, put together out of their parts (Art) as the game does it: a filling, the gloss over it, and the glowing edge of what is chosen. */
final class Parts {
  private static final String[] NAMES = {"tab", "tab_lit", "tab_gloss", "tab_frame", "ball", "ball_lit", "left", "right", "mark", "mark_in", "back_ball", "ball_shine", "back_arrow", "line", "line_lit", "knob", "value", "value_gloss", "scroll", "scroll_pill",
    "bar", "bar_lit", "bar_gloss", "bar_frame", "box", "box_lit", "box_gloss", "box_frame", "edge_square", "edge_round", "edge_side", "edge_low", "fill_round", "stripes"};
  private static final int BLUE = 0xff00a8ff, DARK = 0x8500001e;
  private final HashMap<String, Bitmap> all = new HashMap<>();
  private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);  // (no soft edges: the pieces of one part have to join)
  private final Rect from = new Rect();
  private final RectF to = new RectF();
  Parts(File folder) throws IOException { for (String n : NAMES) all.put(n, MenuView.picture(folder, n)); }

  private void piece(Canvas c, Bitmap b, int x0, int y0, int x1, int y1, float l, float t, float r, float e) { if (r <= l || e <= t) return; from.set(x0, y0, x1, y1); to.set(l, t, r, e); c.drawBitmap(b, from, to, paint); }
  /** A part made as wide as is needed: its ends keep their shape, k times as large, and what is between them is stretched. */
  private void wide(Canvas c, String name, float l, float t, float r, float k, int left, int right) {
    Bitmap b = all.get(name); int w = b.getWidth(), h = b.getHeight(); float e = t + h * k, a = l + left * k, z = r - right * k;
    if (a > z) { a = l + (r - l) * left / (left + right); z = a; }
    piece(c, b, 0, 0, left, h, l, t, a, e); piece(c, b, left, 0, w - right, h, a, t, z, e); piece(c, b, w - right, 0, w, h, z, t, r, e);
  }
  private void middle(Canvas c, String name, float x, float y, float high, int alpha) {
    Bitmap b = all.get(name); float w = high * b.getWidth() / b.getHeight() / 2; paint.setAlpha(alpha); piece(c, b, 0, 0, b.getWidth(), b.getHeight(), x - w, y - high / 2, x + w, y + high / 2); paint.setAlpha(255);
  }

  // the menus' buttons: a narrow kind, and one for higher ones. Both have 13 around them for the glowing edge.
  private void button(Canvas c, RectF r, String part) {
    boolean low = r.height() < 56; float k = r.height() / (low ? 32 : 70), o = 13 * k;
    wide(c, (low ? "bar" : "box") + part, r.left - o, r.top - o, r.right + o, k, low ? 40 : 44, low ? 40 : 44);
  }
  void bar(Canvas c, RectF r, boolean lit) { button(c, r, lit ? "_lit" : ""); button(c, r, "_gloss"); }
  void frame(Canvas c, RectF r) { c.save(); c.clipOutRect(r.left + 1.5f, r.top + 1.5f, r.right - 1.5f, r.bottom - 1.5f); button(c, r, "_frame"); c.restore(); }  // (its picture is dark inside, which belongs behind the button)
  /** The thinner edge, in a colour of choice. */
  void mark(Canvas c, RectF r, int colour) {
    float k = r.height() / 80, o = 8 * k;
    wide(c, "mark_in", r.left - o, r.top - o, r.right + o, k, 40, 40); tint(colour); wide(c, "mark", r.left - o, r.top - o, r.right + o, k, 40, 40); tint(0);
  }
  private void tint(int colour) { paint.setAlpha(colour == 0 ? 255 : Color.alpha(colour)); paint.setColorFilter(colour == 0 ? null : new PorterDuffColorFilter(colour | 0xff000000, PorterDuff.Mode.MULTIPLY)); }

  /** The window of the game's warnings: see-through blue with fine stripes, square above and round below, a dark band along its edge, and a dark place for the title. */
  void window(Canvas c, float l, float t, float r, float b, boolean title) {
    final int see = 153; final float n = 36; Bitmap p = all.get("fill_round"), q = all.get("stripes");
    paint.setColor(BLUE); paint.setAlpha(see); c.drawRect(l, t, r, b - n, paint); c.drawRect(l + n, b - n, r - n, b, paint); paint.setColor(Color.BLACK);
    tint((see << 24) | (BLUE & 0xffffff)); piece(c, p, 0, 0, 36, 36, l, b - n, l + n, b); mirrored(c, p, r - n, b - n);
    tint(DARK);
    Bitmap s = all.get("edge_square"), e = all.get("edge_round"), v = all.get("edge_side"), h = all.get("edge_low");
    piece(c, s, 0, 0, 36, 36, l, t, l + n, t + n); mirrored(c, s, r - n, t); piece(c, e, 0, 0, 36, 36, l, b - n, l + n, b); mirrored(c, e, r - n, b - n);
    piece(c, v, 0, 4, 36, 32, l, t + n, l + n, b - n); piece(c, h, 4, 0, 32, 36, l + n, b - n, r - n, b);
    c.save(); c.scale(-1, 1, r - n / 2, 0); piece(c, v, 0, 4, 36, 32, r - n, t + n, r, b - n); c.restore();
    c.save(); c.scale(1, -1, 0, t + n / 2); piece(c, h, 4, 0, 32, 36, l + n, t, r - n, t + n); c.restore();
    tint(0);
    float head = title ? t + 46 : t + 8;
    if (title) { paint.setColor(DARK); c.drawRect(l + 8, t + 8, r - 8, head, paint); paint.setColor(Color.BLACK); head += 2; }
    c.save(); c.clipRect(l + 8, head, r - 8, b - 8); paint.setAlpha(92);  // (this and see: as in the game, measured there)
    for (float x = l + 8; x < r - 8; x += q.getWidth()) piece(c, q, 0, 0, q.getWidth(), q.getHeight(), x, head, x + q.getWidth(), b - 8);
    c.restore(); paint.setAlpha(255);
  }
  private void mirrored(Canvas c, Bitmap b, float l, float t) { c.save(); c.scale(-1, 1, l + 18, 0); piece(c, b, 0, 0, 36, 36, l, t, l + 36, t + 36); c.restore(); }

  /** A tab of the main menu between l and r; where its ball is comes back in at. */
  void tab(Canvas c, float l, float t, float r, float high, boolean lit, boolean framed, float[] at) {
    float k = high / 54, a = l - 17 * k, z = r + 17 * k, y = t - 31 * k;
    wide(c, lit ? "tab_lit" : "tab", a, y, z, k, 75, 125); wide(c, "tab_gloss", a, y, z, k, 75, 125); if (framed) wide(c, "tab_frame", a, y, z, k, 75, 125);
    at[0] = z - 73 * k; at[1] = y + 45 * k; at[2] = k;
  }
  void ball(Canvas c, float x, float y, float r, boolean lit) { middle(c, lit ? "ball_lit" : "ball", x, y, r * 2 / .927f, 255); }
  void shine(Canvas c, float x, float y, float r) { middle(c, "ball_shine", x, y, r * 2 / .91f, 255); }
  void back(Canvas c, float x, float y, float r, boolean lit) { if (lit) ball(c, x, y, r, true); else middle(c, "back_ball", x, y, r * 2 / .91f, 255); shine(c, x, y, r); middle(c, "back_arrow", x, y, r * 2.1f, 255); }
  void arrow(Canvas c, float x, float y, int way, boolean can) { middle(c, way < 0 ? "left" : "right", x, y, 46, can ? 255 : 60); }
  /** What a setting is at, as the game's switches show it, and under it how far that is, as its sliders do. */
  void value(Canvas c, float l, float t, float r, float b) { float k = (b - t) / 32; wide(c, "value", l, t, r, k, 8, 8); wide(c, "value_gloss", l, t, r, k, 8, 8); }
  void slider(Canvas c, float l, float r, float y, float k, float part) {
    float t = y - 30 * k; wide(c, "line", l, t, r, k, 6, 6);
    if (part <= 0) return;
    c.save(); c.clipRect(l, t, l + (r - l) * part, t + 58 * k); wide(c, "line_lit", l, t, r, k, 6, 6); c.restore();
  }
  void knob(Canvas c, float x, float y, float k) { middle(c, "knob", x, y, 58 * k, 255); }
  /** The menus' scroll bar with its top left at l t, k times as large: a picture of 32 x 451 that the game never stretches, with a knob that goes 332 down (at: 0 the top, 1 the end). */
  void scroll(Canvas c, float l, float t, float k, float at) {
    Bitmap b = all.get("scroll"), p = all.get("scroll_pill"); float x = l + 6 * k, y = t + (40 + 332 * Math.max(0, Math.min(1, at))) * k;
    piece(c, b, 0, 0, b.getWidth(), b.getHeight(), l, t, l + b.getWidth() * k, t + b.getHeight() * k); piece(c, p, 0, 0, p.getWidth(), p.getHeight(), x, y, x + p.getWidth() * k, y + p.getHeight() * k);
  }
}
