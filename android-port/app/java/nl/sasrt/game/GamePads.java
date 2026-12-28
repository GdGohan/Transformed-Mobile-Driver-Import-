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
import nl.sasrt.common.PadState;
import nl.sasrt.settings.PadChoice;

/**
 * The controllers, handed to the game as the four that Windows knows (XInput). One that goes away keeps its place, for
 * when it comes back.
 */
final class GamePads {
  private static final int MOST = 4;
  private static final int NONE = -1;
  /** Milliseconds; it is told to stop long before. */
  private static final int LONGEST_SHAKE = 10000;

  private static final class Pad {
    /** What stays the same when it is connected again. */
    String descriptor;
    /** Android's number of it at the moment, or NONE. */
    int device;
    final PadState state = new PadState();
  }

  private final List<Pad> pads = new ArrayList<>();
  private Context context;

  /** Tells the game which pads there are, from here on also when one comes or goes. */
  void watch(Context game) {
    context = game;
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
        pad.state.letGo();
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
        return take(pad, number, device, descriptor);
      }
    }
    for (Pad pad : pads) {
      if (pad.device == NONE) {
        return take(pad, number, device, descriptor);
      }
    }
    if (pads.size() == MOST) {
      return pads.get(0);
    }
    Pad pad = new Pad();
    pads.add(pad);
    return take(pad, number, device, descriptor);
  }

  /** From now on the pad with this number of Android's, with the buttons that the player chose for that one. */
  private Pad take(Pad pad, int number, InputDevice device, String descriptor) {
    pad.device = number;
    pad.descriptor = descriptor;
    if (device != null && context != null) {
      GameActivity.padButtons(pads.indexOf(pad), new PadChoice(context, device).forGame());
    }
    return pad;
  }

  private void send(Pad pad) {
    PadState state = pad.state;
    GameActivity.pad(pads.indexOf(pad), state.buttons(), state.leftTrigger(), state.rightTrigger(), state.leftX, state.leftY,
        state.rightX, state.rightY);
  }

  /** Whether this was a button of a pad. */
  boolean onKey(KeyEvent event) {
    if (!PadState.isButton(event)) {
      return false;
    }
    Pad pad = padOf(event.getDeviceId());
    pad.state.onKey(event);
    send(pad);
    return true;
  }

  void onMotion(MotionEvent event) {
    Pad pad = padOf(event.getDeviceId());
    pad.state.onMotion(event);
    send(pad);
  }
}
