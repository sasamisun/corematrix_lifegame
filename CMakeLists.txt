# ============================================================================
#  CoreMatrix ライフゲーム（ESP-IDF プロジェクト）
#  ESP-IDF v5.5 以降が必要です（ESP32-C61 の正式対応が v5.5 からのためです）。
# ============================================================================
cmake_minimum_required(VERSION 3.16)

# アプリのバージョンです。M5Burner に登録するときのバージョンと合わせてください。
set(PROJECT_VER "1.0.0")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(corematrix_lifegame)
