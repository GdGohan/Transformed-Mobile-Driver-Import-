package nl.sasrt.game;

import android.content.Context;
import android.hardware.input.InputManager;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import java.util.ArrayList;
import java.util.List;

/**
 * The controllers, handed to the game as the four that Windows knows (XInput). One that goes away keeps its place, for
 * when it comes back.
 */
final class GamePads {
  private static final int MOST = 4;
  private static final int NONE = -1;

  // The buttons, each by its bit.
  private static final int UP = 1;
  private static final int DOWN = 2;
  private static final int LEFT = 4;
  private static final int RIGHT = 8;
  /** The key of each bit; 0 where there is no button. */
  private static final int[] KEYS = {KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT,
      KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_BUTTON_SELECT,
      KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR, KeyEvent.KEYCODE_BUTTON_L1,
      KeyEvent.KEYCODE_BUTTON_R1, 0, 0, KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X,
      KeyEvent.KEYCODE_BUTTON_Y};

  private static final class Pad {
    /** What stays the same when it is connected again. */
    String descriptor;
    /** Android's number of it at the moment, or NONE. */
    int device;
    int buttons;
    /** The directions of a pad that tells them as a movement and not as keys. */
    int hat;
    float leftTrigger;
    float rightTrigger;
    float leftX;
    float leftY;
    float rightX;
    float rightY;

    void letGo() {
      buttons = 0;
      hat = 0;
      leftTrigger = 0;
      rightTrigger = 0;
      leftX = 0;
      leftY = 0;
      rightX = 0;
      rightY = 0;
    }
  }

  private final List<Pad> pads = new ArrayList<>();

  /** Tells the game which pads there are, from here on also when one comes or goes. */
  void watch(Context context) {
    InputManager manager = context.getSystemService(InputManager.class);
    manager.registerInputDeviceListener(new InputManager.InputDeviceListener() {
      @Override
      public void onInputDeviceAdded(int device) {
        added(device);
      }

      @Override
      public void onInputDeviceChanged(int device) {
      }

      @Override
      public void onInputDeviceRemoved(int device) {
        removed(device);
      }
    }, null);
    for (int device : manager.getInputDeviceIds()) {
      added(device);
    }
  }

  private void added(int number) {
    InputDevice device = InputDevice.getDevice(number);
    if (device != null && !device.isVirtual() && device.supportsSource(InputDevice.SOURCE_GAMEPAD)
        && device.supportsSource(InputDevice.SOURCE_JOYSTICK)) {
      send(padOf(number));
    }
  }

  private void removed(int device) {
    for (Pad pad : pads) {
      if (pad.device == device) {
        pad.device = NONE;
        pad.letGo();
        GameActivity.pad(pads.indexOf(pad), NONE, 0, 0, 0, 0, 0, 0);
      }
    }
  }

  /** Its place: the one it had, else a free one, else the first. */
  private Pad padOf(int number) {
    for (Pad pad : pads) {
      if (pad.device == number) {
        return pad;
      }
    }
    InputDevice device = InputDevice.getDevice(number);
    String descriptor = device == null ? "" : device.getDescriptor();
    for (Pad pad : pads) {
      if (pad.device == NONE && pad.descriptor.equals(descriptor)) { // the same one again
        pad.device = number;
        return pad;
      }
    }
    for (Pad pad : pads) {
      if (pad.device == NONE) {
        pad.device = number;
        pad.descriptor = descriptor;
        return pad;
      }
    }
    if (pads.size() == MOST) {
      return pads.get(0);
    }
    Pad pad = new Pad();
    pad.device = number;
    pad.descriptor = descriptor;
    pads.add(pad);
    return pad;
  }

  private void send(Pad pad) {
    GameActivity.pad(pads.indexOf(pad), pad.buttons | pad.hat, pad.leftTrigger, pad.rightTrigger, pad.leftX, pad.leftY,
        pad.rightX, pad.rightY);
  }

  /** Whether this was a button of a pad. */
  boolean onKey(KeyEvent event) {
    if ((event.getSource() & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD) {
      return false;
    }
    for (int bit = 0; bit < KEYS.length; bit++) {
      if (KEYS[bit] != 0 && KEYS[bit] == event.getKeyCode()) {
        Pad pad = padOf(event.getDeviceId());
        if (event.getAction() == KeyEvent.ACTION_DOWN) {
          pad.buttons |= 1 << bit;
        } else {
          pad.buttons &= ~(1 << bit);
        }
        send(pad);
        return true;
      }
    }
    return false;
  }

  /** The sticks, the triggers, and the directions of some pads. Up is more for the game, and less for Android. */
  void onMotion(MotionEvent event) {
    Pad pad = padOf(event.getDeviceId());
    pad.leftX = event.getAxisValue(MotionEvent.AXIS_X);
    pad.leftY = -event.getAxisValue(MotionEvent.AXIS_Y);
    pad.rightX = event.getAxisValue(MotionEvent.AXIS_Z);
    pad.rightY = -event.getAxisValue(MotionEvent.AXIS_RZ);
    pad.leftTrigger =
        Math.max(event.getAxisValue(MotionEvent.AXIS_LTRIGGER), event.getAxisValue(MotionEvent.AXIS_BRAKE));
    pad.rightTrigger =
        Math.max(event.getAxisValue(MotionEvent.AXIS_RTRIGGER), event.getAxisValue(MotionEvent.AXIS_GAS));
    float hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X);
    float hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y);
    pad.hat =
        (hatY < -0.5f ? UP : 0) | (hatY > 0.5f ? DOWN : 0) | (hatX < -0.5f ? LEFT : 0) | (hatX > 0.5f ? RIGHT : 0);
    send(pad);
  }
}
