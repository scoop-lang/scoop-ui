import bridge from 'libscoop_bridge.so';
import { KeyCode } from '@ohos.multimodalInput.keyCode';
import { HostWindow } from '../HostWindow';

@Entry
@Component
struct Index {
  @StorageProp('scoopConfigurationRevision') @Watch('configurationChanged') revision: number = 0;
  private host?: HostWindow;

  aboutToAppear(): void {
    this.host = new HostWindow(this.getUIContext());
    this.host.observe();
  }

  aboutToDisappear(): void {
    this.host?.dispose();
    this.host = undefined;
    bridge.unbind();
  }

  configurationChanged(): void {
    this.host?.publish();
  }

  onBackPress(): boolean {
    return this.host?.back() ?? false;
  }

  handleKey(event: KeyEvent): void {
    if (event.keyCode === KeyCode.KEYCODE_BACK) { return; }
    const flags = (event.getModifierKeyState?.(['Ctrl']) ? 1 : 0) |
      (event.getModifierKeyState?.(['Shift']) ? 2 : 0) |
      (event.getModifierKeyState?.(['Alt']) ? 4 : 0) | (event.metaKey ? 16 : 0) |
      (event.isCapsLockOn ? 32 : 0) | (event.isNumLockOn ? 64 : 0) |
      (event.isScrollLockOn ? 128 : 0);
    bridge.key(event.keyCode, event.type === KeyType.Down, event.unicode ?? 0, flags);
    event.stopPropagation();
  }

  build() {
    Column() {
      XComponent({ id: 'scoop-view', type: XComponentType.SURFACE, libraryname: 'scoop_bridge' })
        .id('scoop-surface').width('100%').height('100%')
        .focusable(true).focusOnTouch(true).defaultFocus(true)
        .onLoad(() => {
          this.host?.publish();
          bridge.connect(this.getUIContext());
          this.getUIContext().getFocusController().requestFocus('scoop-surface');
        })
        .onAreaChange((_, area) => { this.host?.layout(area); })
        .onDestroy(() => { bridge.unbind(); })
    }.width('100%').height('100%')
      .onKeyEvent((event: KeyEvent) => { this.handleKey(event); })
  }
}
