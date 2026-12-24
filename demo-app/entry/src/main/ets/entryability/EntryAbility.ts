import UIAbility from '@ohos.app.ability.UIAbility';
import window from '@ohos.window';
import qtdemo from 'libqtdemo.so';

export default class EntryAbility extends UIAbility {
  private pumpTimer: number = -1;

  onWindowStageCreate(windowStage: window.WindowStage): void {
    // Boot Qt (QGuiApplication/QApplication + QWindow/QWidget + libqohos.so QPA plugin) on the
    // ArkTS main thread before the page (and its XComponent) is created, so the QPA plugin has
    // already registered its XComponent callbacks when the surface arrives.
    try {
      const info = qtdemo.start(this.context.filesDir);
      console.info('QtDemo start: ' + info);
      this.pumpTimer = setInterval(() => {
        qtdemo.pump();
      }, 16);
    } catch (e) {
      console.error('QtDemo start failed: ' + JSON.stringify(e));
    }
    windowStage.loadContent('pages/Index', (err) => {
      if (err.code) {
        console.error('loadContent failed: ' + JSON.stringify(err));
      }
    });
  }

  onWindowStageDestroy(): void {
    if (this.pumpTimer >= 0) {
      clearInterval(this.pumpTimer);
      this.pumpTimer = -1;
    }
    try {
      qtdemo.stop();
    } catch (e) {
      console.error('QtDemo stop failed: ' + JSON.stringify(e));
    }
  }
}
