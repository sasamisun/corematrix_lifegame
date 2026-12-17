/*
 * tm1680.c - 16x16 LED マトリクスドライバ「TM1680」のドライバです。
 *
 * 【表示データの形式】
 *   先頭に RAM アドレス 0x00 を置き、そのあとに 32 バイト（16 行 × 2 バイト）を送ります。
 *   1 行は 2 バイトで、1 バイト目が x = 0〜7、2 バイト目が x = 8〜15 です。
 *   ただし 1 バイトの中のビットの並びが少し特殊で、
 *     x の下位 3 ビットが 0〜3 のとき → ビット 4〜7
 *     x の下位 3 ビットが 4〜7 のとき → ビット 0〜3
 *   のように、上位と下位の 4 ビットが入れ替わっています（M5GFX の実装より）。
 */
#include "tm1680.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "tm1680";

/* ---- TM1680 のコマンドです ---- */
#define CMD_SYS_DIS     0x80  /* システム停止 */
#define CMD_SYS_EN      0x81  /* システム起動 */
#define CMD_LED_OFF     0x82  /* LED 消灯 */
#define CMD_LED_ON      0x83  /* LED 点灯 */
#define CMD_RC_MASTER   0x98  /* 内部 RC 発振器を使うマスターモード */
#define CMD_COM_16NMOS  0xA4  /* 24ROW x 16COM（NMOS）モード */
#define CMD_PWM_DUTY    0xB0  /* 明るさ（+0〜15 で 1/16〜16/16） */

/* TM1680 とは 400kHz で通信します。 */
#define TM1680_I2C_SPEED_HZ 400000

/*
 * 起動待ちの設定です。
 * 電源 ON 直後は M5PM1・M5IOE1 の中のマイコンが起動中で、TM1680 の電源が入るのが遅れることがあります。
 * そのため、最大 1000ms まで 10ms おきに応答を確認します。
 */
#define TM1680_STARTUP_WAIT_MAX_MS 1000
#define TM1680_STARTUP_POLL_MS     10

static i2c_master_dev_handle_t s_dev = NULL;

/* コマンドを 1 バイト送ります。 */
static esp_err_t send_command(uint8_t cmd)
{
    return i2c_bus_write_raw(s_dev, &cmd, 1);
}

esp_err_t tm1680_init(void)
{
    esp_err_t err = i2c_bus_add_device(TM1680_I2C_ADDR, TM1680_I2C_SPEED_HZ, &s_dev);
    if (err != ESP_OK) {
        return err;
    }

    /* 初期化コマンドを順番に送ります（M5GFX と同じ順番です）。 */
    static const uint8_t init_cmds[] = {
        CMD_SYS_DIS,
        CMD_COM_16NMOS,
        CMD_RC_MASTER,
        CMD_SYS_EN,
        CMD_PWM_DUTY + 1,
        CMD_LED_ON,
    };
    /*
     * 最初のコマンドは、TM1680 が応答するまで少しずつ待ちながら繰り返し送ります。
     * TM1680 の電源は M5IOE1 経由で入れた直後なので、まだ準備中のことがあるためです。
     */
    int waited_ms = 0;
    while (true) {
        err = send_command(init_cmds[0]);
        if (err == ESP_OK || waited_ms >= TM1680_STARTUP_WAIT_MAX_MS) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(TM1680_STARTUP_POLL_MS));
        waited_ms += TM1680_STARTUP_POLL_MS;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "TM1680 が応答しません（%d ms 待ちました）: %s", waited_ms, esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "TM1680 の応答を確認しました（%d ms 待ちました）", waited_ms);

    /* 残りのコマンドを順番に送ります。 */
    for (size_t i = 1; i < sizeof(init_cmds); ++i) {
        err = send_command(init_cmds[i]);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "TM1680 が応答しません: %s", esp_err_to_name(err));
            return err;
        }
    }

    ESP_LOGI(TAG, "TM1680 を初期化しました");
    return ESP_OK;
}

esp_err_t tm1680_set_brightness(uint8_t level)
{
    if (level > TM1680_BRIGHTNESS_MAX) {
        level = TM1680_BRIGHTNESS_MAX;
    }
    return send_command((uint8_t)(CMD_PWM_DUTY + level));
}

esp_err_t tm1680_show(const uint8_t pixels[TM1680_HEIGHT][TM1680_WIDTH])
{
    /* 先頭 1 バイトが RAM アドレス、残り 32 バイトが表示データです。 */
    uint8_t buf[1 + TM1680_HEIGHT * 2];
    buf[0] = 0x00;

    for (int y = 0; y < TM1680_HEIGHT; ++y) {
        for (int half = 0; half < 2; ++half) {      /* half = 0 : x 0〜7, 1 : x 8〜15 */
            uint8_t v = 0;
            for (int bit = 0; bit < 8; ++bit) {
                const int x = half * 8 + bit;
                if (pixels[y][x]) {
                    /* 上位と下位の 4 ビットが入れ替わった並びに合わせます。 */
                    const int pos = (bit < 4) ? (4 + bit) : (bit - 4);
                    v |= (uint8_t)(1u << pos);
                }
            }
            buf[1 + y * 2 + half] = v;
        }
    }
    return i2c_bus_write_raw(s_dev, buf, sizeof(buf));
}
