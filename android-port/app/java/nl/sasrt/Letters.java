package nl.sasrt;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.util.SparseArray;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStreamReader;

/** The game's own letters (Art): a picture with all of them, and where each is. Until the player's files are there, the phone's letters. */
final class Letters {
  private static final class Glyph { int x, y, w, h, left, up, step; }
  private final Bitmap page;
  private final SparseArray<Glyph> glyphs = new SparseArray<>();
  private final java.util.HashMap<Integer, Integer> kern = new java.util.HashMap<>();
  private final float cap;  // how high a capital is in the picture
  private final Rect from = new Rect();
  private final RectF to = new RectF();
  private final Paint plain;  // the phone's letters

  /** The phone's own letters. */
  Letters(boolean bold) {
    page = null; cap = 71;
    plain = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    plain.setTypeface(Typeface.create(bold ? "sans-serif-condensed" : "sans-serif", bold ? Typeface.BOLD : Typeface.NORMAL));
    plain.setTextSize(100); plain.setColor(0xffffffff);
  }
  Letters(File folder, String name) throws IOException {
    plain = null;
    BitmapFactory.Options o = new BitmapFactory.Options();
    o.inScaled = false;
    page = BitmapFactory.decodeFile(new File(folder, name + ".png").getPath(), o);
    if (page == null) throw new IOException(name);
    page.setHasMipMap(true);
    try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(new File(folder, name + ".txt"))))) {
      for (String l; (l = r.readLine()) != null; ) {
        String[] p = l.split(" ");
        if (p[0].equals("g")) {
          Glyph g = new Glyph();
          g.x = Integer.parseInt(p[2]); g.y = Integer.parseInt(p[3]); g.w = Integer.parseInt(p[4]); g.h = Integer.parseInt(p[5]);
          g.left = Integer.parseInt(p[6]); g.up = Integer.parseInt(p[7]); g.step = Integer.parseInt(p[8]);
          glyphs.put(Integer.parseInt(p[1]), g);
        } else if (p[0].equals("k")) kern.put(Integer.parseInt(p[2]) << 16 | Integer.parseInt(p[1]), Integer.parseInt(p[3]));
      }
    }
    cap = glyphs.get('H').h;
  }

  private Glyph of(char c) { Glyph g = glyphs.get(c); return g != null ? g : glyphs.get('?'); }
  private int before(char a, char b) { Integer k = kern.get(b << 16 | a); return k == null ? 0 : k; }

  /** How wide a text is with capitals that high. */
  float width(String s, float high) {
    if (plain != null) return plain.measureText(s) * high / cap;
    float w = 0;
    for (int i = 0; i < s.length(); i++) w += of(s.charAt(i)).step + (i > 0 ? before(s.charAt(i - 1), s.charAt(i)) : 0);
    return w * high / cap;
  }

  /** Draws a text whose capitals stand on y; align 0 from x on, 1 round x, 2 up to x. */
  void draw(Canvas c, String s, float x, float y, float high, int align, Paint p) {
    float k = high / cap;
    if (align != 0) x -= width(s, high) * align / 2;
    if (plain != null) {
      plain.setAlpha(p.getAlpha()); plain.setColorFilter(p.getColorFilter());
      c.save(); c.translate(x, y); c.scale(k, k); c.drawText(s, 0, 0, plain); c.restore();
      return;
    }
    for (int i = 0; i < s.length(); i++) {
      Glyph g = of(s.charAt(i));
      if (i > 0) x += before(s.charAt(i - 1), s.charAt(i)) * k;
      if (g.w > 0 && g.h > 0) {
        from.set(g.x, g.y, g.x + g.w, g.y + g.h);
        to.set(x + g.left * k, y - g.up * k, x + (g.left + g.w) * k, y + (g.h - g.up) * k);
        c.drawBitmap(page, from, to, p);
      }
      x += g.step * k;
    }
  }

  /** Draws a text over as many lines as it needs, and says where the next line would stand. */
  float wrap(Canvas c, String s, float x, float y, float width, float high, float line, int align, Paint p) {
    for (String part : s.split("\n", -1)) {
      StringBuilder now = new StringBuilder();
      for (String word : part.split(" ")) {
        if (now.length() > 0 && width(now + " " + word, high) > width) { if (c != null) draw(c, now.toString(), x, y, high, align, p); y += line; now.setLength(0); }
        if (now.length() > 0) now.append(' ');
        now.append(word);
      }
      if (c != null) draw(c, now.toString(), x, y, high, align, p);  // (without a canvas: only how high it gets)
      y += line;
    }
    return y;
  }
}
