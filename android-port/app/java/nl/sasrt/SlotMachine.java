package nl.sasrt;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.graphics.Shader;
import java.io.File;
import java.io.IOException;
import java.util.Random;

/** The slot machine of the game's loading screen, to pass the time while the player's files are copied.
 * Its pictures, sounds, reels and places are the game's own; here it is free, and nothing is won with it. */
final class SlotMachine {
  /** What it covers, in the units of its pictures (from the corner of the frame's picture). */
  static final float LEFT = 31, TOP = -18, WIDE = 770, HIGH = 588;
  /** The pictures on the game's three reels, from top to bottom. */
  private static final int[][] REELS = {
    {8, 7, 6, 2, 7, 3, 6, 5, 4, 3, 2, 1, 8, 4, 3, 8, 7, 6, 5, 4},
    {1, 2, 3, 4, 5, 6, 2, 7, 8, 6, 4, 3, 1, 2, 3, 4, 8, 7, 6, 5},
    {5, 6, 7, 8, 8, 2, 6, 2, 3, 4, 5, 7, 8, 4, 2, 1, 1, 2, 3, 4}};
  private static final float COIN = .3f, PITCH = 120, SETTLE = .4f;
  /** How a reel comes to rest: the game's five steps of 6 frames, in pictures past its stop. */
  private static final float[] BOUNCE = {.067f, -.067f, .042f, -.017f, 0};
  private final Bitmap frame, title, bar, slit, coin;
  private final Bitmap[] fruit = new Bitmap[9];
  private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
  private final Shader shade = new LinearGradient(0, 100, 0, 450, new int[] {0xe0000000, 0x66000000, 0, 0, 0x66000000, 0xe0000000}, new float[] {0, .13f, .29f, .71f, .87f, 1}, Shader.TileMode.CLAMP);  // (the reels are round)
  private final RectF box = new RectF();
  private final Letters bold;
  private final Random random = new Random();
  private final float[] stop = new float[3], way = new float[3];  // when each reel stops, and how many pictures go by before
  private final int[] at = {17, 9, 6};                            // the picture each reel stops at
  private long began;
  private int told = 5;                                           // how far the sounds of this spin are
  private boolean won, closed;

  SlotMachine(File a, Letters letters) throws IOException {
    bold = letters;
    frame = MenuView.picture(a, "slot"); title = MenuView.picture(a, "slot_title"); bar = MenuView.picture(a, "slot_bar"); slit = MenuView.picture(a, "slot_slit"); coin = MenuView.picture(a, "coin");
    for (int i = 1; i < 9; i++) fruit[i] = MenuView.picture(a, "fruit" + i);
  }

  /** Throws a coin in, unless the reels still turn. */
  void spin() {
    if (told < 5 || closed) return;
    began = System.nanoTime(); told = 0;
    int same = random.nextInt(4) == 0 ? 1 + random.nextInt(8) : 0;
    int[] shows = new int[3];
    for (int i = 0; i < 3; i++) {
      int to; do to = random.nextInt(20); while (same != 0 && REELS[i][to] != same);
      way[i] = Math.floorMod(at[i] - to, 20); at[i] = to; shows[i] = REELS[i][to];
    }
    won = shows[0] == shows[1] && shows[1] == shows[2];
    stop[0] = 1.1f; stop[1] = 1.7f; stop[2] = shows[0] == shows[1] ? 3.4f : 2.4f;  // (the last one takes longer when it matters)
    for (int i = 0; i < 3; i++) while (way[i] < stop[i] * (i == 2 ? 9 : 12)) way[i] += 20;
    Sound.make(Sound.COIN);
  }
  /** Takes no more coins; whether it is still busy with the last one, or has only just shown what it brought. */
  boolean busy() { closed = true; return began != 0 && (System.nanoTime() - began) / 1e9f - COIN < stop[2] + SETTLE + 1.4f; }
  /** Stops the sound of the reels when the machine goes away. */
  void leave() { if (told > 0 && told < 4) Sound.make(Sound.REELS_OFF); told = 5; closed = false; }

  private void sounds(float t) {
    if (told == 0 && t >= 0) { Sound.make(Sound.REELS); told = 1; }
    while (told >= 1 && told <= 3 && t >= stop[told - 1]) { if (told == 3) Sound.make(Sound.REELS_OFF); Sound.make(Sound.REEL[told - 1]); told++; }
    if (told == 4 && t >= stop[2] + SETTLE) { Sound.make(won ? Sound.WIN : Sound.LOSE); told = 5; }
  }
  /** How many pictures a reel still has to go. */
  private float left(int i, float t) {
    if (t <= 0) return way[i];
    if (t < stop[i]) { float u = 1 - t / stop[i]; return i == 2 ? way[i] * (float) Math.pow(u, 1.7) : way[i] * u; }
    float s = (t - stop[i]) / .1f; int k = (int) s;
    if (k >= BOUNCE.length) return 0;
    float a = k == 0 ? 0 : BOUNCE[k - 1];
    return -(a + (BOUNCE[k] - a) * (s - k));
  }
  /** Draws it with its corner at 0,0 in its own units. */
  void draw(Canvas c) {
    float t = began == 0 ? 1e6f : (System.nanoTime() - began) / 1e9f - COIN;
    sounds(t);
    boolean over = told == 5 && began != 0, lit = over && won;
    c.save(); c.translate(-LEFT, -TOP);
    for (int i = 0; i < 3; i++) {
      float x = 61 + i * 200, mid = 280, p = at[i] + left(i, t); int k = (int) Math.floor(p);
      c.save(); c.clipRect(x - 3, 97, x + 183, 453);
      paint.setColor(Color.WHITE); c.drawRect(x - 3, 97, x + 183, 453, paint);
      for (int j = -2; j <= 2; j++) {
        float y = mid + (k + j - p) * PITCH, half = 70 * (lit && j == 0 ? 1.06f + .06f * (float) Math.sin(t * 9) : 1);
        box.set(x + 90 - half, y - half, x + 90 + half, y + half); c.drawBitmap(fruit[REELS[i][Math.floorMod(k + j, 20)]], null, box, paint);
      }
      paint.setShader(shade); c.drawRect(x - 3, 97, x + 183, 453, paint); paint.setShader(null); paint.setColor(Color.BLACK);
      c.restore();
    }
    c.drawBitmap(frame, 0, 0, paint); c.drawBitmap(title, 64, -32, paint);
    paint.setShader(new LinearGradient(0, 476, 0, 550, lit ? new int[] {0xffffc93c, 0xffb86a00} : new int[] {0xff1c93cc, 0xff1378b4, 0xff0b3f86}, null, Shader.TileMode.CLAMP));
    c.drawRect(82, 474, 609, 550, paint); paint.setShader(new LinearGradient(0, 476, 0, 500, 0x66ffffff, 0x1affffff, Shader.TileMode.CLAMP)); c.drawRect(82, 474, 609, 500, paint); paint.setShader(null); c.drawBitmap(bar, 64, 458, paint);
    words(c, Words.say("BONUS CHANCE"), 353, 33, 44, 500);
    boolean result = over && (t < stop[2] + SETTLE + 2.6f);
    words(c, result ? Words.say(won ? "WINNER!" : "NO WINNER THIS TIME!") : over || began == 0 ? Words.say("SPIN FOR FREE") : "", 351, 513, 30, 480);
    c.drawBitmap(slit, 658, 153, paint);
    if (told == 5 || t < 0) {   // the coin waits beside the slot, or goes into it
      float in = told == 5 ? 0 : Math.max(0, 1 + t / COIN), x = 691 - in * 92, big = 54.5f * (told == 5 ? 1 + .04f * (float) Math.sin(System.nanoTime() / 1e9 * 5 % (2 * Math.PI)) : 1);
      c.save(); if (told != 5) c.clipRect(709, 0, 900, 550);
      box.set(x + 54.5f - big, 261 - big, x + 54.5f + big, 261 + big); c.drawBitmap(coin, null, box, paint); c.restore();
    }
    c.restore();
  }
  private void words(Canvas c, String s, float x, float y, float high, float width) {
    float w = bold.width(s, high); if (w > width) high *= width / w;
    paint.setColorFilter(new PorterDuffColorFilter(0xff06123a, PorterDuff.Mode.MULTIPLY)); bold.draw(c, s, x + 2, y + high / 2 + 3, high, 1, paint);
    paint.setColorFilter(null); bold.draw(c, s, x, y + high / 2, high, 1, paint);
  }
}
