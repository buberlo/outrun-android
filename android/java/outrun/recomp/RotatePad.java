package outrun.recomp;

import android.os.Build;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

/** Route the Rotate's built-in digital controls through the steering ramp in android_touch.cpp. */
final class RotatePad {
    static boolean enabled() { return "RG Rotate".equalsIgnoreCase(Build.MODEL); }

    private static boolean builtIn(InputDevice device) {
        return enabled() && (device == null || device.isVirtual()
                || "retrogame_joypad".equals(device.getName())
                || (device.getVendorId() == 0x484b && device.getProductId() == 0x1101));
    }

    private static final int LT = 1 << 24, RT = 1 << 25;
    private static int keys, axes;
    private static boolean driving;

    static boolean key(KeyEvent event) {
        if (!builtIn(event.getDevice())) return false;
        int bit;
        switch (event.getKeyCode()) {
            case KeyEvent.KEYCODE_DPAD_UP: bit = TouchPad.UP; break;
            case KeyEvent.KEYCODE_DPAD_DOWN: bit = TouchPad.DOWN; break;
            case KeyEvent.KEYCODE_DPAD_LEFT: bit = TouchPad.LEFT; break;
            case KeyEvent.KEYCODE_DPAD_RIGHT: bit = TouchPad.RIGHT; break;
            case KeyEvent.KEYCODE_BUTTON_A: bit = TouchPad.A; break;
            case KeyEvent.KEYCODE_BUTTON_B: bit = TouchPad.B; break;
            case KeyEvent.KEYCODE_BUTTON_X: bit = 1 << 2; break;
            case KeyEvent.KEYCODE_BUTTON_Y: bit = TouchPad.Y; break;
            case KeyEvent.KEYCODE_BUTTON_SELECT: bit = 1 << 4; break;
            case KeyEvent.KEYCODE_BUTTON_START: bit = TouchPad.START; break;
            case KeyEvent.KEYCODE_BUTTON_L1: bit = 1 << 9; break;
            case KeyEvent.KEYCODE_BUTTON_R1: bit = 1 << 10; break;
            case KeyEvent.KEYCODE_BUTTON_L2: bit = LT; break;
            case KeyEvent.KEYCODE_BUTTON_R2: bit = RT; break;
            default: return false;
        }
        if (event.getAction() == KeyEvent.ACTION_DOWN && !event.isCanceled()) keys |= bit;
        else keys &= ~bit;
        send();
        return true;
    }

    static boolean motion(MotionEvent e) {
        if (!e.isFromSource(InputDevice.SOURCE_JOYSTICK) || !builtIn(e.getDevice())) return false;
        InputDevice device = e.getDevice();
        boolean hat = device == null || device.getMotionRange(MotionEvent.AXIS_HAT_X) != null;
        float x = e.getAxisValue(hat ? MotionEvent.AXIS_HAT_X : MotionEvent.AXIS_X);
        float y = e.getAxisValue(hat ? MotionEvent.AXIS_HAT_Y : MotionEvent.AXIS_Y);
        axes = (x > .4f ? TouchPad.RIGHT : x < -.4f ? TouchPad.LEFT : 0)
             | (y > .4f ? TouchPad.DOWN : y < -.4f ? TouchPad.UP : 0);
        if (Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS)) > .4f) axes |= RT;
        if (Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE)) > .4f) axes |= LT;
        if (e.getActionMasked() == MotionEvent.ACTION_CANCEL) axes = 0;
        send();
        return true;
    }

    static void driving(boolean race) {
        if (driving == race) return;
        driving = race;
        send();
    }

    static void clear() {
        if (!enabled()) return;
        keys = axes = 0;
        send();
    }

    private static void send() {
        int held = keys | axes;
        int steer = 0;
        if (driving) {
            steer = ((held & TouchPad.RIGHT) != 0 ? 1 : 0) - ((held & TouchPad.LEFT) != 0 ? 1 : 0);
            held &= ~(TouchPad.LEFT | TouchPad.RIGHT);
        }
        TouchPad.hold(held & ~(RT | LT), steer, (held & RT) != 0, (held & LT) != 0);
    }
}
