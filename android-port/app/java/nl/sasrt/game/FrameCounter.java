package nl.sasrt.game;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import java.io.IOException;
import java.util.function.IntSupplier;
import nl.sasrt.files.Art;
import nl.sasrt.menu.Letters;

/**
 * How many frames a second the game draws, in the game's own letters at the top of the picture. It is a view of its own
 * over the picture, only as large as the text, so the game itself has nothing to do for it.
 */
final class FrameCounter extends View {
  private static final int EVERY = 1000; // ms
  private static final String WIDEST = "888 FPS";
  /** How high its capitals are, as a part of the picture's height. */
  private static final float HIGH = .022f;

  private final IntSupplier frames;
  private final Runnable count = this::count;
  private final Letters letters;
  private final Paint white = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
  private final Paint dark = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
  private final boolean isTurned; // see Lying
  private final float high;
  private final float edge;
  private final int wide;
  private final int tall;

  private String text = "";
  private int framesBefore;
  private long timeBefore; // 0: nothing to compare with

  /** frames: how many the game has drawn since its start. */
  FrameCounter(Context context, IntSupplier frames, int pictureHeight, boolean isTurned) throws IOException {
    super(context);
    this.frames = frames;
    this.isTurned = isTurned;
    Art art = new Art(context);
    letters = art.hasMenu() ? new Letters(art.menu(), "bold") : new Letters(true);
    dark.setColorFilter(new PorterDuffColorFilter(Color.BLACK, PorterDuff.Mode.SRC_IN));
    high = pictureHeight * HIGH;
    edge = high / 9;
    wide = (int) Math.ceil(letters.width(WIDEST, high) + 4 * edge);
    tall = (int) Math.ceil(high * 1.6f);
  }

  /** In the middle of the picture's top edge. */
  FrameLayout.LayoutParams place() {
    return isTurned ? new FrameLayout.LayoutParams(tall, wide, Gravity.RIGHT | Gravity.CENTER_VERTICAL)
                    : new FrameLayout.LayoutParams(wide, tall, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
  }

  @Override
  protected void onWindowVisibilityChanged(int visibility) {
    super.onWindowVisibilityChanged(visibility);
    removeCallbacks(count);
    timeBefore = 0;
    if (visibility == VISIBLE) {
      count();
    }
  }

  private void count() {
    int now = frames.getAsInt();
    long time = System.nanoTime();
    if (timeBefore != 0) {
      text = Math.round((now - framesBefore) * 1e9 / (time - timeBefore)) + " FPS";
      invalidate();
    }
    framesBefore = now;
    timeBefore = time;
    postDelayed(count, EVERY);
  }

  @Override
  protected void onDraw(Canvas canvas) {
    if (isTurned) {
      canvas.translate(tall, 0);
      canvas.rotate(90);
    }
    for (int x = -1; x <= 1; x++) {
      for (int y = -1; y <= 1; y++) {
        draw(canvas, x * edge, y * edge, dark);
      }
    }
    draw(canvas, 0, 0, white);
  }

  private void draw(Canvas canvas, float x, float y, Paint paint) {
    letters.draw(canvas, text, wide / 2f + x, high * 1.3f + y, high, Letters.ROUND_X, paint);
  }
}
