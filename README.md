# Life Game for M5Stack CoreMatrix

![Life Game for CoreMatrix](docs/cover.png)

M5Stack CoreMatrix（SKU C158 / ESP32-C61）の 16x16 白色 LED マトリクスで動く、コンウェイのライフゲームです。
ボタンで操作でき、本体を振るとセルが生まれます。

**ESP-IDF だけで作っており、Arduino・M5Unified・M5GFX などの外部ライブラリは使っていません。**
LED ドライバ・IMU・電源 IC・IO エキスパンダのドライバも、すべてこのリポジトリの中に入っています。

> **English summary**: Conway's Game of Life for the M5Stack CoreMatrix (ESP32-C61, 16x16 white LED matrix), written in plain ESP-IDF v5.5 with no Arduino or M5Unified. Button A switches patterns, B pauses, C steps one generation (hold to fast-forward), and shaking the device spawns new cells in the direction you shook. A prebuilt binary is on the Releases page; flash it at offset `0x0`.

## 操作方法

| 操作 | 動き |
| --- | --- |
| A ボタン | 初期パターンを次のものに切り替えます（最後はランダム配置で、そのあと最初に戻ります） |
| B ボタン | 一時停止 / 再開を切り替えます。一時停止中は LED が暗くなります |
| C ボタン | すぐに次の世代へ進めます。一時停止中に押すと 1 世代ずつのコマ送りになります |
| C ボタンを長押し | 0.4 秒押し続けると早送りになり、離すまで最高速度（約 10ms ごと）で世代を進めます |
| 本体を上下・左右に振る | 生きているセルから、振った方向に新しいセルが生まれます |

## ゲームのルール

- **基本ルール**：コンウェイの標準ルール（B3/S23）です。
  - 死んでいるセルは、まわり 8 マスにちょうど 3 個生きたセルがあると誕生します。
  - 生きているセルは、まわりに 2 個か 3 個生きたセルがあると生き残ります。
  - それ以外の場合は死にます（過疎・過密）。
- **盤面の端**：**トーラス**（上下・左右の端がつながった世界）として扱います。16x16 はとても狭いので、端で消えるとすぐ全滅しがちだからです。グライダーなどの「宇宙船」がずっと飛び回り続けます。
- **振ったとき**：生きているセル 1 つ 1 つについて、「振った方向のとなりのセル」が空いていれば **10% の確率**で新しいセルが生まれます。判定には振る前の盤面を使うので、生まれたばかりのセルがさらにセルを生む「連鎖」は起きません。
- **全滅したとき**：2 秒後に同じパターンから自動でやり直します。

## 初期パターン

| 番号 | 名前 | 説明 |
| --- | --- | --- |
| 0 | Gliders | グライダー 2 機です。斜めに進み続けます |
| 1 | R-pentomino | 5 セルから長く混沌とした変化が続きます |
| 2 | Pulsar | 周期 3 で脈打つ大きな振動子です |
| 3 | Oscillators | ブリンカー・ヒキガエル・ビーコン・時計（どれも周期 2）です |
| 4 | LWSS + Blinker | 横に進む軽量級宇宙船と、点滅するブリンカーです |
| 5 | Acorn | 小さな種から大きく広がる「メトセラ」です |
| 6 | Random | 各セルが 30% の確率で生きているランダム配置です |

パターンは `main/patterns.h` に 16x16 の文字（`O` が生、`.` が死）で書いてあります。同じ形で末尾に足すと、A ボタンの切り替えに自動で加わります。

## すぐに試す（ビルド済みのファイルを書き込む）

[Releases](../../releases) から `CoreMatrix_LifeGame_vX.Y.Z_esp32c61.bin` をダウンロードし、**アドレス `0x0`** に書き込んでください。
ブートローダー・パーティションテーブル・アプリを 1 本にまとめたファイルです。

```
esptool.py --chip esp32c61 -p COMx write_flash 0x0 CoreMatrix_LifeGame_v1.0.0_esp32c61.bin
```

## ソースからビルドする

### 必要なもの

- **ESP-IDF v5.5 以降**（v5.5.7 で動作を確認しています）
  - ESP32-C61 は v5.5 から正式に対応しています。v5.4 以前ではビルドできません。
- USB Type-C ケーブル（CoreMatrix の USB は ESP32-C61 の USB-Serial/JTAG につながっています）

### コマンドライン

ESP-IDF v5.5 の環境を読み込んでから、次を実行します。

```
idf.py set-target esp32c61
idf.py build
idf.py -p COMx flash monitor
```

配布用の 1 本の bin（`0x0` から書き込むもの）を作るときは、次を実行します。

```
idf.py merge-bin -o CoreMatrix_LifeGame_v1.0.0_esp32c61.bin
```

バージョン番号は `CMakeLists.txt` の `PROJECT_VER` で決めています。

### VS Code（ESP-IDF 拡張機能）

1. このフォルダを VS Code で開きます。
2. ステータスバーで ESP-IDF のバージョンを **v5.5.x** に、ターゲットを **esp32c61** にします。
3. シリアルポートを選び、「Build, Flash and Monitor」を実行します。

## 調整できる設定

`main/app_config.h` の数値を変えると、動きを調整できます。

| 設定 | 初期値 | 内容 |
| --- | --- | --- |
| `GENERATION_INTERVAL_MS` | 300 | 1 世代あたりの待ち時間（ミリ秒）です |
| `C_HOLD_REPEAT_DELAY_MS` | 400 | C ボタンを押し続けてから連続送り（約 10ms ごとに 1 世代）が始まるまでの時間（ミリ秒）です |
| `BRIGHTNESS_RUNNING` / `BRIGHTNESS_PAUSED` | 7 / 0 | 通常時と一時停止中の明るさ（0〜15）です |
| `SHAKE_SPAWN_PERCENT` | 10 | 振ったときにセルが生まれる確率（%）です |
| `SHAKE_THRESHOLD_G` | 1.2 | 「振った」と判定する強さ（G）です。反応が鈍ければ小さくします |
| `SHAKE_COOLDOWN_MS` | 500 | 1 回振ったあと、次の判定までの休み時間です |
| `ACCEL_SWAP_XY` / `ACCEL_X_SIGN` / `ACCEL_Y_SIGN` | true / 1 / -1 | 加速度センサーの軸と画面の向きの対応です |

### 振った向きが逆のとき

加速度センサーの軸の向きは、M5Unified が CoreMatrix 用に行っている軸の入れ替えを参考にして決めています。実機での確認はまだです。
モニタに `[シェイク] 方向: 右` のようなログが出るので、実際に振った向きと比べてください。

- 左右が逆なら `ACCEL_X_SIGN` を、上下が逆なら `ACCEL_Y_SIGN` を、符号を反対にしてください。
- 上下に振ったのに左右と判定されるなら、`ACCEL_SWAP_XY` を反対にしてください。

## ファイル構成

```
corematrix_lifegame/
├── CMakeLists.txt        プロジェクト全体の設定です（バージョンもここで決めます）
├── LICENSE               このプロジェクトのライセンス（MIT）です
├── THIRD_PARTY_NOTICES.md  Bosch の BMI270 設定データのライセンス表記です
├── docs/cover.png        README 用の画像です
├── sdkconfig.defaults    ESP32-C61・16MB フラッシュ・USB コンソールなどの初期設定です
└── main/
    ├── main.c            メイン処理（ボタン・振動・世代の更新）です
    ├── app_config.h      調整用の設定値です
    ├── life.c / .h       ライフゲーム本体（盤面・世代計算・振ったときのセル生成）です
    ├── patterns.h        初期パターン集です
    ├── shake.c / .h      加速度から振った方向を判定します
    ├── buttons.c / .h    ボタンの押した瞬間と押しっぱなしを検出します（チャタリング対策つき）
    ├── i2c_bus.c / .h    内部 I2C バスの共通処理です
    ├── m5pm1.c / .h      電源 IC「M5PM1」のドライバです（A/B/C ボタンはここにつながっています）
    ├── m5ioe1.c / .h     IO エキスパンダ「M5IOE1」のドライバです（LED マトリクスの電源を入れます）
    ├── tm1680.c / .h     LED マトリクスドライバ「TM1680」のドライバです
    ├── bmi270.c / .h     IMU「BMI270」のドライバです（加速度だけ使います）
    └── bmi270_config.c   BMI270 に起動のたびに書き込む、Bosch 公式の設定ファイルです
```

## ハードウェアの要点（ライブラリなしで動かすために必要だったこと）

内部 I2C（SDA = GPIO0、SCL = GPIO1）に、次の 4 つがつながっています。

| アドレス | デバイス | このプログラムでの使い方 |
| --- | --- | --- |
| 0x6E | M5PM1（電源 IC） | A/B/C ボタンが M5PM1 の GPIO0/1/2 につながっています。押すと LOW になるので、I2C でレジスタ 0x12 を読んで調べます |
| 0x4F | M5IOE1（IO エキスパンダ） | GPIO4 で LED マトリクスの電源を入れます。これを ON にしないと LED は光りません |
| 0x72 | TM1680（LED ドライバ） | 初期化コマンドを送ったあと、32 バイトの表示データを送ります |
| 0x68 | BMI270（IMU） | 起動のたびに約 8KB の設定ファイルを書き込んでから、加速度を読みます |

Grove ポート（Port A）も同じ I2C バスを共有しています。外付けのデバイスを足すときは、アドレスが重ならないよう気をつけてください。

## ライセンス

- このプロジェクトのコードは [MIT License](LICENSE) です。
- `main/bmi270_config.c` の BMI270 設定データは Bosch Sensortec のもので、**BSD-3-Clause** です。ビルドした bin を配るときは、[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) のライセンス文も一緒に載せてください。
- M5PM1・M5IOE1・TM1680 のレジスタと電源投入の手順は、M5Stack の [M5Unified](https://github.com/m5stack/M5Unified) と [M5GFX](https://github.com/m5stack/M5GFX)（MIT License）を参考にしました。コードはコピーせず、新しく書いています。
- ハードウェアの情報は [M5Stack CoreMatrix 公式ドキュメント](https://docs.m5stack.com/en/core/CoreMatrix) を参考にしました。
