package org.scooplang.window;

import android.animation.ValueAnimator;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.res.Configuration;
import android.graphics.PixelFormat;
import android.hardware.input.InputManager;
import android.util.Log;
import android.view.HapticFeedbackConstants;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.PointerIcon;
import android.view.SurfaceHolder;
import android.view.WindowInsets;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import java.nio.charset.StandardCharsets;

public final class ScoopView
    extends ScoopAccessibility implements SurfaceHolder.Callback {
  static { System.loadLibrary("scoop_bridge"); }

  private native int dispatch(int operation, int a, int b, int c, int d,
                              double x, double y, double z, double w,
                              Object payload);

  private boolean bound;
  private boolean closed;
  private boolean active;
  private int width, height;
  private final Overlays overlays = new Overlays(this);
  private TextConnection editor;

  public ScoopView(Context context) {
    super(context);
    setFocusable(true);
    setFocusableInTouchMode(true);
    getHolder().setFormat(PixelFormat.RGBA_8888);
    getHolder().addCallback(this);
  }

  @Override
  public boolean send(int op, int a, int b, int c, int d, double x, double y,
                      double z, double w, Object value) {
    if (closed || (!bound && op != 1))
      return false;
    int result = dispatch(op, a, b, c, d, x, y, z, w, value);
    if (result < 0)
      throw new IllegalStateException("Scoop scene failed at event " + op);
    return result != 0;
  }

  private boolean signal(int op) {
    return send(op, 0, 0, 0, 0, 0, 0, 0, 0, null);
  }

  private void bind() {
    if (closed || bound || width <= 0 || height <= 0 ||
        !getHolder().getSurface().isValid())
      return;
    if (!signal(1)) {
      postOnAnimation(this::bind);
      return;
    }
    bound = true;
    InputManager input = getContext().getSystemService(InputManager.class);
    if (input != null)
      input.registerInputDeviceListener(devices, null);
    accessibilityBound();
    requestFocus();
    refresh();
    surface();
    requestApplyInsets();
    Log.i("ScoopWindow", "Connected " + width + "x" + height);
  }

  private void surface() {
    send(2, width, height, 0, 0, 0, 0, 0, 0, getHolder().getSurface());
  }

  @Override
  public void surfaceCreated(SurfaceHolder holder) {
    // surfaceChanged follows with the actual backing size.
    requestFocus();
  }
  @Override
  public void surfaceChanged(SurfaceHolder holder, int format, int width,
                             int height) {
    this.width = width;
    this.height = height;
    if (bound)
      surface();
    else
      bind();
  }
  @Override
  public void surfaceDestroyed(SurfaceHolder holder) {
    width = height = 0;
    signal(3);
  }
  @Override
  public void onWindowFocusChanged(boolean focused) {
    super.onWindowFocusChanged(focused);
    refresh();
  }

  public void foreground(boolean value) {
    active = value;
    refresh();
  }

  public void refresh() {
    if (!bound)
      return;
    Configuration config = getResources().getConfiguration();
    boolean dark = (config.uiMode & Configuration.UI_MODE_NIGHT_MASK) ==
                   Configuration.UI_MODE_NIGHT_YES;
    signal(config.getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 14 : 13);
    send(12, active ? 1 : 0, hasWindowFocus() ? 1 : 0, dark ? 1 : 0,
         ValueAnimator.areAnimatorsEnabled() ? 0 : 1,
         getResources().getDisplayMetrics().density, config.fontScale, 0, 0,
         null);
  }

  public void memoryWarning() { signal(10); }

  public void close() {
    if (bound) {
      InputManager input = getContext().getSystemService(InputManager.class);
      if (input != null)
        input.unregisterInputDeviceListener(devices);
      accessibilityUnbound();
      signal(9);
      bound = false;
    }
    closed = true;
    getHolder().removeCallback(this);
    overlays.endDragPreview();
  }

  private final InputManager.InputDeviceListener devices =
      new InputManager.InputDeviceListener() {
        private void changed() {
          if (bound && !closed)
            signal(16);
        }
        @Override
        public void onInputDeviceAdded(int id) {
          changed();
        }
        @Override
        public void onInputDeviceRemoved(int id) {
          changed();
        }
        @Override
        public void onInputDeviceChanged(int id) {
          changed();
        }
      };

  // Queried only on demand or when a device observer is registered.
  public int inputDevices() {
    int mask = 0;
    for (int id : InputDevice.getDeviceIds()) {
      InputDevice device = InputDevice.getDevice(id);
      if (device == null || device.isVirtual())
        continue;
      if (device.supportsSource(InputDevice.SOURCE_KEYBOARD))
        mask |= 1;
      if (device.supportsSource(InputDevice.SOURCE_MOUSE))
        mask |= 2;
      if (device.supportsSource(InputDevice.SOURCE_TOUCHSCREEN))
        mask |= 4;
      if (device.supportsSource(InputDevice.SOURCE_TOUCHPAD))
        mask |= 8;
      if (device.supportsSource(InputDevice.SOURCE_STYLUS))
        mask |= 16;
    }
    return mask;
  }

  private int contactFrame;
  private void contact(MotionEvent event, int index, int phase) {
    int tool = event.getToolType(index);
    boolean pen = tool == MotionEvent.TOOL_TYPE_STYLUS ||
                  tool == MotionEvent.TOOL_TYPE_ERASER;
    send(4, phase, event.getPointerId(index),
         tool == MotionEvent.TOOL_TYPE_ERASER ? 2
         : pen                                ? 1
                                              : 0,
         event.getDeviceId(), event.getX(index), event.getY(index),
         event.getPressure(index), contactFrame, null);
  }

  @Override
  public boolean onTouchEvent(MotionEvent event) {
    if (!bound)
      return false;
    if (event.isFromSource(InputDevice.SOURCE_MOUSE)) {
      int action = event.getActionMasked();
      if (action == MotionEvent.ACTION_DOWN ||
          action == MotionEvent.ACTION_UP ||
          action == MotionEvent.ACTION_MOVE ||
          action == MotionEvent.ACTION_CANCEL) {
        int phase = action == MotionEvent.ACTION_DOWN     ? 3
                    : action == MotionEvent.ACTION_UP     ? 4
                    : action == MotionEvent.ACTION_CANCEL ? 7
                                                          : 2;
        if (action == MotionEvent.ACTION_DOWN)
          mouseButton =
              (event.getButtonState() & MotionEvent.BUTTON_SECONDARY) != 0  ? 1
              : (event.getButtonState() & MotionEvent.BUTTON_TERTIARY) != 0 ? 2
                                                                            : 0;
        return send(15, phase, mouseButton, 1, 0, event.getX(), event.getY(), 0,
                    0, null);
      }
    }
    ++contactFrame;
    switch (event.getActionMasked()) {
    case MotionEvent.ACTION_DOWN:
      requestFocus();
      getParent().requestDisallowInterceptTouchEvent(true);
      contact(event, event.getActionIndex(), 0);
      break;
    case MotionEvent.ACTION_POINTER_DOWN:
      contact(event, event.getActionIndex(), 0);
      break;
    case MotionEvent.ACTION_MOVE:
      for (int i = 0; i < event.getPointerCount(); i++)
        contact(event, i, 1);
      break;
    case MotionEvent.ACTION_POINTER_UP:
    case MotionEvent.ACTION_UP:
      contact(event, event.getActionIndex(), 2);
      break;
    case MotionEvent.ACTION_CANCEL:
      send(4, 3, 0, 0, 0, 0, 0, 0, 0, null);
      break;
    default:
      return super.onTouchEvent(event);
    }
    return true;
  }

  @Override
  public boolean dispatchKeyEvent(KeyEvent key) {
    int code = key.getKeyCode();
    if (!bound || key.isSystem() || key.getAction() == KeyEvent.ACTION_MULTIPLE)
      return super.dispatchKeyEvent(key);
    if (editor != null && editor.hardware(key))
      return true;
    int flags = (key.isCtrlPressed() ? 1 : 0) | (key.isShiftPressed() ? 2 : 0) |
                (key.isAltPressed() ? 4 : 0) | (key.isMetaPressed() ? 16 : 0) |
                (key.isCapsLockOn() ? 32 : 0) | (key.isNumLockOn() ? 64 : 0) |
                (key.isScrollLockOn() ? 128 : 0);
    int scalar = key.getUnicodeChar();
    String text = scalar >= 32 && Character.isValidCodePoint(scalar)
                      ? new String(Character.toChars(scalar))
                      : null;
    return send(5, code, key.getAction() == KeyEvent.ACTION_DOWN ? 1 : 0, flags,
                key.getRepeatCount(), 0, 0, 0, 0, text);
  }

  public void keyboardInsets(WindowInsets insets, int safeBottom) {
    int height = Math.max(0, insets.getInsets(WindowInsets.Type.ime()).bottom -
                                 safeBottom);
    if (bound)
      send(7, height > 0 ? 1 : 0, 0, 0, 0, 0, Math.max(0, getHeight() - height),
           getWidth(), height, null);
  }

  @Override
  public boolean onCheckIsTextEditor() {
    return editor != null;
  }
  @Override
  public InputConnection onCreateInputConnection(EditorInfo info) {
    if (editor == null)
      return null;
    editor.configure(info);
    return editor;
  }

  private InputMethodManager input() {
    return getContext().getSystemService(InputMethodManager.class);
  }

  // The following methods are called from the main-thread native scene.
  void startEditor(int connection) {
    editor = new TextConnection(this, connection);
    input().restartInput(this);
  }
  void closeEditor() {
    if (editor == null)
      return;
    editor.retire();
    editor = null;
    keyboard(false);
    input().restartInput(this);
  }
  void purpose(int value) {
    if (editor != null && editor.setPurpose(value))
      input().restartInput(this);
  }
  void keyboard(boolean show) {
    if (show)
      input().showSoftInput(this, InputMethodManager.SHOW_IMPLICIT);
    else
      input().hideSoftInputFromWindow(getWindowToken(), 0);
  }
  void publishText(byte[] text, int anchor, int cursor, int start, int end) {
    if (editor != null)
      editor.publish(text, anchor, cursor, start, end);
  }
  void caret(boolean visible, float x, float y, float w, float h) {
    if (visible && editor != null)
      editor.caret(x, y, w, h);
  }

  void haptic(int pattern) {
    performHapticFeedback(pattern == 1   ? HapticFeedbackConstants.CLOCK_TICK
                          : pattern == 2 ? HapticFeedbackConstants.LONG_PRESS
                                         : HapticFeedbackConstants.VIRTUAL_KEY);
  }

  void writeClipboard(byte[] bytes) {
    getContext()
        .getSystemService(ClipboardManager.class)
        .setPrimaryClip(ClipData.newPlainText(
            "Scoop", new String(bytes, StandardCharsets.UTF_8)));
  }
  byte[] readClipboard() {
    ClipData clip =
        getContext().getSystemService(ClipboardManager.class).getPrimaryClip();
    if (clip == null || clip.getItemCount() == 0)
      return null;
    CharSequence text = clip.getItemAt(0).getText();
    return text == null ? null
                        : text.toString().getBytes(StandardCharsets.UTF_8);
  }

  void prepareMenu(double x, double y, double w, double h, boolean system) {
    overlays.prepareMenu(x, y, w, h, system);
  }
  void addMenuItem(int role, byte[] label) {
    overlays.addMenuItem(role, label);
  }
  void presentMenu(int flags) { overlays.presentMenu(flags); }
  void updateMenu(int flags) { overlays.updateMenu(flags); }
  void dismissMenu() { overlays.dismissMenu(); }
  void startDragPreview(byte[] data, int w, int h, double width, double height,
                        double x, double y) {
    overlays.startDragPreview(data, w, h, width, height, x, y);
  }
  void dragPosition(double x, double y) { overlays.dragPosition(x, y); }
  void endDragPreview() { overlays.endDragPreview(); }

  private int mouseButton;
  private int cursor = PointerIcon.TYPE_DEFAULT;
  private boolean cursorShown = true;

  void cursorIcon(int index) {
    int[] types = {PointerIcon.TYPE_DEFAULT,
                   PointerIcon.TYPE_TEXT,
                   PointerIcon.TYPE_CROSSHAIR,
                   PointerIcon.TYPE_HAND,
                   PointerIcon.TYPE_GRAB,
                   PointerIcon.TYPE_GRABBING,
                   PointerIcon.TYPE_NO_DROP,
                   PointerIcon.TYPE_HORIZONTAL_DOUBLE_ARROW,
                   PointerIcon.TYPE_VERTICAL_DOUBLE_ARROW};
    cursor = types[index];
    cursorVisible(cursorShown);
  }

  void cursorVisible(boolean visible) {
    cursorShown = visible;
    setPointerIcon(PointerIcon.getSystemIcon(
        getContext(), visible ? cursor : PointerIcon.TYPE_NULL));
  }

  @Override
  public boolean onHoverEvent(MotionEvent event) {
    int action = event.getActionMasked();
    int tool = event.getToolType(0);
    if (tool == MotionEvent.TOOL_TYPE_STYLUS ||
        tool == MotionEvent.TOOL_TYPE_ERASER) {
      if (action == MotionEvent.ACTION_HOVER_EXIT)
        return true;
      return send(17, 0, 0, tool == MotionEvent.TOOL_TYPE_ERASER ? 2 : 1,
                  event.getDeviceId(), event.getX(), event.getY(), 0, 0, null);
    }
    int kind = action == MotionEvent.ACTION_HOVER_ENTER  ? 0
               : action == MotionEvent.ACTION_HOVER_EXIT ? 1
                                                         : 2;
    return send(15, kind, 0, 0, 0, event.getX(), event.getY(), 0, 0, null) ||
        super.onHoverEvent(event);
  }

  @Override
  public boolean onGenericMotionEvent(MotionEvent event) {
    if (event.getActionMasked() == MotionEvent.ACTION_SCROLL)
      return send(15, 5, 0, 0, 0, event.getX(), event.getY(),
                  event.getAxisValue(MotionEvent.AXIS_HSCROLL),
                  event.getAxisValue(MotionEvent.AXIS_VSCROLL), null);
    return super.onGenericMotionEvent(event);
  }
}
