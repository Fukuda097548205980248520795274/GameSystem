#include "LogEditor.hpp"
#include "Engine.hpp"

/// @brief コンストラクタ
/// @param logger
Detail::LogEditor::LogEditor(Logger* logger)
    : logger_(logger)
{
}

/// @brief UIを描画する
void Detail::LogEditor::DrawUI()
{
#ifdef DEVELOPMENT

    // ログを同期
    SyncLogs();

    // ウィンドウを描画
    if (!ImGui::Begin("Console"))
    {
        ImGui::End();
        return;
    }

    // ツールバー
    if (ImGui::Button("Clear") && logger_)
    {
        logger_->ClearLogs();
    }

    ImGui::SameLine();

    // ログをコピーするボタン
    if (ImGui::Button("Copy"))
    {
        std::string allText;
        for (const auto& entry : cachedLogs_)
        {
            if (entry.level == LogLevel::Info && !showInfo_) continue;
            if (entry.level == LogLevel::Warning && !showWarning_) continue;
            if (entry.level == LogLevel::Error && !showError_) continue;
            if (filter_.IsActive() && !filter_.PassFilter(entry.formatted.c_str())) continue;

            allText += entry.formatted;
            allText += "\n";
        }
        ImGui::SetClipboardText(allText.c_str());
    }

    ImGui::SameLine();
    ImGui::Checkbox("Auto-scroll", &autoScroll_);

    // ログレベルのトグルボタン
    auto DrawLevelToggle = [](const char* label, size_t count, bool& flag, const ImVec4& activeColor)
        {
            ImGui::SameLine();
            ImVec4 btnColor = flag ? activeColor : ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, btnColor);
            std::string text = std::format("{} ({})", label, count);
            if (ImGui::Button(text.c_str()))
            {
                flag = !flag;
            }
            ImGui::PopStyleColor();
        };

    // ログレベルのトグルボタンを描画
    DrawLevelToggle("Info", infoCount_, showInfo_, ImVec4(0.3f, 0.45f, 0.6f, 1.0f));
    DrawLevelToggle("Warn", warnCount_, showWarning_, ImVec4(0.65f, 0.5f, 0.1f, 1.0f));
    DrawLevelToggle("Error", errorCount_, showError_, ImVec4(0.7f, 0.2f, 0.2f, 1.0f));

    // テキスト検索ボックス
    ImGui::SameLine();
    filter_.Draw("Filter", -100.0f);

    ImGui::Separator();

    // ログ一覧表示領域
    if (ImGui::BeginChild("LogScrollRegion", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar))
    {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 2));

        for (const auto& entry : cachedLogs_)
        {
            if (entry.level == LogLevel::Info && !showInfo_) continue;
            if (entry.level == LogLevel::Warning && !showWarning_) continue;
            if (entry.level == LogLevel::Error && !showError_) continue;
            if (filter_.IsActive() && !filter_.PassFilter(entry.formatted.c_str())) continue;

            Vector4 color = GetLevelColor(entry.level);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(color.x, color.y, color.z, color.w));
            ImGui::TextUnformatted(entry.formatted.c_str());
            ImGui::PopStyleColor();
        }

        if (scrollToBottom_ || (autoScroll_ && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()))
        {
            ImGui::SetScrollHereY(1.0f);
        }
        scrollToBottom_ = false;

        ImGui::PopStyleVar();
    }
    ImGui::EndChild();

    ImGui::End();

#endif
}

/// @brief ロガーから最新のログを同期する
void Detail::LogEditor::SyncLogs()
{
    if (!logger_) return;

    // ログのバージョンを取得し、差分がある場合のみ同期する
    uint64_t currentVersion = logger_->GetLogVersion();
    if (currentVersion == lastLogVersion_) return;

    // 新しいログが追加されたかどうかを判定
    bool hasNewLog = (currentVersion > lastLogVersion_);

    // ログをキャッシュにコピー
    cachedLogs_ = logger_->GetLogsSnapshot();
    lastLogVersion_ = currentVersion;

    // 件数を再集計
    infoCount_ = 0;
    warnCount_ = 0;
    errorCount_ = 0;
    for (const auto& entry : cachedLogs_)
    {
        switch (entry.level)
        {
        case LogLevel::Info:    ++infoCount_;  break;
        case LogLevel::Warning: ++warnCount_;  break;
        case LogLevel::Error:   ++errorCount_; break;
        }
    }

    // 新しいログが追加され、かつ自動スクロールが有効な場合はスクロール位置を最下部に移動する
    if (hasNewLog && autoScroll_)
    {
        scrollToBottom_ = true;
    }
}

/// @brief ログレベルに応じた表示色を取得する
/// @param level 
/// @return 
Vector4 Detail::LogEditor::GetLevelColor(LogLevel level) const
{
    switch (level)
    {
    case LogLevel::Warning: return Vector4(1.0f, 0.85f, 0.25f, 1.0f); // 黄
    case LogLevel::Error:   return Vector4(1.0f, 0.35f, 0.35f, 1.0f); // 赤
    case LogLevel::Info:
    default:                return Vector4(0.9f, 0.9f, 0.9f, 1.0f);   // 白
    }
}
