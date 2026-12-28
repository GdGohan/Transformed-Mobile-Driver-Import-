package nl.sasrt.menu;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.util.Log;
import android.view.MotionEvent;
import java.io.File;
import java.io.IOException;
import java.util.Locale;
import nl.sasrt.settings.ButtonPlaces;
import nl.sasrt.sound.Sound;

/**
 * The game's touch buttons as they are over a race, but over a picture: the player drags them to where they are to be,
 * and makes them larger or smaller.
 */
final class ButtonPage extends MenuPage {
  private static final float WIDE = 600;
  private static final float TALL = 330;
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
  private static final float LEAST_TOUCH = 40; // round a small button

  private static final int NONE = -1;

  /** What a finger is on. */
  private enum Held { NOTHING, BUTTON, SLIDER, WHEEL, RESET, DONE }

  private final Paint ring = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final RectF box = new RectF();
  private ButtonPlaces places;
  /** Null as long as they are being made, which takes a moment the first time. */
  private Bitmap[] pictures;
  private boolean picturesAreForWindows;

  private int chosen = NONE;
  private Held held = Held.NOTHING;
  private boolean isOnHeld; // the finger hasn't slid off it
  private float lastX;
  private float lastY;

  ButtonPage(MenuView menu) {
    super(menu);
    ring.setStyle(Paint.Style.STROKE);
  }

  /** For the touch controls that are chosen now. */
  void open() {
    places = options.buttonPlaces();
    chosen = NONE;
    held = Held.NOTHING;
    if (pictures != null && picturesAreForWindows == places.isWindows) {
      return;
    }
    pictures = null;
    picturesAreForWindows = places.isWindows;
    int count = places.count();
    new Thread(() -> {
      Bitmap[] loaded = loadPictures(count);
      menu.post(() -> {
        pictures = loaded;
        menu.invalidate();
      });
    }).start();
  }

  /** One that can't be made is left out: its ring is drawn all the same. */
  private Bitmap[] loadPictures(int count) {
    Bitmap[] loaded = new Bitmap[count];
    try {
      File folder = menu.files.touchButtons(picturesAreForWindows);
      for (int i = 0; folder != null && i < count; i++) {
        loaded[i] = Pictures.load(folder, ButtonPlaces.picture(i));
      }
    } catch (IOException e) {
      Log.w("sasrt", "the buttons' pictures: " + e);
    }
    return loaded;
  }

  // ---- places

  private float height() {
    return MenuLayout.HEIGHT + 2 * layout.above;
  }

  private float x(int button) {
    return places.x(button, layout.width, height());
  }

  private float y(int button) {
    return places.y(button, layout.width, height()) - layout.above;
  }

  private float radius(int button) {
    return places.radius(button, layout.width, height());
  }

  private float left() {
    return (layout.width - WIDE) / 2;
  }

  private float top() {
    return (MenuLayout.HEIGHT - TALL) / 2;
  }

  // ---- drawing

  @Override
  void draw(Canvas canvas) {
    painter.drawClearBackground(canvas);
    if (pictures == null) {
      return; // (a moment)
    }
    drawWindow(canvas);
    for (int i = 0; i < pictures.length; i++) {
      if (pictures[i] != null) {
        painter.drawPicture(
            canvas, pictures[i], x(i), y(i), places.pictureSize(i, layout.width, height()), 255);
      }
      if (i == chosen || pictures[i] == null) {
        drawRing(canvas, i);
      }
    }
  }

  private void drawRing(Canvas canvas, int button) {
    float radius = radius(button) + 5;
    ring.setColor(0x5046d7ff);
    ring.setStrokeWidth(13);
    canvas.drawCircle(x(button), y(button), radius, ring);
    ring.setColor(0xffb8f4ff);
    ring.setStrokeWidth(3);
    canvas.drawCircle(x(button), y(button), radius, ring);
  }

  private void drawWindow(Canvas canvas) {
    float left = left();
    float top = top();
    painter.drawPanel(canvas, left, top, left + WIDE, top + TALL,
        chosen == NONE ? say("TOUCH BUTTONS") : places.name(chosen).toUpperCase(Locale.ROOT));
    if (chosen == NONE) {
      painter.setTextColour(Color.WHITE);
      painter.wrap(canvas, say("Drag a button to where you want it. Tap one to change its size."), layout.width / 2,
          top + 106, WIDE - 2 * SIDE, 19, 30, Letters.ROUND_X);
    } else {
      painter.drawFitted(canvas, painter.din, say("Size"), layout.width / 2, top + 92, 19, WIDE - 2 * SIDE,
          Letters.ROUND_X, Color.WHITE);
      drawSlider(canvas);
    }
    if (hasWheelRow()) {
      drawButton(canvas, Held.WHEEL, say(places.wheelStays ? "STAYS IN ITS PLACE" : "COMES TO YOUR THUMB"));
    }
    drawButton(canvas, Held.RESET, say("RESET ALL"));
    drawButton(canvas, Held.DONE, say("DONE"));
  }

  private void drawSlider(Canvas canvas) {
    float left = left() + SIDE;
    float right = left() + WIDE - SIDE;
    float y = top() + SLIDER_AT;
    float part = (places.size[chosen] - LEAST_SIZE) / (MOST_SIZE - LEAST_SIZE);
    float knob = left + KNOB + (right - left - 2 * KNOB) * part;
    painter.parts.slider(canvas, left, right, y, SLIDER_SCALE, (knob - left) / (right - left));
    painter.parts.knob(canvas, knob, y, SLIDER_SCALE);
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
    painter.drawButton(canvas, box, button == Held.DONE, held == button && isOnHeld);
    painter.drawFitted(canvas, painter.bold, label, box.centerX(), box.centerY() + 6.5f, 17, box.width() - 28,
        Letters.ROUND_X, Color.WHITE);
  }

  // ---- a finger

  void onTouch(MotionEvent event) {
    if (pictures == null) {
      return;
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
  }

  /** The buttons lie over the window, so one of them comes first. */
  private Held at(float x, float y) {
    int touched = nearest(x, y);
    if (touched != NONE) {
      chosen = touched;
      return Held.BUTTON;
    }
    box.set(left(), top(), left() + WIDE, top() + TALL);
    if (!box.contains(x, y)) {
      chosen = NONE;
      return Held.NOTHING;
    }
    for (Held button : new Held[] {Held.WHEEL, Held.RESET, Held.DONE}) {
      place(button);
      if (box.contains(x, y) && (button != Held.WHEEL || hasWheelRow())) {
        return button;
      }
    }
    boolean isAtSlider = chosen != NONE && Math.abs(y - top() - SLIDER_AT) < KNOB * SLIDER_SCALE;
    return isAtSlider ? Held.SLIDER : Held.NOTHING;
  }

  private int nearest(float x, float y) {
    int nearest = NONE;
    double least = Double.MAX_VALUE;
    for (int i = 0; i < places.count(); i++) {
      double distance = Math.hypot(x - x(i), y - y(i));
      if (distance < Math.max(radius(i), LEAST_TOUCH) && distance < least) {
        least = distance;
        nearest = i;
      }
    }
    return nearest;
  }

  /** Not past the edge of the screen; one that reaches over it by itself can only go inwards. */
  private void move(float byX, float byY) {
    float radius = radius(chosen);
    places.move(chosen, within(byX, radius - x(chosen), layout.width - radius - x(chosen)),
        within(byY, radius - layout.above - y(chosen), height() - layout.above - radius - y(chosen)), layout.width,
        height());
  }

  private static float within(float value, float least, float most) {
    return Math.max(Math.min(least, 0), Math.min(Math.max(most, 0), value));
  }

  private void slideTo(float x) {
    float left = left() + SIDE + KNOB;
    float right = left() + WIDE - SIDE - KNOB;
    float part = Math.max(0, Math.min(1, (x - left) / (right - left)));
    places.size[chosen] = Math.round((LEAST_SIZE + (MOST_SIZE - LEAST_SIZE) * part) / SIZE_STEP) * SIZE_STEP;
  }

  private void letGo() {
    Held button = held;
    held = Held.NOTHING;
    if (button == Held.NOTHING || !isOnHeld) {
      return;
    }
    if (button == Held.WHEEL) {
      places.wheelStays = !places.wheelStays;
    } else if (button == Held.RESET) {
      places.restore();
      chosen = NONE;
    }
    places.save();
    if (button == Held.DONE) {
      menu.goBack();
    } else if (button != Held.BUTTON && button != Held.SLIDER) {
      Sound.make(Sound.SELECT);
    }
  }
}
