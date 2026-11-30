#include "ModelStore.hpp"
#include "Func/ModelFunc/ModelFunc.hpp"
#include "Func/SkeletonFunc/SkeletonFunc.hpp"

#include "Engine.hpp"

/// @brief コンストラクタ
Detail::ModelStore::ModelStore()
{
#ifdef DEVELOPMENT

    // モデルディレクトリを走査してメタデータを登録する
    ScanModelDirectory();

#endif
}

/// @brief 更新処理
/// @param maxBufferCount 
/// @param frameIndex 
void Detail::ModelStore::Update(uint32_t maxBufferCount, uint32_t frameIndex)
{
	// 破棄を遅延処理する
	ProcessDeferredDeletions(maxBufferCount, frameIndex);
}

/// @brief 読み込み
/// @param directory 
/// @param fileName 
/// @param device 
/// @return 
Detail::ModelHandle Detail::ModelStore::Load(const std::string& filePath, TextureStore* textureStore, DXHeap* heap, ID3D12Device* device, ID3D12GraphicsCommandList* commandList)
{
    // パスを正規化（スキャン時と一致させるため）
    std::string normalizedPath = std::filesystem::path(filePath).generic_string();

    // キャッシュチェック
    auto it = cache_.find(normalizedPath);
    if (it != cache_.end())
    {
        ModelHandle cachedHandle = GetHandleByIndex(it->second.index);
        if (cachedHandle.IsValid() && cachedHandle == it->second)
        {
            // すでに実データがロード済みならそのまま返す
            if (slots_[cachedHandle.index].isLoaded && slots_[cachedHandle.index].data != nullptr)
            {
                return cachedHandle;
            }
        }
    }

    auto engine = Engine::GetInstance();
    if (!engine) return ModelHandle::Invalid();

    auto resourceStore = engine->GetRenderContext()->GetResourceStore();
    if (!resourceStore) return ModelHandle::Invalid();

    // モデルデータのロード
    ModelData modelData = LoadModel(normalizedPath, textureStore, heap, device, commandList, resourceStore);
    if (modelData.meshes.empty())
    {
        return ModelHandle::Invalid();
    }

    // スロットの割り当て（メタデータ登録済みのスロットがあれば再利用する）
    uint32_t slotIndex = 0;
    if (it != cache_.end() && GetHandleByIndex(it->second.index) == it->second)
    {
        slotIndex = it->second.index;
    }
    else if (!freeSlots_.empty())
    {
        slotIndex = freeSlots_.front();
        freeSlots_.pop();
    }
    else
    {
        slotIndex = static_cast<uint32_t>(slots_.size());
        slots_.emplace_back();
    }

    // スロットにモデルデータを格納
    Slot& slot = slots_[slotIndex];
    slot.data = std::make_unique<ModelData>(std::move(modelData));
    slot.inUse = true;
    slot.isLoaded = true;
    slot.filePath = normalizedPath;

    // キャッシュに登録
    ModelHandle handle{ slotIndex, slot.generation };
    cache_[normalizedPath] = handle;

    return handle;
}

/// @brief モデルの破棄
/// @param handle 
/// @param frameIndex 
void Detail::ModelStore::Unload(ModelHandle handle, uint32_t frameIndex)
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return;

    Slot& slot = slots_[handle.index];

    if (slot.inUse && slot.generation == handle.generation)
    {
        // 未ロード状態でもキャッシュから消せるように slot.filePath を使う
        cache_.erase(slot.filePath);

        if (slot.data)
        {
            deferredDeletionQueue_.push({ std::move(slot.data), frameIndex });
        }

        slot.inUse = false;
        slot.isLoaded = false;
        slot.filePath.clear();
        slot.generation++;
        freeSlots_.push(handle.index);
    }
}

/// @brief コマンドリストに登録する
/// @param commandList 
/// @param modelHandle 
/// @param meshIndex 
void Detail::ModelStore::Register(ID3D12GraphicsCommandList* commandList, ModelHandle handle, int32_t meshIndex)
{
	// モデルデータを取得する
	ModelData* data = GetModelData(handle);

	// モデルデータが存在しない場合は処理を中止する
	if (!data) return;

	data->meshes[meshIndex].vertexBufferResource->Register(commandList, 0);
	data->meshes[meshIndex].indexBufferResource->Register(commandList, 0);
}

/// @brief モデルデータを取得する
/// @param commandList 
/// @param handle 
/// @param meshIndex 
void Detail::ModelStore::RegisterIndexBuffer(ID3D12GraphicsCommandList* commandList, ModelHandle handle, int32_t meshIndex)
{
	// モデルデータを取得する
	ModelData* data = GetModelData(handle);

	// モデルデータが存在しない場合は処理を中止する
	if (!data) return;

	data->meshes[meshIndex].indexBufferResource->Register(commandList, 0);
}

/// @brief モデルデータを取得する
/// @param handle 
/// @return 
Detail::ModelData* Detail::ModelStore::GetModelData(ModelHandle handle)
{
	// ハンドルが無効、またはインデックスが範囲外の場合はnullptrを返す
	if (!handle.IsValid() || handle.index >= slots_.size())
		return nullptr;

	// スロットを取得する
	Slot& slot = slots_[handle.index];

	// スロットが使用中でない、または世代番号が一致しない場合は無効なハンドルとみなす
	if (!slot.inUse || slot.generation != handle.generation)
		return nullptr;

	return slot.data.get();
}

/// @brief 指定フォルダを走査してメタデータを登録する
void Detail::ModelStore::ScanModelDirectory()
{
    if (!std::filesystem::exists(kModelDir)) return;

    // ./Assets/Model/モデル名フォルダ/モデルファイル の階層を走査
    for (const auto& dirEntry : std::filesystem::directory_iterator(kModelDir))
    {
        if (!dirEntry.is_directory()) continue;

        for (const auto& fileEntry : std::filesystem::directory_iterator(dirEntry.path()))
        {
            if (!fileEntry.is_regular_file()) continue;

            std::string ext = fileEntry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

            if (ext == ".obj" || ext == ".gltf" || ext == ".glb" || ext == ".fbx")
            {
                RegisterModelMetadata(fileEntry.path().generic_string());
            }
        }
    }
}

/// @brief モデルのメタデータのみを登録する（実データはロードしない）
/// @param filePath 
/// @return 
Detail::ModelHandle Detail::ModelStore::RegisterModelMetadata(const std::string& filePath)
{
    std::string normalizedPath = std::filesystem::path(filePath).generic_string();

    // すでに登録済みなら既存のハンドルを返す
    auto it = cache_.find(normalizedPath);
    if (it != cache_.end())
    {
        ModelHandle cachedHandle = GetHandleByIndex(it->second.index);
        if (cachedHandle.IsValid() && cachedHandle == it->second)
        {
            return cachedHandle;
        }
    }

    // スロットの割り当て
    uint32_t slotIndex = 0;
    if (!freeSlots_.empty())
    {
        slotIndex = freeSlots_.front();
        freeSlots_.pop();
    }
    else
    {
        slotIndex = static_cast<uint32_t>(slots_.size());
        slots_.emplace_back();
    }

    Slot& slot = slots_[slotIndex];
    slot.inUse = true;
    slot.isLoaded = false; // 未ロード状態
    slot.filePath = normalizedPath;
    slot.data = nullptr;

    ModelHandle handle{ slotIndex, slot.generation };
    cache_[normalizedPath] = handle;

    return handle;
}

/// @brief 指定ハンドルのモデルが未ロードであればロードする（遅延ロード）
/// @param handle 
/// @param textureStore 
/// @param heap 
/// @param device 
/// @param commandList 
/// @return 
bool Detail::ModelStore::EnsureLoaded(ModelHandle handle, TextureStore* textureStore, DXHeap* heap, ID3D12Device* device, ID3D12GraphicsCommandList* commandList)
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return false;

    Slot& slot = slots_[handle.index];
    if (!slot.inUse || slot.generation != handle.generation) return false;

    // すでにロード済みなら何もしない
    if (slot.isLoaded && slot.data != nullptr) return true;

    // 実データをロード（既存スロットに格納される）
    ModelHandle loadedHandle = Load(slot.filePath, textureStore, heap, device, commandList);
    return loadedHandle.IsValid();
}

/// @brief モデルがロード済みか確認する
/// @param handle 
/// @return 
bool Detail::ModelStore::IsLoaded(ModelHandle handle) const
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return false;

    const Slot& slot = slots_[handle.index];
    return slot.inUse && slot.generation == handle.generation && slot.isLoaded;
}

/// @brief 指定ハンドルのモデルのファイルパスを取得する
/// @param handle 
/// @return 
std::string Detail::ModelStore::GetFilePath(ModelHandle handle) const
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return "";

    const Slot& slot = slots_[handle.index];
    if (!slot.inUse || slot.generation != handle.generation) return "";

    return slot.filePath;
}

/// @brief インデックスでハンドルを取得する
/// @param index 
/// @return 
Detail::ModelHandle Detail::ModelStore::GetHandleByIndex(uint32_t index) const
{
	// インデックスが範囲外、またはスロットが使用中でない場合は無効なハンドルを返す
	if (index >= slots_.size() || !slots_[index].inUse)
		return ModelHandle::Invalid();

	// スロットが使用中であれば、世代番号とともにハンドルを返す
	return ModelHandle{ index, slots_[index].generation };
}

/// @brief 破棄を遅延処理する
/// @param maxBufferCount 
/// @param frameIndex 
void Detail::ModelStore::ProcessDeferredDeletions(uint32_t maxBufferCount, uint32_t frameIndex)
{
	while (!deferredDeletionQueue_.empty())
	{
		// キュー先頭の破棄要求フレームを取得
		int32_t requestedFrame = deferredDeletionQueue_.front().requestedFrameIndex;

		// 破棄要求からGPUが十分に処理を進めたか判定
		if (frameIndex - requestedFrame >= maxBufferCount)
		{
			// キューからポップすることで、std::unique_ptrが破棄されリソースが安全に解放される
			deferredDeletionQueue_.pop();
		}
		else
		{
			// 先頭要素がまだ破棄できないなら、後続の要素もまだ破棄できないのでループを抜ける
			break;
		}
	}
}
