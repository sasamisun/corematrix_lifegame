/*
 * shake.h - 加速度から「本体を振った方向」を判定する処理です。
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* 振った方向です。 */
typedef enum {
    SHAKE_NONE = 0,
    SHAKE_UP,
    SHAKE_DOWN,
    SHAKE_LEFT,
    SHAKE_RIGHT,
} shake_dir_t;

/*
 * IMU の加速度を読み、振っていればその方向を返します。
 * 振っていないとき（または新しいデータが無いとき）は SHAKE_NONE を返します。
 * メインループの中でこまめに呼んでください。
 */
shake_dir_t shake_detect(void);

/* 振った方向を、ログ表示用の文字列にします。 */
const char *shake_dir_name(shake_dir_t dir);

#ifdef __cplusplus
}
#endif
