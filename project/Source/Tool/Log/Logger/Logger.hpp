#pragma once
#include <string>
#include <fstream>
#include <queue>
#include <mutex>

// @brief ログレベル
enum class LogLevel
{
	Info,
	Warning,
	Error
};

namespace Detail
{
    /// @brief ログ1件分のデータ
    struct LogEntry
    {
        // @brief ログレベル
        LogLevel level = LogLevel::Info;

        // @brief ログのタイムスタンプ（YYYY-MM-DD HH:MM:SS）
        std::string timestamp;

        // @brief ログメッセージ
        std::string message;

        // @brief ログを文字列に整形する
        std::string formatted;
    };

	/// @brief ロガー
	class Logger
	{
    public:

        /// @brief コンストラクタ
        Logger();

        /// @brief ログを出力する
        /// @param level
        /// @param log
        void Logging(LogLevel level, const std::string& log);

        /// @brief 保持しているログ履歴をクリアする
        void ClearLogs();

        /// @brief ログの更新バージョンを取得する（差分検知用）
        uint64_t GetLogVersion() const;

        /// @brief ログ履歴のスナップショットを取得する
        std::vector<LogEntry> GetLogsSnapshot() const;

    private:

        /// @brief デバッグ出力（UTF-8文字列）を出力する
        /// @param utf8Str 
        void DebugOutputUTF8(const std::string& utf8Str);

        /// @brief 出力ファイルストリーム
        std::ofstream os;

        /// @brief メモリ上に保持するログの最大件数
        static constexpr size_t kMaxLogCount = 2000;

        /// @brief ログ履歴
        std::deque<LogEntry> logs_;

        /// @brief 履歴の更新バージョン
        uint64_t logVersion_ = 0;

        /// @brief スレッドセーフ用ミューテックス
        mutable std::mutex mutex_;
	};


}
