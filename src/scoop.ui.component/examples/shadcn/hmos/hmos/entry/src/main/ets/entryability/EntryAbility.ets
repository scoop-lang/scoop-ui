import { UIAbility } from '@kit.AbilityKit';
import { window } from '@kit.ArkUI';
import { Configuration } from '@ohos.app.ability.Configuration';
import bridge from 'libscoop_bridge.so';

export default class EntryAbility extends UIAbility {
  onWindowStageCreate(stage: window.WindowStage): void {
    stage.loadContent('pages/Index');
  }

  onForeground(): void {
    bridge.activity(true);
  }

  onBackground(): void {
    bridge.activity(false);
  }

  onConfigurationUpdate(configuration: Configuration): void {
    AppStorage.setOrCreate<Configuration>('scoopConfiguration', configuration);
    AppStorage.setOrCreate('scoopConfigurationRevision',
      (AppStorage.get<number>('scoopConfigurationRevision') ?? 0) + 1);
  }

  onWindowStageDestroy(): void {
    bridge.close();
  }

  onDestroy(): void {
    bridge.close();
  }
}
