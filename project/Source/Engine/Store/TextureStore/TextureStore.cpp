#include "TextureStore.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <cassert>
#include "Engine.hpp"

#include "Func/TextureFunc/TextureFunc.hpp"

/// @brief 初期化
/// @param device 
/// @param heap 
/// @param commandList 
void Detail::TextureStore::Initialize(ID3D12Device* device, DXHeap* heap, ID3D12GraphicsCommandList* commandList)
{
    // アロケータの初期化（64MBのヒープを作成）
    allocator_ = std::make_unique<PlacedResourceAllocator>(device, 64ull * 1024ull * 1024ull, D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES);

    // 初期テクスチャを読み込む
    defaultTextureHandle_ = Load("./Cooked/Texture/white2x2.dds", heap, device, commandList);
    if (!defaultTextureHandle_.IsValid())
    {
        defaultTextureHandle_ = Load("./Assets/Internal/Texture/white2x2.dds", heap, device, commandList);

        // 出力用フォルダにコピー
        std::filesystem::create_directories("./Cooked/Texture");
        std::filesystem::copy_file("./Assets/Internal/Texture/white2x2.dds", "./Cooked/Texture/white2x2.dds");
    }

    defaultCubemapHandle_ = Load("./Cooked/Texture/white_skybox.dds", heap, device, commandList);
    if (!defaultCubemapHandle_.IsValid())
    {
        defaultCubemapHandle_ = Load("./Assets/Internal/Texture/white_skybox.dds", heap, device, commandList);

        // 出力用フォルダにコピー
        std::filesystem::create_directories("./Cooked/Texture");
        std::filesystem::copy_file("./Assets/Internal/Texture/white_skybox.dds", "./Cooked/Texture/white_skybox.dds");
    }


#ifdef DEVELOPMENT
    // テクスチャディレクトリを走査してメタデータを先行登録する
    ScanTextureDirectory();
#endif
}

/// @brief パスを正規化する
/// @param path 
/// @return 
std::string Detail::TextureStore::NormalizePath(const std::string& path) const
{
	// パスを正規化する
	std::filesystem::path p(path);
	std::string normalized = p.lexically_normal().string();
	std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

	return normalized;
}

/// @brief テクスチャのハッシュ値を計算する
/// @param image 
/// @return 
uint64_t Detail::TextureStore::ComputeImageHash(const DirectX::ScratchImage& image) const
{
	// FNV-1aハッシュアルゴリズムの初期値
	uint64_t hash = 14695981039346656037ULL;

	// DirectX::ScratchImageからピクセルデータを取得してハッシュ値を計算する
	const DirectX::Image* images = image.GetImages();
	size_t imageCount = image.GetImageCount();

	// すべてのスライス（ミップマップを含む）に対してハッシュ値を計算
	for (size_t i = 0; i < imageCount; ++i)
	{
		// スライスのピクセルデータとサイズを取得
		const uint8_t* pixels = images[i].pixels;
		size_t size = images[i].slicePitch;

		for (size_t j = 0; j < size; ++j)
		{
			hash ^= pixels[j];
			hash *= 1099511628211ULL;
		}
	}
	return hash;
}

/// @brief 更新処理
/// @param maxBufferCount 
/// @param frameIndex 
void Detail::TextureStore::Update(uint32_t maxBufferCount, uint32_t frameIndex)
{
	// アップロード待ちリソースの解放
	ProcessDeferredDeletions(maxBufferCount, frameIndex);
}

/// @brief 指定フォルダを走査してテクスチャのメタデータを登録する
void Detail::TextureStore::ScanTextureDirectory()
{
    // 指定されたテクスチャディレクトリが存在しない場合は処理を終了
    if (!std::filesystem::exists(kTextureDir)) return;


    // ディレクトリを再帰的に走査して、テクスチャファイルを登録
    for (const auto& entry : std::filesystem::recursive_directory_iterator(kTextureDir))
    {
        if (!entry.is_regular_file()) continue;

        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp" || ext == ".dds")
        {
            RegisterTextureMetadata(entry.path().generic_string());
        }
    }
}

/// @brief テクスチャのメタデータのみを登録する（実データはロードしない）
/// @param filePath 
/// @return 
Detail::TextureHandle Detail::TextureStore::RegisterTextureMetadata(const std::string& filePath)
{
    std::string normPath = NormalizePath(filePath);

	// すでに登録済みなら既存のハンドルを返す
	auto it = pathToHandleMap_.find(normPath);
	if (it != pathToHandleMap_.end())
	{
		TextureHandle existing = GetHandleByIndex(it->second.index);
		if (existing.IsValid() && existing == it->second)
		{
			return existing;
		}
	}

	// スロットの確保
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

    // スロット情報を初期化
	Slot& slot = slots_[slotIndex];
	slot.data = nullptr;
	slot.inUse = true;
	slot.isLoaded = false;
	slot.filePath = std::filesystem::path(filePath).generic_string();

    // ハンドルを作成してマップに登録
	TextureHandle handle{ slotIndex, slot.generation };
	pathToHandleMap_[normPath] = handle;

	return handle;
}

/// @brief 指定ハンドルのテクスチャが未ロードであればロードする（遅延ロード）
/// @param handle 
/// @param heap 
/// @param device 
/// @param commandList 
/// @return 
bool Detail::TextureStore::EnsureLoaded(TextureHandle handle, DXHeap* heap, ID3D12Device* device, ID3D12GraphicsCommandList* commandList)
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return false;

    Slot& slot = slots_[handle.index];
    if (!slot.inUse || slot.generation != handle.generation) return false;

    // すでにロード済みなら何もしない
    if (slot.isLoaded && slot.data != nullptr) return true;

    // 実データをロード（既存スロットに格納される）
    TextureHandle loadedHandle = Load(slot.filePath, heap, device, commandList);
    return loadedHandle.IsValid();
}

/// @brief テクスチャがロード済みか確認する
/// @param handle 
/// @return 
bool Detail::TextureStore::IsLoaded(TextureHandle handle) const
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return false;

    const Slot& slot = slots_[handle.index];
    return slot.inUse && slot.generation == handle.generation && slot.isLoaded && slot.data != nullptr;
}

/// @brief テクスチャを読み込む
/// @param filePath 
/// @param heap 
/// @param device 
/// @param commandList 
/// @return 
Detail::TextureHandle Detail::TextureStore::Load(const std::string& filePath, DXHeap* heap, ID3D12Device* device, ID3D12GraphicsCommandList* commandList)
{
    assert(heap && device && commandList);
    auto engine = Engine::GetInstance();

    if (!std::filesystem::exists(filePath))
    {
        if (engine) engine->Log(LogLevel::Error, "ファイルが存在しません : " + filePath);
        return TextureHandle::Invalid();
    }

    // 正規化パスを用いた既存登録の確認
    std::string normPath = NormalizePath(filePath);
    std::optional<uint32_t> existingSlotIndex = std::nullopt;

    auto it = pathToHandleMap_.find(normPath);
    if (it != pathToHandleMap_.end())
    {
        TextureHandle cachedHandle = GetHandleByIndex(it->second.index);
        if (cachedHandle.IsValid() && cachedHandle == it->second)
        {
            // すでにロード済みならそのまま返す
            if (slots_[cachedHandle.index].isLoaded && slots_[cachedHandle.index].data != nullptr)
            {
                return cachedHandle;
            }
            // メタデータ登録済み（未ロード）のスロットを再利用する
            existingSlotIndex = cachedHandle.index;
        }
    }

    std::string extension = std::filesystem::path(filePath).extension().string();
    std::string extLower = extension;
    std::transform(extLower.begin(), extLower.end(), extLower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    std::string cookedDdsPath;
    if (extLower == ".dds")
    {
        cookedDdsPath = filePath;
    }
    else
    {
        uint64_t fileHash = ComputeFileHash(filePath);
        std::string ddsFileName = std::filesystem::path(filePath).stem().string() + "_" + std::to_string(fileHash) + ".dds";
        cookedDdsPath = kCookedTextureDir + ddsFileName;

        if (!std::filesystem::exists(cookedDdsPath))
        {
            if (!ConvertToDDS(filePath, kCookedTextureDir, ddsFileName))
            {
                if (engine) engine->Log(LogLevel::Error, "DDS変換に失敗しました : " + filePath);
                return TextureHandle::Invalid();
            }
        }
    }

    // 画像読み込み
    DirectX::ScratchImage image;
    try
    {
        image = LoadTextureGetMipImages(cookedDdsPath);
        if (image.GetImageCount() == 0)
        {
            if (engine) engine->Log(LogLevel::Error, "テクスチャの読み込みに失敗 : " + cookedDdsPath);
            return TextureHandle::Invalid();
        }
    }
    catch (const std::exception& e)
    {
        if (engine) engine->Log(LogLevel::Error, "テクスチャ読み込み例外: " + std::string(e.what()));
        return TextureHandle::Invalid();
    }

    // 画像のハッシュ値を計算して、既存のテクスチャと重複していないか確認
    uint64_t imageHash = ComputeImageHash(image);
    if (!existingSlotIndex.has_value())
    {
        auto hashIt = hashToHandleMap_.find(imageHash);
        if (hashIt != hashToHandleMap_.end())
        {
            if (GetTextureData(hashIt->second) != nullptr)
            {
                TextureHandle existingHandle = hashIt->second;
                pathToHandleMap_[normPath] = existingHandle;
                return existingHandle;
            }
        }
    }

    // テクスチャリソースの作成
    auto textureData = std::make_unique<TextureData>();
    std::string genericPath = std::filesystem::path(filePath).generic_string();
    textureData->name = genericPath;
    textureData->metadata = image.GetMetadata();
    textureData->hash = imageHash;

    const DirectX::TexMetadata& metadata = image.GetMetadata();
    textureData->type_ = metadata.IsCubemap() ? TextureType::Cubemap : TextureType::Texture2D;

    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Width = UINT(metadata.width);
    resourceDesc.Height = UINT(metadata.height);
    resourceDesc.MipLevels = UINT16(metadata.mipLevels);
    resourceDesc.DepthOrArraySize = UINT16(metadata.arraySize);
    resourceDesc.Format = metadata.format;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION(metadata.dimension);

    D3D12_RESOURCE_ALLOCATION_INFO allocInfo = device->GetResourceAllocationInfo(0, 1, &resourceDesc);
    textureData->allocation = allocator_->Allocate(allocInfo.SizeInBytes, allocInfo.Alignment);

    HRESULT hr = device->CreatePlacedResource(allocator_->GetHeap(textureData->allocation.heapIndex), textureData->allocation.offset, &resourceDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&textureData->resource));

    if (FAILED(hr))
    {
        // 確保したアロケータ領域を解放してリークを防ぐ
        if (textureData->allocation.IsValid())
        {
            allocator_->Free(textureData->allocation);
        }
        if (engine) engine->Log(LogLevel::Error, "テクスチャリソースの作成に失敗しました : " + cookedDdsPath);
        return TextureHandle::Invalid();
    }

    // GPUへアップロード
    Microsoft::WRL::ComPtr<ID3D12Resource> subResource = UploadTextureData(textureData->resource.Get(), image, device, commandList);
    if (subResource)
    {
        int maxBufferCount = engine ? static_cast<int>(engine->GetMaxBufferCount()) + 1 : 3;
        pendingUploadResources_.push_back({ std::move(subResource), maxBufferCount });
    }

    // SRV作成
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = metadata.format;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    if (metadata.IsCubemap())
    {
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
        srvDesc.TextureCube.MostDetailedMip = 0;
        srvDesc.TextureCube.MipLevels = UINT_MAX;
        srvDesc.TextureCube.ResourceMinLODClamp = 0.0f;
    }
    else
    {
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = static_cast<UINT>(metadata.mipLevels);
    }

    textureData->srvHandle = heap->GetSrvDescriptorHandle();
    device->CreateShaderResourceView(textureData->resource.Get(), &srvDesc, textureData->srvHandle.cpuHandle);

    // スロットの決定
    uint32_t slotIndex = 0;
    if (existingSlotIndex.has_value())
    {
        slotIndex = existingSlotIndex.value();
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

    Slot& slot = slots_[slotIndex];
    slot.data = std::move(textureData);
    slot.inUse = true;
    slot.isLoaded = true;
    slot.filePath = genericPath;

    TextureHandle handle{ slotIndex, slot.generation };
    slot.data->handle = handle.index;

    pathToHandleMap_[normPath] = handle;
    if (hashToHandleMap_.find(imageHash) == hashToHandleMap_.end())
    {
        hashToHandleMap_[imageHash] = handle;
    }

    return handle;
}

/// @brief ファイルパスを取得する
/// @param handle 
/// @return 
std::string Detail::TextureStore::GetFilePath(TextureHandle handle) const
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return "";

    // スロットの状態を確認
    const Slot& slot = slots_[handle.index];
    if (!slot.inUse || slot.generation != handle.generation) return "";

    return slot.filePath;
}

/// @brief ハンドルを取得する
/// @param filePath 
/// @return 
Detail::TextureHandle Detail::TextureStore::GetHandle(const std::string& filePath) const
{
	std::string normPath = NormalizePath(filePath);
	auto it = pathToHandleMap_.find(normPath);
	if (it != pathToHandleMap_.end())
	{
		return it->second;
	}

	// 見つからなかった場合は無効なハンドルを返す
	return TextureHandle::Invalid();
}

/// @brief SRV用GPUハンドルを取得する
/// @param handle 
/// @return 
Detail::SRVDescriptorHandle Detail::TextureStore::GetSrvHandle(TextureHandle handle) const
{
	// ハンドルが有効かチェック
	TextureData* data = GetTextureData(handle);
	if (data)return data->srvHandle;

	// デフォルトテクスチャのSRVハンドルを返す
	TextureData* defaultData = GetTextureData(defaultTextureHandle_);
	if (defaultData)return defaultData->srvHandle;

	// デフォルトテクスチャが存在しない場合はNullハンドルを返す
	static SRVDescriptorHandle sNullHandle{};
	return sNullHandle;
}

/// @brief テクスチャの幅を取得する
/// @param handle 
/// @return 
size_t Detail::TextureStore::GetTextureWidth(TextureHandle handle) const
{
	TextureData* data = GetTextureData(handle);
	return data ? data->metadata.width : 0;
}

/// @brief テクスチャの高さを取得する
/// @param handle 
/// @return 
size_t Detail::TextureStore::GetTextureHeight(TextureHandle handle) const
{
	TextureData* data = GetTextureData(handle);
	return data ? data->metadata.height : 0;
}

/// @brief テクスチャの種類を取得する
/// @param handle 
/// @return 
Detail::TextureType Detail::TextureStore::GetType(TextureHandle handle) const
{
	TextureData* data = GetTextureData(handle);
	return data ? data->type_ : TextureType::Texture2D;
}

/// @brief テクスチャデータを取得する
/// @param handle 
/// @return 
Detail::TextureData* Detail::TextureStore::GetTextureData(TextureHandle handle) const
{
	// ハンドルが有効かチェック
	if (!handle.IsValid() || handle.index >= slots_.size()) return nullptr;

	// スロットの状態を確認
	const Slot& slot = slots_[handle.index];
	if (!slot.inUse || slot.generation != handle.generation) return nullptr;

	// スロットが使用中で、世代番号が一致する場合はテクスチャデータを返す
	return slot.data.get();
}

/// @brief ハンドルのインデックスを取得する
/// @param index 
/// @return 
Detail::TextureHandle Detail::TextureStore::GetHandleByIndex(uint32_t index) const
{
	// インデックスが範囲外か、スロットが使用中でない場合は無効なハンドルを返す
	if (index >= slots_.size() || !slots_[index].inUse)
		return TextureHandle::Invalid();

	// スロットが使用中であれば、世代番号を含めてハンドルを返す
	return TextureHandle{ index, slots_[index].generation };
}

/// @brief テクスチャを削除する
/// @param handle 
/// @param device
/// @param heap
void Detail::TextureStore::Remove(TextureHandle handle, DXHeap* heap, uint32_t frameIndex)
{
    if (!handle.IsValid() || handle.index >= slots_.size()) return;

    Slot& slot = slots_[handle.index];
    if (slot.inUse && slot.generation == handle.generation)
    {
        if (auto engine = Engine::GetInstance())
        {
            if (auto registry = engine->GetRegistryECS())
            {
                auto* textureArray = registry->GetComponentArray<TextureComponent>();
                if (textureArray)
                {
                    for (Entity entity : textureArray->GetEntities())
                    {
                        auto texComp = registry->GetComponent<TextureComponent>(entity);
                        if (texComp && texComp->handle == handle)
                        {
                            texComp->handle = defaultTextureHandle_;
                        }
                    }
                }
            }
        }

        // 未ロード状態でもパスマップから確実に削除する
        if (!slot.filePath.empty())
        {
            pathToHandleMap_.erase(NormalizePath(slot.filePath));
        }

        // 実データが存在する場合のみハッシュ解除と遅延破棄を行う
        if (slot.data)
        {
            auto hashIt = hashToHandleMap_.find(slot.data->hash);
            if (hashIt != hashToHandleMap_.end() && hashIt->second == handle)
            {
                hashToHandleMap_.erase(hashIt);
            }

            deferredDeletionQueue_.push({ std::move(slot.data), heap, frameIndex });
        }

        slot.inUse = false;
        slot.isLoaded = false;
        slot.filePath.clear();
        slot.generation++;
        freeSlots_.push(handle.index);
    }
}

/// @brief 中間リソースを解放する
void Detail::TextureStore::ReleaseIntermediateResources()
{
	// 残りフレーム数を減らし、0になったものだけをリストから削除する
	pendingUploadResources_.erase(
		std::remove_if(pendingUploadResources_.begin(), pendingUploadResources_.end(),
			[](auto& item) {
				item.second--;
				return item.second == 0;
			}),
		pendingUploadResources_.end()
	);
}

/// @brief 破棄を遅延処理する
/// @param maxBufferCount 
/// @param frameIndex 
void Detail::TextureStore::ProcessDeferredDeletions(uint32_t maxBufferCount, uint32_t frameIndex)
{
	while (!deferredDeletionQueue_.empty())
	{
		// キュー先頭の破棄要求フレームを取得
		uint32_t requestedFrame = deferredDeletionQueue_.front().requestedFrameIndex;

		// 破棄要求からGPUが十分に処理を進めたか判定
		if (frameIndex - requestedFrame >= maxBufferCount)
		{
			auto& item = deferredDeletionQueue_.front();

			// SRVハンドルを解放
			if (item.heap && item.data)
			{
                item.heap->FreeSrvDescriptorHandle(item.data->srvHandle);

                // ヒープ領域を解放する前に、確実にリソースオブジェクトを破棄する
                item.data->resource.Reset();

                // テクスチャの破棄時にアロケータのメモリを解放
                if (item.data->allocation.IsValid())
                {
                    allocator_->Free(item.data->allocation);
                }
			}

			// キューからポップすることでリソースが安全に解放される
			deferredDeletionQueue_.pop();
		}
		else
		{
			// 先頭要素がまだ破棄できないならループを抜ける
			break;
		}
	}
}

/// @brief ファイルのハッシュ値を計算する
/// @param filePath
/// @return
uint64_t Detail::TextureStore::ComputeFileHash(const std::string& filePath) const
{
	std::ifstream file(filePath, std::ios::binary);
	if (!file) return 0;

	uint64_t hash = 14695981039346656037ULL; // FNV-1a初期値
	char buffer[4096];
	while (file.read(buffer, sizeof(buffer))) 
	{
		std::streamsize bytes = file.gcount();
		for (std::streamsize i = 0; i < bytes; ++i)
		{
			hash ^= static_cast<uint8_t>(buffer[i]);
			hash *= 1099511628211ULL;
		}
	}

	// 残りの端数分
	std::streamsize bytes = file.gcount();
	for (std::streamsize i = 0; i < bytes; ++i) {
		hash ^= static_cast<uint8_t>(buffer[i]);
		hash *= 1099511628211ULL;
	}

	return hash;
}

/// @brief DDSに変換する
/// @param sourcePath 
/// @param destDir 
/// @param outFileName
/// @return 
bool Detail::TextureStore::ConvertToDDS(const std::string& sourcePath, const std::string& destDir, const std::string& outFileName) const
{
	auto engine = Engine::GetInstance();

	std::filesystem::path texconvPath = std::filesystem::absolute(kTexConvDir);
	std::filesystem::path src = std::filesystem::absolute(sourcePath);
	std::filesystem::path dest = std::filesystem::absolute(destDir);

	// パスの正規化（余計な . や .. を整理）
	dest = dest.lexically_normal();

	if (!std::filesystem::exists(texconvPath)) {
		if (engine) engine->Log(LogLevel::Error, "texconv.exeが見つかりません : " + texconvPath.string());
		return false;
	}
	if (!std::filesystem::exists(src)) return false;

	if (!std::filesystem::exists(dest)) {
		std::filesystem::create_directories(dest);
	}

	// ★重要: パスの末尾が \ や / の場合、" で囲んだ際に \" となり引数が壊れるため削除する
	std::string destStr = dest.string();
	if (!destStr.empty() && (destStr.back() == '\\' || destStr.back() == '/')) {
		destStr.pop_back();
	}

	// CreateProcess用のコマンド構築（std::system用の外側の余分な引用符を外す）
	std::string command = "\"" + texconvPath.string() + "\" " + kTexConvArgs + " -o \"" + destStr + "\" \"" + src.string() + "\"";

	if (engine) engine->Log(LogLevel::Info, "実行コマンド: " + command);

	// CreateProcessは引数文字列を書き換える可能性があるため、変更可能なバッファを用意
	std::vector<char> cmdBuffer(command.begin(), command.end());
	cmdBuffer.push_back('\0');

	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	ZeroMemory(&si, sizeof(si));
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESHOWWINDOW;
	si.wShowWindow = SW_HIDE; // ウィンドウを非表示
	ZeroMemory(&pi, sizeof(pi));

	// CreateProcessで外部プロセスを起動
	if (CreateProcessA(nullptr, cmdBuffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
	{
		// プロセスの終了を待機
		WaitForSingleObject(pi.hProcess, INFINITE);

		// 終了コードを取得
		DWORD exitCode;
		GetExitCodeProcess(pi.hProcess, &exitCode);

		// ハンドルを閉じる
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);

		if (exitCode != 0)
		{
			if (engine) engine->Log(LogLevel::Error, "DDS変換コマンドが失敗しました。終了コード: " + std::to_string(exitCode));
			return false;
		}
	}
	else
	{
		if (engine) engine->Log(LogLevel::Error, "DDS変換プロセスの起動に失敗しました。");
		return false;
	}

	// 出力ファイルの確認とリネーム
	std::filesystem::path originalOutPath = dest / src.filename();
	originalOutPath.replace_extension(".dds");

	std::filesystem::path finalOutPath = dest / outFileName;

	if (std::filesystem::exists(originalOutPath)) {
		if (std::filesystem::exists(finalOutPath)) {
			std::filesystem::remove(finalOutPath);
		}
		std::filesystem::rename(originalOutPath, finalOutPath);
		return true;
	}

	if (engine) engine->Log(LogLevel::Error, "変換後のDDSファイルが見つかりません: " + originalOutPath.string());
	return false;
}
