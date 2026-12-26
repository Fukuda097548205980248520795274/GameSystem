#pragma once
#include "../AudioStore/AudioStore.hpp"
#include "ECS/EntityECS/EntityECS.hpp"

namespace Detail
{
	class RegistryECS;

	/// @brief オーディオシステム
	class AudioSystem
	{
	public:

		/// @brief コンストラクタ
		AudioSystem() { Initialize(); }

		/// @brief デストラクタ
		~AudioSystem() = default;

		/// @brief 更新処理
		void Update();

		/// @brief オーディオエンティティを作成する
		/// @param audioHandle 
		/// @param volume 
		/// @param pitch 
		/// @param isLoop 
		/// @return 
		Entity CreateAudioEntity(Detail::AudioHandle audioHandle, float volume = 0.5f, float pitch = 1.0f, bool isLoop = false);

		/// @brief 読み込み
		/// @param filePath 
		/// @return 
		AudioHandle Load(const std::string& filePath) { return audioStore_->Load(filePath); }

		/// @brief 再生
		/// @param entity 
		/// @return 
		PlayHandle PlayAudio(Entity entity);

		/// @brief 停止
		void StopAudio(Entity entity);

        /// @brief 全ての音声を停止する
        void StopAllAudio();

        /// @brief オーディオストアを取得する
        /// @return 
        AudioStore* GetAudioStore() { return audioStore_.get(); }

        /// @brief 再生中かどうかを取得する
        /// @param entity 
        /// @return 
        bool IsPlaying(Entity entity);

        /// @brief 音量を設定する（再生中の音声にも即時反映）
        /// @param entity 
        /// @param volume 
        void SetVolume(Entity entity, float volume);

        /// @brief ピッチを設定する（再生中の音声にも即時反映）
        /// @param entity 
        /// @param pitch 
        void SetPitch(Entity entity, float pitch);

        /// @brief オーディオファイルを差し替える
        /// @param entity 
        /// @param filePath 
        /// @return 
        bool SetAudioFile(Entity entity, const std::string& filePath);

        /// @brief コンポーネントを使わずに1回だけ再生する（SE向け）
        /// @param filePath 
        /// @param volume 
        /// @param pitch 
        /// @return 
        PlayHandle PlayOneShot(const std::string& filePath, float volume = 1.0f, float pitch = 1.0f);

        /// @brief ファイルパスを取得する
        /// @param audioHandle 
        /// @return 
        std::string GetFilePath(Detail::AudioHandle audioHandle) const { return audioStore_->GetFilePath(audioHandle); }


	private:

		/// @brief 初期化
		void Initialize();

		/// @brief オーディオストア
		std::unique_ptr<AudioStore> audioStore_;
	};
}
