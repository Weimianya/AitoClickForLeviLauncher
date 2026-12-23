package org.autoclick;

import android.app.Activity;
import android.graphics.PorterDuff;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ImageView;
import android.widget.TextView;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.HashMap;
import java.util.Map;

/**
 * Receives click requests from the native mod.
 *
 * Default path: synthetic gamepad right trigger (KEYCODE_BUTTON_R2) through
 * Activity.dispatchKeyEvent. It is an attack binding, does not use a pointer
 * ID, and therefore neither interrupts real touch input nor switches the game
 * into mouse-control mode.
 * Right-click uses the matching controller use/place binding: L2 in gamepad
 * mode, or the native mouse right button in optional mouse mode.
 *
 * Optional path (useMouseInput): LeviLauncher's Pojav native mouse left
 * button (no pointer move). This is known to trigger attacks on device, but
 * mouse input makes Minecraft hide its touch controls.
 *
 * The synthetic touch path from 1.7.0 has been removed completely: posting
 * pointer-id-0 touches while the user held the joystick made the camera jump.
 */
public final class AttackBridge {
    private static final String TAG = "autoclick";
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final int ATTACK_KEY = KeyEvent.KEYCODE_BUTTON_R2;
    private static final int USE_KEY = KeyEvent.KEYCODE_BUTTON_L2;

    private static boolean sPojavChecked;
    private static boolean sPojavReady;
    private static Method sPojavSendMouseButton;

    private static final boolean[] sDispatchLogged = new boolean[2];
    private static final boolean[] sGamepadDownLogged = new boolean[2];
    private static final boolean[] sGamepadUpLogged = new boolean[2];

    // Matches the near-transparent normal colour supplied by the native mod;
    // the beveled pixel-art face lives in the button's PNG icon.
    private static final int BUTTON_BG_NORMAL = 0x01000000;
    // Tint only the icon pixels in the ON state. Keeping the full-view
    // background transparent avoids the light halo leaking past the padded
    // texture (the "white border" seen in the launcher).
    private static final int BUTTON_ICON_TINT_ACTIVE = 0x662E8B55;
    private static final int BUTTON_TEXT_NORMAL = 0xFF2E2E2E;
    private static final int BUTTON_TEXT_ACTIVE = 0xFF006A3A;
    private static final String LEFT_BUTTON_ID = "autoclick.floating_button";
    private static final String RIGHT_BUTTON_ID = "autoclick.right_button";
    private static final String LEFT_BUTTON_LABEL = "自动\n攻击";
    private static final String RIGHT_BUTTON_LABEL = "自动\n使用";
    private static boolean sButtonLookupLogged;
    private static final Map<String, ButtonVisual> sVisuals = new HashMap<>();

    private AttackBridge() {
    }

    /** Called through JNI from the native click worker thread. */
    public static void postAttack(final Activity activity, final int holdMs,
                                  final boolean useMouseInput, final boolean secondary) {
        if (activity == null) {
            return;
        }
        MAIN.post(new Runnable() {
            @Override
            public void run() {
                dispatchAttack(activity, holdMs, useMouseInput, secondary);
            }
        });
    }

    private static void dispatchAttack(final Activity activity, final int holdMs,
                                       final boolean useMouseInput, final boolean secondary) {
        // Do not dispatch into a finishing Activity. Do NOT require
        // hasWindowFocus(): the launcher's overlay button/logcat window can
        // own window focus while Minecraft is running.
        if (activity.isFinishing() || activity.isDestroyed()) {
            return;
        }
        final int direction = secondary ? 1 : 0;
        final String mode = useMouseInput
                ? (secondary ? "mouse-right" : "mouse-left")
                : (secondary ? "gamepad-lt" : "gamepad-rt");
        if (!sDispatchLogged[direction]) {
            sDispatchLogged[direction] = true;
            Log.i(TAG, "click dispatch active: input=" + mode
                    + " hasWindowFocus=" + activity.hasWindowFocus());
        }

        final int safeHoldMs = Math.max(1, Math.min(holdMs, 100));

        // Optional mouse fallback, only when explicitly selected.
        if (useMouseInput && ensurePojavBridge() && sendPojavDown(secondary)) {
            MAIN.postDelayed(new Runnable() {
                @Override
                public void run() {
                    sendPojavUp(secondary);
                }
            }, safeHoldMs);
            return;
        }

        // Default gamepad path: R2 attack for left-click, L2 use/place for
        // right-click. No touch events and no pointer IDs.
        final int keyCode = secondary ? USE_KEY : ATTACK_KEY;
        final long downTime = SystemClock.uptimeMillis();
        sendGamepadKey(activity, downTime, downTime, KeyEvent.ACTION_DOWN, keyCode, mode);
        MAIN.postDelayed(new Runnable() {
            @Override
            public void run() {
                sendGamepadKey(activity, downTime, SystemClock.uptimeMillis(),
                        KeyEvent.ACTION_UP, keyCode, mode);
            }
        }, safeHoldMs);
    }

    private static void sendGamepadKey(Activity activity, long downTime, long eventTime,
                                       int action, int keyCode, String mode) {
        final KeyEvent event = new KeyEvent(
                downTime, eventTime, action, keyCode,
                0, 0, -1, 0, 0, InputDevice.SOURCE_GAMEPAD);
        try {
            final boolean handled = activity.dispatchKeyEvent(event);
            final int direction = keyCode == USE_KEY ? 1 : 0;
            if (action == KeyEvent.ACTION_DOWN && !sGamepadDownLogged[direction]) {
                sGamepadDownLogged[direction] = true;
                Log.i(TAG, mode + " down: handled=" + handled);
            } else if (action == KeyEvent.ACTION_UP && !sGamepadUpLogged[direction]) {
                sGamepadUpLogged[direction] = true;
                Log.i(TAG, mode + " up: handled=" + handled);
            }
        } catch (RuntimeException t) {
            Log.i(TAG, mode + " dispatch failed: " + t);
        }
    }

    private static boolean ensurePojavBridge() {
        if (sPojavChecked) {
            return sPojavReady;
        }
        sPojavChecked = true;
        try {
            Class<?> cls = Class.forName(
                    "org.levimc.launcher.core.mods.inbuilt.nativemod.PojavControlsMod");
            boolean enabled = false;
            try {
                Method setEnabled = cls.getMethod("setEnabled", boolean.class);
                Object result = setEnabled.invoke(null, Boolean.TRUE);
                enabled = Boolean.TRUE.equals(result);
            } catch (Throwable t) {
                Log.i(TAG, "PojavControlsMod.setEnabled unavailable: " + t);
            }
            if (!enabled) {
                try {
                    Method initialize = cls.getMethod("initialize");
                    enabled = Boolean.TRUE.equals(initialize.invoke(null));
                } catch (Throwable t) {
                    Log.i(TAG, "PojavControlsMod.initialize unavailable: " + t);
                }
            }
            if (!enabled) {
                Log.i(TAG, "Pojav native input bridge is not initialized");
                return false;
            }
            sPojavSendMouseButton = cls.getMethod(
                    "nativeSendMouseButton", int.class, boolean.class);
            sPojavReady = true;
            Log.i(TAG, "Pojav native input bridge is ready");
        } catch (Throwable t) {
            sPojavReady = false;
            Log.i(TAG, "Pojav native input bridge unavailable: " + t);
        }
        return sPojavReady;
    }

    private static boolean sendPojavDown(boolean secondary) {
        try {
            sPojavSendMouseButton.invoke(
                    null, Integer.valueOf(secondary ? MotionEvent.BUTTON_SECONDARY
                            : MotionEvent.BUTTON_PRIMARY), Boolean.TRUE);
            return true;
        } catch (Throwable t) {
            sPojavReady = false;
            Log.i(TAG, "Pojav native mouse click failed: " + t);
            return false;
        }
    }

    private static void sendPojavUp(boolean secondary) {
        if (!sPojavReady) {
            return;
        }
        try {
            sPojavSendMouseButton.invoke(
                    null, Integer.valueOf(secondary ? MotionEvent.BUTTON_SECONDARY
                            : MotionEvent.BUTTON_PRIMARY), Boolean.FALSE);
        } catch (Throwable t) {
            Log.i(TAG, "Pojav native mouse release failed: " + t);
        }
    }

    /**
     * Called by the native worker whenever the left- or right-click button
     * enters/leaves its continuous ON state. While running, keep a persistent
     * ON highlight (green text plus a tinted pixel-art face). The overlay view
     * itself belongs to LeviLauncher; all access is best-effort reflection and
     * failure never affects input.
     */
    public static void setButtonRunning(final String buttonId, final boolean running) {
        if (buttonId == null) {
            return;
        }
        MAIN.post(new Runnable() {
            @Override
            public void run() {
                applyButtonRunning(buttonId, running);
            }
        });
    }

    private static void applyButtonRunning(String buttonId, boolean running) {
        if (!running) {
            final ButtonVisual state = sVisuals.remove(buttonId);
            if (state != null) {
                applyButtonVisual(state, false);
            }
            return;
        }
        ButtonVisual state = sVisuals.get(buttonId);
        if (state == null) {
            final View view = findFloatingButtonView(buttonId);
            if (view == null) {
                if (!sButtonLookupLogged) {
                    sButtonLookupLogged = true;
                    Log.i(TAG, "button highlight unavailable: overlay view not found for "
                            + buttonId);
                }
                return;
            }
            final TextView label = findTextView(view);
            if (label != null) {
                applyTwoLineLabel(label, buttonId);
            }
            state = new ButtonVisual(view, label, findImageView(view));
            sVisuals.put(buttonId, state);
        }
        applyButtonVisual(state, true);
    }

    /**
     * Persistent ON highlight: no timer and no blinking. The launcher's full
     * view background is deliberately kept near-transparent (so its 5dp
     * padding cannot leak a bright square outside the beveled texture). We
     * only tint the icon pixels and recolor the live text layer.
     */
    private static void applyButtonVisual(ButtonVisual state, boolean active) {
        setButtonBackgroundColor(state.view, BUTTON_BG_NORMAL);
        setButtonTextColor(state.label, active ? BUTTON_TEXT_ACTIVE : BUTTON_TEXT_NORMAL);
        if (state.icon != null) {
            if (active) {
                state.icon.setColorFilter(
                        BUTTON_ICON_TINT_ACTIVE, PorterDuff.Mode.SRC_ATOP);
            } else {
                state.icon.clearColorFilter();
            }
        }
    }

    /**
     * Called after the native mod has registered its buttons. The launcher
     * creates external button views asynchronously, so retry briefly until
     * both labels can be turned into two lines. Module toggles call this again
     * after re-creating an overlay.
     */
    public static void prepareButtonLabels() {
        MAIN.post(new Runnable() {
            @Override
            public void run() {
                prepareButtonLabelsAttempt(0);
            }
        });
    }

    private static void prepareButtonLabelsAttempt(final int attempt) {
        final boolean leftPending = !styleButtonLabel(LEFT_BUTTON_ID);
        final boolean rightPending = !styleButtonLabel(RIGHT_BUTTON_ID);
        if ((leftPending || rightPending) && attempt < 40) {
            MAIN.postDelayed(new Runnable() {
                @Override
                public void run() {
                    prepareButtonLabelsAttempt(attempt + 1);
                }
            }, 150L);
        }
    }

    private static boolean styleButtonLabel(String buttonId) {
        final View view = findFloatingButtonView(buttonId);
        if (view == null) {
            return false;
        }
        final TextView label = findTextView(view);
        if (label == null) {
            return false;
        }
        applyTwoLineLabel(label, buttonId);
        final ButtonVisual state = sVisuals.get(buttonId);
        if (state != null) {
            applyButtonVisual(state, true);
        } else {
            setButtonBackgroundColor(view, BUTTON_BG_NORMAL);
            setButtonTextColor(label, BUTTON_TEXT_NORMAL);
            final ImageView icon = findImageView(view);
            if (icon != null) {
                icon.clearColorFilter();
            }
        }
        return true;
    }

    private static void applyTwoLineLabel(TextView label, String buttonId) {
        final String text = LEFT_BUTTON_ID.equals(buttonId)
                ? LEFT_BUTTON_LABEL : RIGHT_BUTTON_LABEL;
        if (!text.contentEquals(label.getText())) {
            label.setText(text);
        }
        label.setSingleLine(false);
        label.setMaxLines(2);
        label.setEllipsize(null);
        label.setGravity(Gravity.CENTER);
        label.setIncludeFontPadding(false);
        label.setLineSpacing(0f, 0.86f);
    }

    private static void setButtonTextColor(TextView label, int color) {
        if (label != null) {
            label.setTextColor(color);
        }
    }

    /**
     * The launcher replaces the button's GradientDrawable whenever its press
     * state changes (release after a tap installs a brand new drawable), so a
     * stored drawable reference quickly becomes detached. Always look up the
     * view's current background when applying a visual state. We only ever
     * set it back to the near-transparent normal colour.
     */
    private static void setButtonBackgroundColor(View view, int color) {
        final Drawable background = view.getBackground();
        if (background instanceof GradientDrawable) {
            ((GradientDrawable) background).setColor(color);
        }
    }

    private static final class ButtonVisual {
        final View view;
        final TextView label;
        final ImageView icon;

        ButtonVisual(View view, TextView label, ImageView icon) {
            this.view = view;
            this.label = label;
            this.icon = icon;
        }
    }

    private static ImageView findImageView(View view) {
        if (view instanceof ImageView) {
            return (ImageView) view;
        }
        if (view instanceof ViewGroup) {
            final ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) {
                final ImageView found = findImageView(group.getChildAt(i));
                if (found != null) {
                    return found;
                }
            }
        }
        return null;
    }

    private static TextView findTextView(View view) {
        if (view instanceof TextView) {
            return (TextView) view;
        }
        if (view instanceof ViewGroup) {
            final ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) {
                final TextView found = findTextView(group.getChildAt(i));
                if (found != null) {
                    return found;
                }
            }
        }
        return null;
    }

    private static View findFloatingButtonView(String buttonId) {
        try {
            Class<?> managerClass = Class.forName(
                    "org.levimc.launcher.core.mods.inbuilt.overlay.InbuiltOverlayManager");
            Object manager = managerClass.getMethod("getInstance").invoke(null);
            if (manager == null) {
                return null;
            }
            Field mapField = managerClass.getDeclaredField("externalButtonOverlayMap");
            mapField.setAccessible(true);
            Object mapObject = mapField.get(manager);
            if (!(mapObject instanceof Map)) {
                return null;
            }
            Object overlay = ((Map<?, ?>) mapObject).get(buttonId);
            if (overlay == null) {
                return null;
            }
            Field viewField = findField(overlay.getClass(), "overlayView");
            if (viewField == null) {
                return null;
            }
            Object view = viewField.get(overlay);
            return view instanceof View ? (View) view : null;
        } catch (Throwable t) {
            if (!sButtonLookupLogged) {
                sButtonLookupLogged = true;
                Log.i(TAG, "button pulse unavailable: " + t);
            }
            return null;
        }
    }

    private static Field findField(Class<?> type, String name) {
        while (type != null) {
            try {
                Field field = type.getDeclaredField(name);
                field.setAccessible(true);
                return field;
            } catch (NoSuchFieldException ignored) {
                type = type.getSuperclass();
            } catch (Throwable ignored) {
                return null;
            }
        }
        return null;
    }

}
