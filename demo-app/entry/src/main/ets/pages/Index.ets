import qtdemo from 'libqtdemo.so';

@Entry
@Component
struct Index {
  @State hue: number = 56;
  @State speed: number = 100;
  @State paused: boolean = false;

  build() {
    Stack({ alignContent: Alignment.Top }) {
      // libqtdemo.so (NAPI) receives the native OH_NativeXComponent through the module exports
      // when ArkUI loads it for this surface XComponent; libqohos.so then takes over the
      // OHNativeWindow and Qt renders the whole scene below with QPainter (Core + Gui).
      XComponent({ id: 'qt_surface', type: XComponentType.SURFACE, libraryname: 'qtdemo' })
        .width('100%')
        .height('100%')

      // ArkUI native control bar overlaid on the reserved top strip of the Qt scene.
      Column({ space: 6 }) {
        Row({ space: 8 }) {
          Button(this.paused ? 'Play' : 'Pause')
            .fontSize(13)
            .height(34)
            .layoutWeight(1)
            .backgroundColor('#2A3A6B')
            .onClick(() => {
              this.paused = !this.paused;
              qtdemo.setPaused(this.paused);
            })
          Button('Add ball')
            .fontSize(13)
            .height(34)
            .layoutWeight(1)
            .backgroundColor('#2A3A6B')
            .onClick(() => {
              qtdemo.addBall();
            })
          Button('Reset')
            .fontSize(13)
            .height(34)
            .layoutWeight(1)
            .backgroundColor('#2A3A6B')
            .onClick(() => {
              qtdemo.reset();
            })
        }
        .width('100%')

        Row({ space: 8 }) {
          Text('Hue')
            .fontSize(12)
            .fontColor('#9EB4DE')
            .width(46)
          Slider({ value: this.hue, min: 0, max: 100, step: 1, style: SliderStyle.OutSet })
            .layoutWeight(1)
            .blockColor('#FFFFFF')
            .selectedColor('#6FA8FF')
            .onChange((value: number, mode: SliderChangeMode) => {
              this.hue = value;
              qtdemo.setHue(value / 100.0);
            })
        }
        .width('100%')

        Row({ space: 8 }) {
          Text('Speed')
            .fontSize(12)
            .fontColor('#9EB4DE')
            .width(46)
          Slider({ value: this.speed, min: 25, max: 200, step: 5, style: SliderStyle.OutSet })
            .layoutWeight(1)
            .blockColor('#FFFFFF')
            .selectedColor('#6FA8FF')
            .onChange((value: number, mode: SliderChangeMode) => {
              this.speed = value;
              qtdemo.setSpeed(value / 100.0);
            })
        }
        .width('100%')
      }
      .width('94%')
      .padding({ left: 12, right: 12, top: 8, bottom: 8 })
      .margin({ top: 8 })
      .backgroundColor('#B3101630')
      .borderRadius(16)
      .border({ width: 1, color: '#2EFFFFFF' })
    }
    .width('100%')
    .height('100%')
    .backgroundColor('#0B1020')
  }
}
