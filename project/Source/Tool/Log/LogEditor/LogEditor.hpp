#pragma once
#include "../Logger/Logger.hpp"
#include "Vector/Vector4/Vector4.hpp"
#include <imgui.h>
#include <vector>
#include <cstdint>

namespace Detail
{
    /// @brief ImGuiログ表示ウィンドウ
    class LogEditor
    {
    public:

        /// @brief コンストラクタ
        /// @param logger
        explicit LogEditor(Logger* logger);

        /// @brief UIを描画する
        void DrawUI();

    private:

        /// @brief ロガーから最新のログを同期する
        void SyncLogs();

        /// @brief ログレベルに応じた表示色を取得する
        /// @param level 
        /// @return 
        Vector4 GetLevelColor(LogLevel level) const;

    private:

        // ロガー
        Logger* logger_ = nullptr;

        // キャッシュされたログとバージョン
        std::vector<LogEntry> cachedLogs_;

        // ログのバージョン（差分検知用）
        uint64_t lastLogVersion_ = 0;


    private:

        // 各レベルの件数
        size_t infoCount_ = 0;

        // 警告件数
        size_t warnCount_ = 0;

        // エラー件数
        size_t errorCount_ = 0;


    private:

        // 情報表示有効フラグ
        bool showInfo_ = true;

        // 警告表示有効フラグ
        bool showWarning_ = true;

        // エラー表示有効フラグ
        bool showError_ = true;

        // 自動スクロール有効フラグ
        bool autoScroll_ = true;

        // スクロール位置を最下部に移動するフラグ
        bool scrollToBottom_ = false;


    private:

        // テキスト検索フィルタ
        ImGuiTextFilter filter_;
    };
}
