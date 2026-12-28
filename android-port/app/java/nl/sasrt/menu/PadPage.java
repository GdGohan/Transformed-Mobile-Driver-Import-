package nl.sasrt.menu;

import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.RectF;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import java.util.Locale;
import nl.sasrt.common.PadState;
import nl.sasrt.settings.PadChoice;
import nl.sasrt.sound.Sound;

/** Which buttons of a controller do what: the player presses one on the controller itself. */
final class PadPage extends MenuPage {
  private static final float TOP = 122;
  private static final float BOTTOM = 624;
  private static final float ROW_HEIGHT = 48;
  private static final float ROW_STEP = 56;
  private static final int NONE = -1;

  private final RectF edged = new RectF();
  private PadState state = new PadState();
  private int device = NONE;
  private PadChoice choice; // null without a controller
  /** The action that waits for a button. */
  private int waiting = NONE;
  /** What was held when it began to wait: those don't count until they have been let go. */
  private boolean[] before;

  PadPage(MenuView menu) {
    super(menu);
  }

  void open() {
    waiting = NONE;
  }

  /** Whether there was something to stop. */
  boolean stopWaiting() {
    boolean wasWaiting = waiting != NONE;
    waiting = NONE;
    return wasWaiting;
  }

  // ---- the controller

  private static boolean isPad(InputDevice pad) {
    return pad != null && !pad.isVirtual() && pad.supportsSource(InputDevice.SOURCE_GAMEPAD);
  }

  /** The one that was used last, else the first that is there. */
  private void findPad() {
    if (isPad(InputDevice.getDevice(device))) {
      return;
    }
    device = NONE;
    choice = null;
    waiting = NONE;
    for (int number : InputDevice.getDeviceIds()) {
      if (isPad(InputDevice.getDevice(number))) {
        use(number);
        return;
      }
    }
  }

  private void use(int number) {
    if (number != device) {
      device = number;
      state = new PadState();
      choice = new PadChoice(menu.getContext(), InputDevice.getDevice(number));
      waiting = NONE;
    }
  }

  /** Whether it was meant for this page, and not for going through it. */
  boolean onKey(KeyEvent event) {
    if (!PadState.isButton(event) || !isPad(event.getDevice())) {
      return false;
    }
    use(event.getDeviceId());
    state.onKey(event);
    return take();
  }

  boolean onMotion(MotionEvent event) {
    if (!isPad(event.getDevice())) {
      return false;
    }
    use(event.getDeviceId());
    state.onMotion(event);
    return take();
  }

  private boolean take() {
    if (waiting == NONE) {
      return false;
    }
    int button = PadChoice.newlyPressed(before, state);
    boolean[] now = PadChoice.pressed(state);
    for (int i = 0; i < before.length; i++) {
      before[i] &= now[i];
    }
    if (button >= 0) {
      choice.choose(waiting, button);
      waiting = NONE;
      Sound.make(Sound.SELECT);
      menu.invalidate();
    }
    return true;
  }

  // ---- drawing

  @Override
  void draw(Canvas canvas) {
    findPad();
    painter.drawHeading(canvas, say("CONTROLLER"), say("Choose which button does what"));
    float middle = layout.left + 400;
    drawExplanation(canvas, layout.left, middle);
    painter.drawPanel(canvas, middle + 22, TOP, layout.right, BOTTOM, say("IN A RACE"));
    if (choice == null) {
      menu.scroll.end = 0;
      painter.setTextColour(MenuPainter.SOFT);
      painter.wrap(canvas, say("Connect a controller to choose its buttons."), (middle + 22 + layout.right) / 2, 360,
          layout.right - middle - 120, 19, 32, Letters.ROUND_X);
      postLook();
      return;
    }
    drawList(canvas, middle + 22);
  }

  /** One that is connected while this page is open shows up by itself. */
  private void postLook() {
    menu.postInvalidateDelayed(500);
  }

  private void drawExplanation(Canvas canvas, float left, float right) {
    painter.drawPanel(canvas, left, TOP, right, BOTTOM, choice == null ? say("CONTROLLER") : choice.name);
    painter.setTextColour(Color.WHITE);
    painter.wrap(canvas,
        say("Choose an action and press the button that you want for it. If that button already did something, the two trade places.\n\nEach controller keeps its own buttons. In the menus they stay as they are."),
        left + 28, 208, right - left - 56, 17, 28, Letters.FROM_X);
    if (choice != null) {
      button(canvas, left + 24, 548, right - 24, 606, say("RESET TO DEFAULT"), false,
          say("All buttons of this controller as the game has them"), () -> {
            choice.restore();
            menu.invalidate();
          });
    }
  }

  private void drawList(Canvas canvas, float panelLeft) {
    MenuScroll scroll = menu.scroll;
    RectF list = scroll.list;
    list.set(panelLeft + 4, 174, layout.right - 4, 620);
    scroll.end = Math.max(0, PadChoice.ACTIONS * ROW_STEP + 12 - list.height());
    scroll.moveTo(scroll.position);
    float left = panelLeft + 18;
    float right = layout.right - 40;
    float top = list.top + 10 - scroll.position;
    edged.setEmpty();
    canvas.save();
    canvas.clipRect(list);
    for (int i = 0; i < PadChoice.ACTIONS; i++) {
      drawRow(canvas, i, left, top, right, top + ROW_HEIGHT);
      top += ROW_STEP;
    }
    if (!edged.isEmpty()) {
      painter.drawEdge(canvas, edged);
    }
    canvas.restore();
    painter.parts.scrollBar(
        canvas, layout.right - 36, list.top + 2, (list.height() - 8) / 451, scroll.position / scroll.end);
  }

  private void drawRow(Canvas canvas, int action, float left, float top, float right, float bottom) {
    boolean isWaiting = waiting == action;
    MenuItem item = items.add(left, top, right, bottom, say("Then press the button on your controller"), () -> {
      waiting = isWaiting ? NONE : action;
      before = PadChoice.pressed(state);
      menu.invalidate();
    });
    item.isInList = true;
    if (bottom < menu.scroll.list.top || top > menu.scroll.list.bottom) {
      return;
    }
    float middle = left + (right - left) * .5f;
    float y = (top + bottom) / 2;
    painter.drawButton(canvas, item.area, isWaiting, items.isDown(item));
    if (isWaiting || items.isAimed(item)) {
      edged.set(item.area);
    }
    painter.drawFitted(canvas, painter.bold, PadChoice.actionName(action).toUpperCase(Locale.ROOT), left + 20, y + 5.5f,
        15.5f, middle - left - 56, Letters.FROM_X, Color.WHITE);
    if (choice.isChanged(action)) {
      painter.drawPicture(canvas, painter.pictures.star, middle - 20, y, 20, 255);
    }
    painter.parts.value(canvas, middle, top + 6, right - 12, bottom - 6);
    painter.drawFitted(canvas, painter.din, isWaiting ? say("Press a button") : choice.buttonName(action),
        (middle + right - 12) / 2, y + 6, 17, right - middle - 40, Letters.ROUND_X, Color.WHITE);
  }
}
