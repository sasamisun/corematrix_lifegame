/*
 * shake.c - 加速度から「本体を振った方向」を判定する処理です。
 *
 * 【しくみ】
 *   1. 加速度をゆっくり平均して「重力」を推定します（ローパスフィルタ）。
 *   2. 今の加速度から重力を引いて、「動かしたことによる加速度」を取り出します。
 *   3. 画面の左右（X）・上下（Y）のうち大きい方がしきい値を超えたら、
 *      その向きに振ったと判定します。
 *   4. 判定したあとはしばらく休み、減速時の逆向きの山を拾わないようにします。
 */
#include "shake.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "bmi270.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "shake";

/* 重力の推定値（G）です。 */
static float s_gravity_x = 0.0f;
static float s_gravity_y = 0.0f;
static bool  s_gravity_ready = false;

/* 最後に「振った」と判定した時刻（ミリ秒）です。 */
static int64_t s_last_shake_ms = -SHAKE_COOLDOWN_MS;

shake_dir_t shake_detect(void)
{
    float ax, ay, az;
    if (!bmi270_read_accel(&ax, &ay, &az)) {
        return SHAKE_NONE;  /* 新しい測定値がありません。 */
    }
    (void)az;  /* 画面に垂直な方向（Z）は使いません。 */

    /* センサーの軸を、画面の向き（右が +X、下が +Y）に合わせます。 */
    float sx = ax;
    float sy = ay;
    if (ACCEL_SWAP_XY) {
        sx = ay;
        sy = ax;
    }
    sx *= ACCEL_X_SIGN;
    sy *= ACCEL_Y_SIGN;

    /* 最初の 1 回は、そのまま重力の初期値にします。 */
    if (!s_gravity_ready) {
        s_gravity_x = sx;
        s_gravity_y = sy;
        s_gravity_ready = true;
        return SHAKE_NONE;
    }

    /* 重力の推定値をゆっくり更新します。 */
    s_gravity_x += (sx - s_gravity_x) * GRAVITY_FILTER_ALPHA;
    s_gravity_y += (sy - s_gravity_y) * GRAVITY_FILTER_ALPHA;

    /* 動きによる加速度（重力を除いたもの）です。 */
    const float lin_x = sx - s_gravity_x;
    const float lin_y = sy - s_gravity_y;

    /* 直前に振ったばかりなら、判定を休みます。 */
    const int64_t now_ms = esp_timer_get_time() / 1000;
    if (now_ms - s_last_shake_ms < SHAKE_COOLDOWN_MS) {
        return SHAKE_NONE;
    }

    const float abs_x = fabsf(lin_x);
    const float abs_y = fabsf(lin_y);
    if (abs_x < SHAKE_THRESHOLD_G && abs_y < SHAKE_THRESHOLD_G) {
        return SHAKE_NONE;  /* しきい値に届いていないので、振っていません。 */
    }

    s_last_shake_ms = now_ms;
    ESP_LOGI(TAG, "加速度 X=%+.2fG Y=%+.2fG", lin_x, lin_y);

    /* 大きい方の軸を採用して、向きを決めます。 */
    if (abs_x >= abs_y) {
        return (lin_x > 0) ? SHAKE_RIGHT : SHAKE_LEFT;
    }
    return (lin_y > 0) ? SHAKE_DOWN : SHAKE_UP;
}

const char *shake_dir_name(shake_dir_t dir)
{
    switch (dir) {
    case SHAKE_UP:    return "上";
    case SHAKE_DOWN:  return "下";
    case SHAKE_LEFT:  return "左";
    case SHAKE_RIGHT: return "右";
    default:          return "なし";
    }
}
