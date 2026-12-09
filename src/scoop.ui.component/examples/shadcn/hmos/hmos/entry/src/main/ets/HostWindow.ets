import bridge from 'libscoop_bridge.so';
import window from '@ohos.window';
import common from '@ohos.app.ability.common';
import { Configuration } from '@ohos.app.ability.Configuration';
import ConfigurationConstant from '@ohos.app.ability.ConfigurationConstant';
import { UIContext, KeyboardAvoidMode } from '@ohos.arkui.UIContext';
import accessibility from '@ohos.accessibility';
import i18n from '@ohos.i18n';
import inputMethod from '@ohos.inputMethod';
import { BusinessError } from '@ohos.base';

export class HostWindow {
  private native?: window.Window;
  private disposed: boolean = false;
  private focused: boolean = true;
  private reduced: boolean = false;
  private x: number = 0;
  private y: number = 0;
  private width: number = -1;
  private height: number = -1;
  private keyboardRect?: window.Rect;
  private ui: UIContext;

  constructor(ui: UIContext) { this.ui = ui; }

  async observe(): Promise<void> {
    this.ui.setKeyboardAvoidMode(KeyboardAvoidMode.NONE);
    this.reduced = accessibility.isAnimationReduceEnabledSync();
    accessibility.onAnimationReduceStateChange(this.reducedChanged);
    const context = this.ui.getHostContext();
    if (!context) { return; }
    const native = await window.getLastWindow(context);
    if (this.disposed) { return; }
    this.native = native;
    this.focused = native.isFocused();
    native.on('windowEvent', this.windowChanged);
    native.on('avoidAreaChange', this.avoidChanged);
    native.on('keyboardDidShow', this.keyboardShown);
    native.on('keyboardDidHide', this.keyboardHidden);
    native.on('keyboardHeightChange', this.keyboardHeightChanged);
    this.publish();
  }

  dispose(): void {
    if (this.disposed) { return; }
    this.disposed = true;
    accessibility.offAnimationReduceStateChange(this.reducedChanged);
    this.native?.off('windowEvent', this.windowChanged);
    this.native?.off('avoidAreaChange', this.avoidChanged);
    this.native?.off('keyboardDidShow', this.keyboardShown);
    this.native?.off('keyboardDidHide', this.keyboardHidden);
    this.native?.off('keyboardHeightChange', this.keyboardHeightChanged);
    this.native = undefined;
  }

  layout(area: Area): void {
    this.x = this.ui.vp2px(Number(area.globalPosition.x));
    this.y = this.ui.vp2px(Number(area.globalPosition.y));
    this.width = Math.round(this.ui.vp2px(Number(area.width)));
    this.height = Math.round(this.ui.vp2px(Number(area.height)));
    this.publish();
    this.publishKeyboard();
  }

  back(): boolean {
    if (this.disposed || !bridge.keyboardVisible()) { return false; }
    inputMethod.getController().hideTextInput().catch((error: BusinessError) => {
      console.error(`Could not hide the input method: ${error.message}`);
    });
    return true;
  }

  private reducedChanged = (value: boolean): void => {
    this.reduced = value;
    this.publish();
  };

  private windowChanged = (event: window.WindowEventType): void => {
    if (event === window.WindowEventType.WINDOW_ACTIVE) { this.focused = true; }
    if (event === window.WindowEventType.WINDOW_INACTIVE) { this.focused = false; }
    this.publish();
  };

  private avoidChanged = (): void => { this.publish(); };

  // Avoid-area rectangles use window coordinates; content uses screen pixels.
  private overlap(rect: window.Rect, origin: window.Rect): window.Rect {
    const left = Math.max(this.x, origin.left + rect.left);
    const top = Math.max(this.y, origin.top + rect.top);
    const right = Math.min(this.x + this.width, origin.left + rect.left + rect.width);
    const bottom = Math.min(this.y + this.height, origin.top + rect.top + rect.height);
    return { left: left, top: top, width: Math.max(0, right - left), height: Math.max(0, bottom - top) };
  }

  publish(): void {
    if (this.disposed) { return; }
    const context = this.ui.getHostContext() as common.UIAbilityContext;
    const config = AppStorage.get<Configuration>('scoopConfiguration') ?? context.config;
    const scale = this.ui.vp2px(1);
    const language = config.language ?? i18n.System.getSystemLanguage();
    let top = 0;
    let left = 0;
    let bottom = 0;
    let right = 0;
    if (this.native && this.width > 0 && this.height > 0) {
      const origin = this.native.getWindowProperties().windowRect;
      for (const type of [window.AvoidAreaType.TYPE_SYSTEM, window.AvoidAreaType.TYPE_CUTOUT,
        window.AvoidAreaType.TYPE_NAVIGATION_INDICATOR]) {
        const area = this.native.getWindowAvoidArea(type);
        const t = this.overlap(area.topRect, origin);
        const l = this.overlap(area.leftRect, origin);
        const b = this.overlap(area.bottomRect, origin);
        const r = this.overlap(area.rightRect, origin);
        if (t.width > 0 && t.height > 0 && t.top <= this.y) { top = Math.max(top, t.height); }
        if (l.width > 0 && l.height > 0 && l.left <= this.x) { left = Math.max(left, l.width); }
        if (b.width > 0 && b.height > 0 && b.top + b.height >= this.y + this.height) { bottom = Math.max(bottom, b.height); }
        if (r.width > 0 && r.height > 0 && r.left + r.width >= this.x + this.width) { right = Math.max(right, r.width); }
      }
    }
    bridge.update({
      scale: scale, textScale: config.fontSizeScale ?? 1, x: this.x, y: this.y,
      top: top / scale, left: left / scale, bottom: bottom / scale, right: right / scale,
      width: this.width, height: this.height, focused: this.focused,
      dark: config.colorMode === ConfigurationConstant.ColorMode.COLOR_MODE_DARK,
      reduced: this.reduced, rtl: i18n.isRTL(language), language: language
    });
  }

  private keyboardShown = (info: window.KeyboardInfo): void => {
    this.keyboardRect = info.endRect;
    this.publishKeyboard();
  };

  private keyboardHidden = (): void => {
    // This also fires when the keyboard becomes floating. Native IME owns visibility.
    this.keyboardRect = undefined;
    this.publishKeyboard();
  };

  private keyboardHeightChanged = (height: number): void => {
    this.keyboardRect = undefined;
    if (height > 0 && this.native) {
      const rect = this.native.getWindowAvoidArea(window.AvoidAreaType.TYPE_KEYBOARD).bottomRect;
      const origin = this.native.getWindowProperties().windowRect;
      if (rect.width > 0 && rect.height > 0) {
        this.keyboardRect = { left: origin.left + rect.left, top: origin.top + rect.top,
          width: rect.width, height: rect.height };
      }
    }
    this.publishKeyboard();
  };

  private publishKeyboard(): void {
    if (this.disposed) { return; }
    const rect = this.keyboardRect;
    if (!rect || this.width <= 0 || this.height <= 0) { bridge.keyboard(0, 0, 0, 0, 0); return; }
    const left = Math.max(this.x, rect.left);
    const top = Math.max(this.y, rect.top);
    const right = Math.min(this.x + this.width, rect.left + rect.width);
    const bottom = Math.min(this.y + this.height, rect.top + rect.height);
    if (right <= left || bottom <= top) { bridge.keyboard(2, 0, 0, 0, 0); return; }
    const scale = this.ui.vp2px(1);
    bridge.keyboard(3, (left - this.x) / scale, (top - this.y) / scale,
      (right - left) / scale, (bottom - top) / scale);
  }
}
