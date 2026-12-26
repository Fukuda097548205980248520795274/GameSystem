#include "AudioSystem.hpp"
#include "Engine.hpp"

/// @brief 初期化
void Detail::AudioSystem::Initialize()
{
	auto engine = Engine::GetInstance();
	assert(engine);

	// オーディオストアの生成
	audioStore_ = std::make_unique<AudioStore>();
}

/// @brief 更新処理
void Detail::AudioSystem::Update()
{
	// オーディオストアの更新
	audioStore_->Update();
}

/// @brief オーディオエンティティを作成する
/// @param audioHandle 
/// @param volume 
/// @param pitch 
/// @param isLoop 
/// @return 
Entity Detail::AudioSystem::CreateAudioEntity(AudioHandle audioHandle, float volume, float pitch, bool isLoop)
{
	// ECSレジストリを取得する
	auto registry = Engine::GetInstance()->GetRegistryECS();
	if (!registry) return kNullEntity;

	// ECSレジストリから新しいエンティティを作成
	Entity entity = registry->CreateEntity();

	// AudioComponentを追加
	AudioComponent audioComponent;
	audioComponent.audioHandle = audioHandle;
	audioComponent.volume = volume;
	audioComponent.pitch = pitch;
	audioComponent.isLoop = isLoop;
	registry->AddComponent<AudioComponent>(entity, audioComponent);

	return entity;
}

/// @brief 再生
/// @param entity 
/// @return 
Detail::PlayHandle Detail::AudioSystem::PlayAudio(Entity entity)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return PlayHandle();

    auto audioComponent = registry->GetComponent<AudioComponent>(entity);
    if (!audioComponent) return PlayHandle();

    // ハンドルが無効でもファイルパスが指定されていれば自動ロード
    if (!audioComponent->audioHandle.IsValid() && !audioComponent->filePath.empty())
    {
        audioComponent->audioHandle = audioStore_->Load(audioComponent->filePath);
    }

    // ハンドルが無効な場合は再生できない
    if (!audioComponent->audioHandle.IsValid()) return PlayHandle();

    // オーバーラップ再生が許可されていない場合は、既存の再生を停止する
    if (!audioComponent->allowOverlap)
    {
        for (auto handle : audioComponent->playHandles)
        {
            audioStore_->StopAudio(handle);
        }

        audioComponent->playHandles.clear();
    }
    else
    {
        // 再生中のハンドルを削除する
        audioComponent->playHandles.erase(
            std::remove_if(audioComponent->playHandles.begin(), audioComponent->playHandles.end(),
                [this](Detail::PlayHandle h) { return !audioStore_->IsAudioPlay(h); }),
            audioComponent->playHandles.end()
        );
    }

    // オーディオを再生する
    Detail::PlayHandle newHandle = audioStore_->PlayAudio(audioComponent->audioHandle, audioComponent->volume, audioComponent->isLoop);

    // 有効なハンドルが返ってきた場合のみ、ボリュームとピッチを設定してプレイハンドルを保持する
    if (newHandle.IsValid())
    {
        audioStore_->SetVolume(newHandle, audioComponent->volume);
        audioStore_->SetPitch(newHandle, audioComponent->pitch);
        audioComponent->playHandles.push_back(newHandle);
    }

    return newHandle;
}

/// @brief 停止
void Detail::AudioSystem::StopAudio(Entity entity)
{
	// ECSレジストリを取得する
	auto registry = Engine::GetInstance()->GetRegistryECS();
	if (!registry) return;

	auto audioComponent = registry->GetComponent<AudioComponent>(entity);
	if (!audioComponent) return;

	// 保持しているすべての音声を停止する
	for (Detail::PlayHandle handle : audioComponent->playHandles)
	{
		audioStore_->StopAudio(handle);
	}

	// プレイハンドルをリセット
	audioComponent->playHandles.clear();
}

/// @brief 全ての音声を停止する
void Detail::AudioSystem::StopAllAudio()
{
    // オーディオストアの全ての音声を停止する
    if (audioStore_)
    {
        audioStore_->StopAllAudio();
    }

    // 全エンティティが保持している再生ハンドルもクリアする
    auto engine = Engine::GetInstance();
    if (!engine) return;

    auto registry = engine->GetRegistryECS();
    if (!registry) return;

    // AudioComponentを持つすべてのエンティティのプレイハンドルをクリアする
    if (auto* audioArray = registry->GetComponentArray<AudioComponent>())
    {
        for (auto& audioComponent : audioArray->GetData())
        {
            audioComponent.playHandles.clear();
        }
    }
}

/// @brief 再生中かどうかを取得する
/// @param entity 
/// @return 
bool Detail::AudioSystem::IsPlaying(Entity entity)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return false;

    auto audioComponent = registry->GetComponent<AudioComponent>(entity);
    if (!audioComponent) return false;

    // 保持しているプレイハンドルの中で、再生中のものがあれば true を返す
    for (Detail::PlayHandle handle : audioComponent->playHandles)
    {
        if (audioStore_->IsAudioPlay(handle)) return true;
    }

    return false;
}

/// @brief 音量を設定する（再生中の音声にも即時反映）
/// @param entity 
/// @param volume 
void Detail::AudioSystem::SetVolume(Entity entity, float volume)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return;

    auto audioComponent = registry->GetComponent<AudioComponent>(entity);
    if (!audioComponent) return;

    // 規格外の音にならぬようにする
    audioComponent->volume = volume;
    for (Detail::PlayHandle handle : audioComponent->playHandles)
    {
        if (audioStore_->IsAudioPlay(handle))
        {
            audioStore_->SetVolume(handle, volume);
        }
    }
}

/// @brief ピッチを設定する（再生中の音声にも即時反映）
/// @param entity 
/// @param pitch 
void Detail::AudioSystem::SetPitch(Entity entity, float pitch)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return;

    auto audioComponent = registry->GetComponent<AudioComponent>(entity);
    if (!audioComponent) return;

    // ピッチを設定する
    audioComponent->pitch = pitch;
    for (Detail::PlayHandle handle : audioComponent->playHandles)
    {
        if (audioStore_->IsAudioPlay(handle))
        {
            audioStore_->SetPitch(handle, pitch);
        }
    }
}

/// @brief オーディオファイルを差し替える
/// @param entity 
/// @param filePath 
/// @return 
bool Detail::AudioSystem::SetAudioFile(Entity entity, const std::string& filePath)
{
    auto registry = Engine::GetInstance()->GetRegistryECS();
    if (!registry) return false;

    auto audioComponent = registry->GetComponent<AudioComponent>(entity);
    if (!audioComponent) return false;

    AudioHandle handle = audioStore_->Load(filePath);
    if (!handle.IsValid()) return false;

    audioComponent->filePath = filePath;
    audioComponent->audioHandle = handle;
    return true;
}

/// @brief コンポーネントを使わずに1回だけ再生する（SE向け）
/// @param filePath 
/// @param volume 
/// @param pitch 
/// @return 
Detail::PlayHandle Detail::AudioSystem::PlayOneShot(const std::string& filePath, float volume, float pitch)
{
    AudioHandle hAudio = audioStore_->Load(filePath);

    // ハンドルが無効な場合は再生できない
    if (!hAudio.IsValid()) return PlayHandle::Invalid();

    // 再生
    PlayHandle hPlay = audioStore_->PlayAudio(hAudio, volume, false);
    if (hPlay.IsValid())
    {
        audioStore_->SetPitch(hPlay, pitch);
    }

    return hPlay;
}
