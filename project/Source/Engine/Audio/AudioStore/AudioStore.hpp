#pragma once
#include "AudioData.hpp"
#include <list>
#include <wrl.h>
#include <unordered_map>
#include <queue>

namespace Detail
{
	/// @brief オーディオストア
	class AudioStore
	{
    public:
        /// @brief コンストラクタ
        AudioStore() { Initialize(); }

        /// @brief デストラクタ
        ~AudioStore();

        /// @brief 更新処理
        void Update();

        /// @brief ファイルを読む
        /// @param filePath 
        /// @return 
        AudioHandle Load(const std::string& filePath);

        /// @brief 音声を流す（未ロードの場合は自動で遅延ロードを行う）
        /// @param hAudio 
        /// @param volume 
        /// @param isLoop 
        /// @return 
        PlayHandle PlayAudio(AudioHandle hAudio, float volume, bool isLoop = false);

        /// @brief 音声を停止する
        /// @param hPlay 
        void StopAudio(PlayHandle hPlay);

        /// @brief 全ての音声を停止する
        void StopAllAudio();

        /// @brief 音声が流れているかどうか
        /// @param hPlay 
        /// @return 
        bool IsAudioPlay(PlayHandle hPlay);

        /// @brief 音量を設定する
        /// @param hPlay 
        /// @param volume 
        void SetVolume(PlayHandle hPlay, float volume);

        /// @brief ピッチを設定する
        /// @param hPlay 
        /// @param pitch 
        void SetPitch(PlayHandle hPlay, float pitch);

        /// @brief 登録されているオーディオ数を取得する
        /// @return 
        size_t GetAudioCount() const { return slots_.size(); }

        /// @brief インデックスからハンドルを取得する
        /// @param index 
        /// @return 
        AudioHandle GetHandleByIndex(uint32_t index) const;

        /// @brief ファイルパスを取得する（未ロード状態でも取得可能）
        /// @param hAudio 
        /// @return 
        std::string GetFilePath(AudioHandle hAudio) const;

        /// @brief オーディオデータを取得する（ツールチップ表示用・未ロード時はnullptr）
        /// @param hAudio 
        /// @return 
        const AudioData* GetAudioData(AudioHandle hAudio) const { return FindAudioData(hAudio); }

        /// @brief オーディオを削除する
        /// @param hAudio 
        void Remove(AudioHandle hAudio);

        /// @brief 出力用ディレクトリを走査してメタデータを登録する
        void ScanAudioDirectory();

        /// @brief オーディオのメタデータのみを登録する（実データはロードしない）
        /// @param filePath 
        /// @return 
        AudioHandle RegisterAudioMetadata(const std::string& filePath);

        /// @brief 指定ハンドルのオーディオが未ロードであればロードする（遅延ロード）
        /// @param hAudio 
        /// @return 
        bool EnsureLoaded(AudioHandle hAudio);

        /// @brief オーディオがロード済みか確認する
        /// @param hAudio 
        /// @return 
        bool IsLoaded(AudioHandle hAudio) const;

        // Microsoft::WRL:: 省略
        template<class T> using ComPtr = Microsoft::WRL::ComPtr<T>;


    private:

        // スロット内部情報
        struct Slot
        {
            // オーディオデータ
            std::unique_ptr<AudioData> data = nullptr;

            // スロットの世代番号
            uint32_t generation = 1;

            // スロットが使用中かどうか
            bool inUse = false;

            // オーディオがロード済みかどうか
            bool isLoaded = false;

            // オーディオのファイルパス
            std::string filePath = "";
        };

        /// @brief 初期化
        void Initialize();

        /// @brief ハンドルに対応するプレイデータを探す
        /// @param hPlay 
        /// @return 
        PlayData* FindPlayData(PlayHandle hPlay);

        /// @brief ハンドルに対応するオーディオデータを探す
        /// @param hAudio 
        /// @return 
        const AudioData* FindAudioData(AudioHandle hAudio) const;

        /// @brief ユニークなプレイハンドルを生成する 
        PlayHandle GenerateUniquePlayHandle() const;

        /// @brief 音量を制御する
        /// @param volume 
        /// @return 
        static float ClampVolume(float volume);

        /// @brief パスを正規化する
        /// @param path 
        /// @return 
        std::string NormalizePath(const std::string& path) const;

        /// @brief 指定パスが出力用ディレクトリ内にあるか判定する
        /// @param filePath 
        /// @return 
        bool IsInCookedDir(const std::string& filePath) const;

        /// @brief ファイルのハッシュ値を計算する
        /// @param filePath
        /// @return
        uint64_t ComputeFileHash(const std::string& filePath) const;

        // XAudio2
        ComPtr<IXAudio2> xAudio2_ = nullptr;

        // マスターボイス
        IXAudio2MasteringVoice* masterVoice_ = nullptr;


    private:

        // スロットテーブル
        std::vector<Slot> slots_;

        // 空きスロットのインデックスキュー
        std::queue<uint32_t> freeSlots_;

        // キャッシュ
        std::unordered_map<std::string, AudioHandle> cache_;

        // プレイテーブル
        std::list<std::unique_ptr<PlayData>> playTable_;

        /// @brief アセット用のディレクトリ
        const std::string kAudioDir = "./Assets/Sound/";

        /// @brief 出力用ディレクトリ
        const std::string kCookedDir = "./Cooked/Sound/";
	};
}
