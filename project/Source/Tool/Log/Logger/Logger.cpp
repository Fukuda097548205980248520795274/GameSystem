#include "Logger.hpp"
#include <Windows.h>
#include <chrono>
#include <cassert>
#include <filesystem>

/// @brief コンストラクタ
Detail::Logger::Logger()
{
	// logsディレクトリがなければ作る
	std::error_code ec;
	if (!std::filesystem::create_directories("./logs", ec) && ec)
	{
		// ディレクトリ作成に失敗した場合のエラーハンドリング
		assert(false);
	}

	// 現在時刻（UTC時刻）を取得
	std::chrono::system_clock::time_point now = std::chrono::system_clock::now();

	// ログファイルをコンマを使わず秒にする
	std::chrono::time_point<std::chrono::system_clock, std::chrono::seconds> nowSeconds =
		std::chrono::time_point_cast<std::chrono::seconds>(now);

	// 日本時間（PCの設定時間）に変換
	std::chrono::zoned_time localTime{ std::chrono::current_zone(), nowSeconds };

	// formatを使って年月日_時分秒の文字列に変換
	std::string dateString = std::format("{:%Y%m%d_%H%M%S}", localTime);

	// ファイル名は時刻を使う
	std::string logFilePath = std::string("./logs/") + dateString + ".log";

	// ファイルを作って書き込み準備
	os.open(logFilePath);
	if (!os.is_open())
	{
		OutputDebugStringA("ログファイルを生成できませんでした \n");
		assert(false);
	}

	// ログファイル作成のログを出力
	Logging(LogLevel::Info, "ログファイル生成");
}

/// @brief ログを出力する
/// @param level ログレベル
/// @param log ログメッセージ
void Detail::Logger::Logging(LogLevel level, const std::string& log)
{
    // 現在時刻を取得
    auto now = std::chrono::system_clock::now();
    auto localTime = std::chrono::zoned_time{ std::chrono::current_zone(), std::chrono::floor<std::chrono::seconds>(now) };

    // ログレベルに応じた文字列を決定
    const char* levelStr = (level == LogLevel::Error) ? "[ERROR]" :
        (level == LogLevel::Warning) ? "[WARN ]" : "[INFO ]";

    // タイムスタンプを整形してログメッセージを作成
    std::string timestampStr = std::format("{:%Y-%m-%d %H:%M:%S}", localTime);

    // 改行なしの整形済みログメッセージを作成
    std::string formattedNoNewline = std::format("[{}] {} {}", timestampStr, levelStr, log);

    // 改行を追加してログメッセージを完成
    std::string formattedLog = formattedNoNewline + "\n";

    {
        // ログの書き込みと履歴保持をスレッドセーフにするためにロック
        std::lock_guard<std::mutex> lock(mutex_);

        // ファイル出力
        os << formattedLog;
        if (level == LogLevel::Error || level == LogLevel::Warning)
        {
            os.flush();
        }

        // メモリ上のログ履歴を保持する（最大件数を超えたら古いものから削除）
        if (logs_.size() >= kMaxLogCount)
        {
            logs_.pop_front();
        }

        // ログ履歴に追加
        logs_.push_back(LogEntry{ level,std::move(timestampStr),log,std::move(formattedNoNewline) });

        // ログバージョンを更新
        ++logVersion_;
    }

    // デバッグ出力にも出力
    DebugOutputUTF8(formattedLog);
}

/// @brief デバッグ出力（UTF-8文字列）を出力する
/// @param utf8Str
void Detail::Logger::DebugOutputUTF8(const std::string& utf8Str)
{
    // 空文字列の場合は何もしない
    if (utf8Str.empty()) return;

    // UTF-8文字列をワイド文字列に変換する
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &utf8Str[0], (int)utf8Str.size(), NULL, 0);

    // ワイド文字列を格納するためのバッファを確保
    std::wstring wstrTo(size_needed, 0);

    // UTF-8文字列をワイド文字列に変換
    MultiByteToWideChar(CP_UTF8, 0, &utf8Str[0], (int)utf8Str.size(), &wstrTo[0], size_needed);

    // デバッグ出力にワイド文字列を出力
    OutputDebugStringW(wstrTo.c_str());
}

/// @brief 保持しているログ履歴をクリアする
void Detail::Logger::ClearLogs()
{
    std::lock_guard<std::mutex> lock(mutex_);
    logs_.clear();

    // ログバージョンを更新
    ++logVersion_;
}

/// @brief ログの更新バージョンを取得する
uint64_t Detail::Logger::GetLogVersion() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return logVersion_;
}

/// @brief ログ履歴のスナップショットを取得する
std::vector<Detail::LogEntry> Detail::Logger::GetLogsSnapshot() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return std::vector<LogEntry>(logs_.begin(), logs_.end());
}
