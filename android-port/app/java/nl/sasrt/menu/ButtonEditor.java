package nl.sasrt.menu;

import static nl.sasrt.common.Words.say;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;
import java.io.IOException;
import java.util.Locale;
import nl.sasrt.files.Art;
import nl.sasrt.settings.ButtonPlaces;

/**
 * Over a race of the game that stands still: the player drags the touch buttons to where they are to be, and makes them
 * larger or smaller. The buttons are the game's own, which moves them at once; this draws only a ring round each, and a
 * window for the size.
 */
public final class ButtonEditor extends View {
  /** The game's side. */
  public interface Game {
    /** Fills in left, top, right and bottom as parts of the picture; false when it does not show this button (yet). */
    boolean area(int button, float[] area);

    void edit(int button, float across, float down, float size);
  }

  private static final float WIDE = 600;
  private static final float TALL = 330;
  private static final float TITLE = 50;
  private static final float SIDE = 40;
  private static final float SLIDER_AT = 138;
  private static final float SLIDER_SCALE = 1.1f;
  private static final float KNOB = 32; // half of it
  private static final float LEAST_SIZE = .5f;
  private static final float MOST_SIZE = 2;
  private static final float SIZE_STEP = .05f;
  private static final float WHEEL_TOP = 184;
  private static final float LAST_TOP = 252;
  private static final float ROW = 54;
  private static final float ASPECT = 16 / 9f; // of the area in which the places are counted

  private static final int NONE = -1;

  /** What a finger is on. */
  private enum Held { NOTHING, BUTTON, SLIDER, WHEEL, RESET, DONE }

  private final MenuLayout layout = new MenuLayout();
  private final MenuPainter painter;
  private final ButtonPlaces places;
  private final Game game;
  private final Runnable done;
  private final Paint ring = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final float[] area = new float[4];
  private final RectF box = new RectF();

  private int chosen = NONE;
  private Held held = Held.NOTHING;
  private boolean isOnHeld; // the finger hasn't slid off it
  private float lastX;
  private float lastY;

  public ButtonEditor(Context context, ButtonPlaces places, Game game, Runnable done) throws IOException {
    super(context);
    this.places = places;
    this.game = game;
    this.done = done;
    painter = new MenuPainter(layout, new Art(context), false);
    ring.setStyle(Paint.Style.STROKE);
  }

  @Override
  protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
    layout.resize(width, height);
  }

  // ---- places, in the menus' units

  private float left() {
    return (layout.width - WIDE) / 2;
  }

  private float top() {
    return (MenuLayout.HEIGHT - TALL) / 2;
  }

  /** Fills in area, in units; false when the button isn't shown. */
  private boolean findArea(int button) {
    if (!game.area(button, area)) {
      return false;
    }
    float high = MenuLayout.HEIGHT + 2 * layout.above;
    area[0] *= layout.width;
    area[1] = area[1] * high - layout.above;
    area[2] *= layout.width;
    area[3] = area[3] * high - layout.above;
    return true;
  }

  /** Round the button whose place is in area. */
  private float radius() {
    return Math.max(area[2] - area[0], area[3] - area[1]) / 2;
  }

  private boolean isLoaded() {
    for (int i = 0; i < ButtonPlaces.BUTTONS; i++) {
      if (findArea(i)) {
        return true;
      }
    }
    return false;
  }

  // ---- drawing

  @Override
  protected void onDraw(Canvas canvas) {
    layout.applyTo(canvas);
    boolean isLoaded = isLoaded();
    if (isLoaded) {
      for (int i = 0; i < ButtonPlaces.BUTTONS; i++) {
        if (findArea(i)) {
          drawRing(canvas, i == chosen);
        }
      }
    }
    drawWindow(canvas, isLoaded);
    postInvalidateOnAnimation(); // (the game moves them a moment later)
  }

  private void drawRing(Canvas canvas, boolean isChosen) {
    float x = (area[0] + area[2]) / 2;
    float y = (area[1] + area[3]) / 2;
    ring.setColor(isChosen ? 0x5046d7ff : 0x30ffffff);
    ring.setStrokeWidth(isChosen ? 13 : 8);
    canvas.drawCircle(x, y, radius() + 5, ring);
    ring.setColor(isChosen ? 0xffb8f4ff : 0xb0ffffff);
    ring.setStrokeWidth(3);
    canvas.drawCircle(x, y, radius() + 5, ring);
  }

  private void drawWindow(Canvas canvas, boolean isLoaded) {
    float left = left();
    float top = top();
    float middle = layout.width / 2;
    painter.drawPanel(canvas, left, top, left + WIDE, top + (isLoaded ? TALL : 130),
        chosen == NONE ? say("TOUCH BUTTONS") : places.name(chosen).toUpperCase(Locale.ROOT));
    if (!isLoaded) {
      drawText(canvas, say("Loading the race"), top + 94);
      return;
    }
    if (chosen == NONE) {
      painter.setTextColour(Color.WHITE);
      painter.wrap(canvas, say("Drag a button to where you want it. Tap one to change its size."), middle, top + 106,
          WIDE - 2 * SIDE, 19, 30, Letters.ROUND_X);
    } else {
      drawText(canvas, say("Size"), top + 92);
      drawSlider(canvas);
    }
    if (hasWheelRow()) {
      drawButton(canvas, Held.WHEEL, say(places.wheelStays ? "STAYS IN ITS PLACE" : "COMES TO YOUR THUMB"));
    }
    drawButton(canvas, Held.RESET, say("RESET ALL"));
    drawButton(canvas, Held.DONE, say("DONE"));
  }

  private void drawText(Canvas canvas, String what, float y) {
    painter.drawFitted(canvas, painter.din, what, layout.width / 2, y, 19, WIDE - 2 * SIDE, Letters.ROUND_X, Color.WHITE);
  }

  private void drawSlider(Canvas canvas) {
    float left = left() + SIDE;
    float right = left() + WIDE - SIDE;
    float y = top() + SLIDER_AT;
    float part = (places.size[chosen] - LEAST_SIZE) / (MOST_SIZE - LEAST_SIZE);
    float knob = left + KNOB + (right - left - 2 * KNOB) * part;
    if (painter.parts != null) {
      painter.parts.slider(canvas, left, right, y, SLIDER_SCALE, (knob - left) / (right - left));
      painter.parts.knob(canvas, knob, y, SLIDER_SCALE);
    }
    painter.drawBold(canvas, Math.round(places.size[chosen] * 100) + "%", knob, y + 6, 15, Letters.ROUND_X);
  }

  /** Only the mobile version's wheel comes to the thumb. */
  private boolean hasWheelRow() {
    return chosen == ButtonPlaces.WHEEL && !places.isWindows;
  }

  private void place(Held button) {
    float left = left() + SIDE;
    float right = left() + WIDE - SIDE;
    if (button == Held.WHEEL) {
      box.set(left, top() + WHEEL_TOP, right, top() + WHEEL_TOP + ROW);
      return;
    }
    float half = (right - left - 16) / 2;
    float from = button == Held.RESET ? left : right - half;
    box.set(from, top() + LAST_TOP, from + half, top() + LAST_TOP + ROW);
  }

  private void drawButton(Canvas canvas, Held button, String label) {
    place(button);
    boolean isDown = held == button && isOnHeld;
    painter.drawButton(canvas, box, button == Held.DONE, isDown);
    painter.drawFitted(canvas, painter.bold, label, box.centerX(), box.centerY() + 6.5f, 17, box.width() - 28,
        Letters.ROUND_X, Color.WHITE);
  }

  // ---- a finger

  @Override
  public boolean onTouchEvent(MotionEvent event) {
    if (layout.unit == 0 || !isLoaded()) {
      return true;
    }
    float x = layout.x(event);
    float y = layout.y(event);
    switch (event.getActionMasked()) {
      case MotionEvent.ACTION_DOWN:
        held = at(x, y);
        isOnHeld = true;
        if (held == Held.SLIDER) {
          slideTo(x);
        }
        break;
      case MotionEvent.ACTION_MOVE:
        if (held == Held.BUTTON) {
          move(x - lastX, y - lastY);
        } else if (held == Held.SLIDER) {
          slideTo(x);
        } else if (held != Held.NOTHING) {
          place(held);
          isOnHeld = box.contains(x, y);
        }
        break;
      case MotionEvent.ACTION_UP:
        letGo();
        break;
      case MotionEvent.ACTION_CANCEL:
        held = Held.NOTHING;
        places.save();
        break;
      default:
        break;
    }
    lastX = x;
    lastY = y;
    return true;
  }

  private Held at(float x, float y) {
    box.set(left(), top(), left() + WIDE, top() + TALL);
    if (box.contains(x, y)) {
      for (Held button : new Held[] {Held.WHEEL, Held.RESET, Held.DONE}) {
        place(button);
        if (box.contains(x, y) && (button != Held.WHEEL || hasWheelRow())) {
          return button;
        }
      }
      if (chosen != NONE && Math.abs(y - top() - SLIDER_AT) < KNOB * SLIDER_SCALE) {
        return Held.SLIDER;
      }
      if (nearest(x, y) == NONE) { // (one can lie under the window)
        return Held.NOTHING;
      }
    }
    chosen = nearest(x, y);
    return chosen == NONE ? Held.NOTHING : Held.BUTTON;
  }

  /** The button that is touched. */
  private int nearest(float x, float y) {
    int nearest = NONE;
    double least = Double.MAX_VALUE;
    for (int i = 0; i < ButtonPlaces.BUTTONS; i++) {
      if (!findArea(i)) {
        continue;
      }
      double distance = Math.hypot(x - (area[0] + area[2]) / 2, y - (area[1] + area[3]) / 2);
      if (distance < radius() && distance < least) {
        least = distance;
        nearest = i;
      }
    }
    return nearest;
  }

  /** Not past the edge of the screen. */
  private void move(float byX, float byY) {
    if (!findArea(chosen)) {
      return;
    }
    float x = within(byX, -area[0], layout.width - area[2]);
    float y = within(byY, -layout.above - area[1], MenuLayout.HEIGHT + layout.above - area[3]);
    float high = Math.min(MenuLayout.HEIGHT + 2 * layout.above, layout.width / ASPECT); // of the 16:9 area
    places.across[chosen] += x / (high * ASPECT);
    places.down[chosen] += y / high;
    tell();
  }

  private static float within(float value, float least, float most) {
    return least > most ? 0 : Math.max(least, Math.min(most, value));
  }

  private void slideTo(float x) {
    float left = left() + SIDE + KNOB;
    float right = left() + WIDE - SIDE - KNOB;
    float size = LEAST_SIZE + (MOST_SIZE - LEAST_SIZE) * within((x - left) / (right - left), 0, 1);
    places.size[chosen] = Math.round(size / SIZE_STEP) * SIZE_STEP;
    tell();
  }

  private void tell() {
    game.edit(chosen, places.across[chosen], places.down[chosen], places.size[chosen]);
  }

  private void letGo() {
    Held button = held;
    held = Held.NOTHING;
    if (!isOnHeld) {
      return;
    }
    if (button == Held.WHEEL) {
      places.wheelStays = !places.wheelStays;
    } else if (button == Held.RESET) {
      places.restore();
      for (int i = 0; i < ButtonPlaces.BUTTONS; i++) {
        game.edit(i, 0, 0, 1);
      }
      chosen = NONE;
    }
    places.save();
    if (button == Held.DONE) {
      done.run();
    }
  }
}
