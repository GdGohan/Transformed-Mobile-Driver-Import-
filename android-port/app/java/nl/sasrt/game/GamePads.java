package nl.sasrt.game;

import android.content.Context;
import android.hardware.input.InputManager;
import android.os.Build;
import android.os.CombinedVibration;
import android.os.Handler;
import android.os.Looper;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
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
  /** Milliseconds; it is told to stop long before. */
  private static final int LONGEST_SHAKE = 10000;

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

  private static final int[] OWN_TRIGGERS = {MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_BRAKE,
      MotionEvent.AXIS_GAS};
  private static final int[] Z_AND_RZ = {MotionEvent.AXIS_Z, MotionEvent.AXIS_RZ};
  private static final int[] RX_AND_RY = {MotionEvent.AXIS_RX, MotionEvent.AXIS_RY};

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
    /** The triggers of a pad that has them as buttons. */
    boolean isLeftDown;
    boolean isRightDown;
    /** Whether the triggers tell how far they are pressed: then their buttons don't count. */
    boolean hasDepth;
    /** Which axes are the triggers', for a pad that Android has no layout of; null while that isn't known. */
    int[] triggers;
    float leftX;
    float leftY;
    float rightX;
    float rightY;

    void letGo() {
      buttons = 0;
      hat = 0;
      leftTrigger = 0;
      rightTrigger = 0;
      isLeftDown = false;
      isRightDown = false;
      hasDepth = false;
      triggers = null;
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
    Handler here = new Handler(Looper.getMainLooper());
    Thread shaker = new Thread(() -> {
      while (true) {
        int shake = GameActivity.nextShake();
        here.post(() -> shake(shake >> 16, shake >> 8 & 0xff, shake & 0xff));
      }
    }, "shaker");
    shaker.setDaemon(true);
    shaker.start();
  }

  /** heavy, light: how strong its motors go from now on, 0 to 255. */
  private void shake(int slot, int heavy, int light) {
    InputDevice device = slot < pads.size() ? InputDevice.getDevice(pads.get(slot).device) : null;
    if (device == null) {
      return;
    }
    if (Build.VERSION.SDK_INT >= 31) {
      VibratorManager motors = device.getVibratorManager();
      int[] ids = motors.getVibratorIds(); // the heavy one first
      if (ids.length >= 2) {
        if (heavy == 0 && light == 0) {
          motors.cancel();
          return;
        }
        CombinedVibration.ParallelCombination both = CombinedVibration.startParallel();
        if (heavy > 0) {
          both.addVibrator(ids[0], VibrationEffect.createOneShot(LONGEST_SHAKE, heavy));
        }
        if (light > 0) {
          both.addVibrator(ids[1], VibrationEffect.createOneShot(LONGEST_SHAKE, light));
        }
        motors.vibrate(both.combine());
        return;
      }
    }
    Vibrator motor = device.getVibrator();
    int strength = Math.max(heavy, light);
    if (strength == 0) {
      motor.cancel();
    } else if (motor.hasVibrator()) {
      motor.vibrate(VibrationEffect.createOneShot(LONGEST_SHAKE, strength));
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
    pad.hasDepth |= pad.leftTrigger > 0 || pad.rightTrigger > 0;
    float left = !pad.hasDepth && pad.isLeftDown ? 1 : pad.leftTrigger;
    float right = !pad.hasDepth && pad.isRightDown ? 1 : pad.rightTrigger;
    GameActivity.pad(
        pads.indexOf(pad), pad.buttons | pad.hat, left, right, pad.leftX, pad.leftY, pad.rightX, pad.rightY);
  }

  /** Whether this was a button of a pad. */
  boolean onKey(KeyEvent event) {
    if ((event.getSource() & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD) {
      return false;
    }
    int code = event.getKeyCode();
    if (code == KeyEvent.KEYCODE_BUTTON_L2 || code == KeyEvent.KEYCODE_BUTTON_R2) {
      Pad pad = padOf(event.getDeviceId());
      boolean isDown = event.getAction() == KeyEvent.ACTION_DOWN;
      if (code == KeyEvent.KEYCODE_BUTTON_L2) {
        pad.isLeftDown = isDown;
      } else {
        pad.isRightDown = isDown;
      }
      send(pad);
      return true;
    }
    for (int bit = 0; bit < KEYS.length; bit++) {
      if (KEYS[bit] != 0 && KEYS[bit] == code) {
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

  /**
   * The axes of the triggers when Android calls them as it does a stick's, as it does for a pad that it has no layout
   * of; null when they have their own, or when it can't be told yet. One pad has the right stick on Z and RZ and the
   * triggers on RX and RY, another the other way around. The first that is heard of a trigger is that it is hardly
   * pressed, which is -1; of a stick that it is about in the middle.
   */
  private static int[] hiddenTriggers(Pad pad, MotionEvent event) {
    if (pad.triggers != null) {
      return pad.triggers;
    }
    InputDevice device = event.getDevice();
    if (device == null || hasAny(device, OWN_TRIGGERS) || !hasAll(device, Z_AND_RZ) || !hasAll(device, RX_AND_RY)) {
      return null;
    }
    float z = firstOf(event, Z_AND_RZ);
    float rx = firstOf(event, RX_AND_RY);
    if (z < -0.5f || rx != 0 && rx >= -0.5f) {
      pad.triggers = Z_AND_RZ;
    } else if (rx < -0.5f || z != 0) {
      pad.triggers = RX_AND_RY;
    }
    return pad.triggers;
  }

  private static boolean hasAny(InputDevice device, int[] axes) {
    for (int axis : axes) {
      if (device.getMotionRange(axis) != null) {
        return true;
      }
    }
    return false;
  }

  private static boolean hasAll(InputDevice device, int[] axes) {
    for (int axis : axes) {
      if (device.getMotionRange(axis) == null) {
        return false;
      }
    }
    return true;
  }

  /** The lowest that the event starts with on two axes; 0 when nothing was heard of them yet. */
  private static float firstOf(MotionEvent event, int[] axes) {
    boolean hasPast = event.getHistorySize() > 0;
    float first = hasPast ? event.getHistoricalAxisValue(axes[0], 0) : event.getAxisValue(axes[0]);
    float second = hasPast ? event.getHistoricalAxisValue(axes[1], 0) : event.getAxisValue(axes[1]);
    return first == 0 ? second : second == 0 ? first : Math.min(first, second);
  }

  /** How far a trigger is pressed whose axis goes from -1 to 1; exactly 0 is that nothing was heard of it yet. */
  private static float depth(float value) {
    return value == 0 ? 0 : (value + 1) / 2;
  }

  /** The sticks, the triggers, and the directions of some pads. Up is more for the game, and less for Android. */
  void onMotion(MotionEvent event) {
    Pad pad = padOf(event.getDeviceId());
    pad.leftX = event.getAxisValue(MotionEvent.AXIS_X);
    pad.leftY = -event.getAxisValue(MotionEvent.AXIS_Y);
    int[] triggers = hiddenTriggers(pad, event);
    int[] stick = triggers == Z_AND_RZ ? RX_AND_RY : Z_AND_RZ;
    pad.rightX = event.getAxisValue(stick[0]);
    pad.rightY = -event.getAxisValue(stick[1]);
    if (triggers == null) {
      pad.leftTrigger =
          Math.max(event.getAxisValue(MotionEvent.AXIS_LTRIGGER), event.getAxisValue(MotionEvent.AXIS_BRAKE));
      pad.rightTrigger =
          Math.max(event.getAxisValue(MotionEvent.AXIS_RTRIGGER), event.getAxisValue(MotionEvent.AXIS_GAS));
    } else {
      pad.leftTrigger = depth(event.getAxisValue(triggers[0]));
      pad.rightTrigger = depth(event.getAxisValue(triggers[1]));
    }
    float hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X);
    float hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y);
    pad.hat =
        (hatY < -0.5f ? UP : 0) | (hatY > 0.5f ? DOWN : 0) | (hatX < -0.5f ? LEFT : 0) | (hatX > 0.5f ? RIGHT : 0);
    send(pad);
  }
}
