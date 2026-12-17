/*
 * main.c - M5Stack CoreMatrix 用 ライフゲームのメイン処理です。
 *
 * 【操作方法】
 *   A ボタン   : 初期パターンを次のものに切り替えます。
 *   B ボタン   : 一時停止 / 再開を切り替えます（一時停止中は LED が暗くなります）。
 *   C ボタン   : 待ち時間を無視して、すぐに次の世代へ進めます。
 *                一時停止中に押すと「1 世代ずつのコマ送り」になります。
 *                長押しすると、押している間は最高速度（約 10ms ごと）で世代を進め続けます。
 *   本体を振る : 上下・左右に振ると、生きている各セルについて
 *                「振った方向のとなりのセル」に 10% の確率で新しいセルが生まれます。
 *
 * 【起動の流れ】
 *   1. I2C バスを準備します。
 *   2. M5PM1（電源 IC・ボタン）と M5IOE1（IO エキスパンダ）を初期化します。
 *   3. M5IOE1 で LED マトリクスの電源を ON にします。
 *   4. TM1680（LED ドライバ）と BMI270（IMU）を初期化します。
 *   5. メインループで、ボタン・振動・世代の更新を繰り返します。
 */
#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "bmi270.h"
#include "buttons.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"
#include "life.h"
#include "m5ioe1.h"
#include "m5pm1.h"
#include "shake.h"
#include "tm1680.h"

static const char *TAG = "lifegame";

/* メインループの間隔（ミリ秒）です。ボタンや IMU を取りこぼさない程度の短さにしています。 */
#define LOOP_INTERVAL_MS 10

/* ---- ゲームの状態です ---- */
static int      s_pattern_index = 0;     /* 今選んでいるパターンの番号です。 */
static bool     s_paused = false;        /* 一時停止中かどうかです。 */
static uint32_t s_generation = 0;        /* 何世代目かです（ログ表示用）。 */
static int64_t  s_last_step_ms = 0;      /* 最後に世代を進めた時刻です。 */
static int64_t  s_extinct_since_ms = -1; /* 全滅を見つけた時刻です（-1 なら全滅していません）。 */
static bool     s_imu_ready = false;     /* IMU が使えるかどうかです。 */
static int64_t  s_c_down_since_ms = -1;  /* C ボタンを押し始めた時刻です（-1 なら押されていません）。 */
static bool     s_fast_forward = false;  /* C ボタン長押しで早送り中かどうかです。 */

/* 起動してからの時間をミリ秒で返します。 */
static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

/* 現在の盤面を LED に表示します。 */
static void draw(void)
{
    tm1680_show(life_grid);
}

/* 一時停止の状態に合わせて LED の明るさを切り替えます。 */
static void apply_brightness(void)
{
    tm1680_set_brightness(s_paused ? BRIGHTNESS_PAUSED : BRIGHTNESS_RUNNING);
}

/* 今選んでいるパターンを読み込み、最初からやり直します。 */
static void restart_pattern(void)
{
    const char *name = life_load_pattern(s_pattern_index);
    ESP_LOGI(TAG, "[パターン] %d: %s", s_pattern_index, name);
    s_generation = 0;
    s_extinct_since_ms = -1;
    s_last_step_ms = now_ms();
    draw();
}

/* 1 世代進めて表示します。 */
static void step_and_draw(void)
{
    life_step();
    ++s_generation;
    s_last_step_ms = now_ms();
    draw();
}

/* 起動時のハードウェア初期化です。失敗した部品があってもできるだけ動かし続けます。 */
static void init_hardware(void)
{
    ESP_ERROR_CHECK(i2c_bus_init());

    /* 電源 IC（ボタンもここから読みます）です。 */
    if (m5pm1_init() != ESP_OK) {
        ESP_LOGE(TAG, "M5PM1 の初期化に失敗しました。ボタンが使えません。");
    }

    /* IO エキスパンダで LED マトリクスの電源を入れます。 */
    if (m5ioe1_init() == ESP_OK) {
        m5ioe1_power_on_led_matrix();
    } else {
        ESP_LOGE(TAG, "M5IOE1 の初期化に失敗しました。LED が光らない可能性があります。");
    }

    /* LED ドライバです。 */
    if (tm1680_init() != ESP_OK) {
        ESP_LOGE(TAG, "TM1680 の初期化に失敗しました。");
    }

    /* IMU です。使えなくても、振る機能以外はそのまま動きます。 */
    s_imu_ready = (bmi270_init() == ESP_OK);
    if (!s_imu_ready) {
        ESP_LOGW(TAG, "IMU が使えないため、振る機能は無効です。");
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== CoreMatrix ライフゲーム ===");

    init_hardware();
    apply_brightness();
    restart_pattern();

    while (true) {
        const uint8_t pressed = buttons_poll();

        /* ---- A ボタン：パターン切り替え ---- */
        if (pressed & BUTTON_A) {
            /* 文字パターン → … → ランダム配置 → 最初のパターン、の順に巡回します。 */
            s_pattern_index = (s_pattern_index + 1) % life_pattern_total();
            restart_pattern();
        }

        /* ---- B ボタン：一時停止 / 再開 ---- */
        if (pressed & BUTTON_B) {
            s_paused = !s_paused;
            apply_brightness();
            /* 再開した直後にいきなり進まないよう、待ち時間を数え直します。 */
            s_last_step_ms = now_ms();
            ESP_LOGI(TAG, "%s", s_paused ? "[一時停止]" : "[再開]");
        }

        /* ---- C ボタン：待ち時間を無視して次の世代へ ---- */
        if (pressed & BUTTON_C) {
            step_and_draw();
            s_c_down_since_ms = now_ms();
            ESP_LOGI(TAG, "[コマ送り] 第 %lu 世代", (unsigned long)s_generation);
        }

        /* ---- C ボタン長押し：離すまで最高速度で早送り ---- */
        if (buttons_held() & BUTTON_C) {
            if (s_c_down_since_ms >= 0 && !s_fast_forward &&
                now_ms() - s_c_down_since_ms >= C_HOLD_REPEAT_DELAY_MS) {
                s_fast_forward = true;
                ESP_LOGI(TAG, "[早送り] 開始");
            }
            if (s_fast_forward) {
                /* ループ 1 周ごとに 1 世代進めます（ログは多すぎるので出しません）。 */
                step_and_draw();
            }
        } else {
            if (s_fast_forward) {
                ESP_LOGI(TAG, "[早送り] 終了 第 %lu 世代", (unsigned long)s_generation);
            }
            s_fast_forward = false;
            s_c_down_since_ms = -1;
        }

        /* ---- 本体を振ったときの処理 ---- */
        if (s_imu_ready) {
            const shake_dir_t dir = shake_detect();
            if (dir != SHAKE_NONE) {
                const int spawned = life_spawn_toward(dir, SHAKE_SPAWN_PERCENT);
                ESP_LOGI(TAG, "[シェイク] 方向: %s / 新しく生まれたセル: %d 個",
                         shake_dir_name(dir), spawned);
                if (spawned > 0) {
                    draw();
                }
            }
        }

        /* ---- 一定時間ごとに世代を進める ---- */
        const int64_t now = now_ms();
        if (!s_paused && (now - s_last_step_ms >= GENERATION_INTERVAL_MS)) {
            step_and_draw();
        }

        /* ---- 全滅したときの自動リスタート ---- */
        if (AUTO_RESTART_ON_EXTINCTION && !s_paused) {
            if (life_count_alive() == 0) {
                if (s_extinct_since_ms < 0) {
                    s_extinct_since_ms = now;
                    ESP_LOGI(TAG, "[全滅] 第 %lu 世代で全滅しました。", (unsigned long)s_generation);
                } else if (now - s_extinct_since_ms >= AUTO_RESTART_DELAY_MS) {
                    restart_pattern();
                }
            } else {
                s_extinct_since_ms = -1;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(LOOP_INTERVAL_MS));
    }
}
