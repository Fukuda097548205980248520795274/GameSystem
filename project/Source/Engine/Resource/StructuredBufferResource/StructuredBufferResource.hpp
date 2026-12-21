#pragma once
#include "IStructuredBufferResource.hpp"

namespace Detail
{
	/// @brief 構造化バッファリソース
	/// @tparam T 
	template<typename T>
	class StructuredBufferResource : public IStructuredBufferResource
	{
	public:

		/// @brief コンストラクタ
		/// @param device 
		/// @param heap 
		/// @param num 
		/// @param frameIndex 
		StructuredBufferResource(BufferAllocator* allocator, ID3D12Device* device, DXHeap* heap, UINT num, uint32_t frameIndex) { Initialize(allocator, device, heap, num, frameIndex); }

		/// @brief デストラクタ
		~StructuredBufferResource();

		/// @brief リサイズ
		/// @param device 
		/// @param num 
		void Resize(BufferAllocator* allocator, ID3D12Device* device, UINT num) override;

		/// @brief データを取得する
		/// @param frameIndex 
		/// @return 
        T* GetData(uint32_t frameIndex) { return static_cast<T*>(regions_[frameIndex].cpuAddress); }


	private:

		/// @brief 初期化
		/// @param device 
		/// @param heap 
		/// @param num 
		/// @param frameIndex
		void Initialize(BufferAllocator* allocator, ID3D12Device* device, DXHeap* heap, UINT num, uint32_t frameIndex);
	};
}

/// @brief デストラクタ
template <typename T>
Detail::StructuredBufferResource<T>::~StructuredBufferResource()
{
    // ヒープからSRVハンドルを解放する
    if (heap_)
    {
        for (int i = 0; i < handle_.size(); ++i)
        {
            heap_->FreeSrvDescriptorHandle(handle_[i]);
        }
    }

    // サブアロケータからメモリを解放する
    if (allocator_)
    {
        for (auto& region : regions_)
        {
            allocator_->Free(region);
        }
    }
}

/// @brief 初期化
/// @param device 
/// @param heap 
/// @param num 
/// @param log 
/// @param frameIndex
template <typename T>
void Detail::StructuredBufferResource<T>::Initialize(BufferAllocator* allocator, ID3D12Device* device, DXHeap* heap, UINT num, uint32_t frameIndex)
{
    assert(allocator);
    assert(device);
    assert(heap);
    assert(num > 0);

    allocator_ = allocator;
    heap_ = heap;
    maxBufferCount_ = std::max(maxBufferCount_, frameIndex);

    // サブアロケータからメモリを確保する
    regions_.resize(maxBufferCount_);
    handle_.resize(maxBufferCount_);

    // メモリ確保のサイズを計算する
    InitializeStates(maxBufferCount_, D3D12_RESOURCE_STATE_GENERIC_READ);

    // リサイズ前の要素数を保持する
    oldSize_ = num;

    // メモリ確保のサイズを計算する
    uint64_t size = sizeof(T) * num;

    for (uint32_t i = 0; i < maxBufferCount_; ++i)
    {
        // SRVのFirstElement制約のため、sizeof(T)でアライメントする
        regions_[i] = allocator_->Allocate(size, sizeof(T));

        // SRVの設定
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
        srvDesc.Format = DXGI_FORMAT_UNKNOWN;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;

        // サブアロケーションのオフセットから、何要素目から開始するかを計算
        srvDesc.Buffer.FirstElement = regions_[i].allocation.offset / sizeof(T);
        srvDesc.Buffer.NumElements = num;
        srvDesc.Buffer.StructureByteStride = sizeof(T);

        // ビューの生成
        handle_[i] = heap->GetSrvDescriptorHandle();
        device->CreateShaderResourceView(regions_[i].parentBuffer->GetResource(), &srvDesc, handle_[i].cpuHandle);
    }
}

/// @brief リサイズ
/// @param device 
/// @param num 
template<typename T>
void Detail::StructuredBufferResource<T>::Resize(BufferAllocator* allocator, ID3D12Device* device, UINT num)
{
    assert(allocator);
    assert(device);
    assert(num > 0);
    assert(num <= static_cast<UINT>(std::numeric_limits<int32_t>::max()));

    // maxBufferCount_ はフレームバッファ数に合わせる
    if (regions_.size() < maxBufferCount_ || handle_.size() < maxBufferCount_)
    {
        return;
    }

    // 過去の要素数とアロケータが同じ場合はリサイズ不要
    const uint32_t oldCount = (oldSize_ > 0) ? static_cast<uint32_t>(oldSize_) : 0;
    if (oldCount == num && allocator_ == allocator)
    {
        return;
    }

    // 新しいサイズを計算
    const uint64_t newSize = static_cast<uint64_t>(sizeof(T)) * static_cast<uint64_t>(num);

    // 先に全フレーム分の新領域を確保する（失敗時に既存バッファを壊さないため）
    std::vector<SubAllocatedRegion> newRegions(maxBufferCount_);
    for (uint32_t i = 0; i < maxBufferCount_; ++i)
    {
        newRegions[i] = allocator->Allocate(newSize, sizeof(T));
        if (!newRegions[i].IsValid() || !newRegions[i].parentBuffer)
        {
            for (uint32_t j = 0; j < i; ++j)
            {
                allocator->Free(newRegions[j]);
            }
            if (newRegions[i].IsValid())
            {
                allocator->Free(newRegions[i]);
            }
            return;
        }
        assert(newRegions[i].allocation.offset % sizeof(T) == 0);
    }

    // データコピー・拡張部分のゼロクリア・旧領域解放・SRV更新
    const uint32_t copyCount = std::min(oldCount, static_cast<uint32_t>(num));
    for (uint32_t i = 0; i < maxBufferCount_; ++i)
    {
        // 縮小時は num 要素分だけコピーしてオーバーフローを防ぐ
        if (copyCount > 0 && regions_[i].IsValid() && regions_[i].cpuAddress && newRegions[i].cpuAddress)
        {
            std::memcpy(newRegions[i].cpuAddress, regions_[i].cpuAddress, static_cast<size_t>(copyCount) * sizeof(T));
        }

        // 拡張した末尾領域をゼロクリア
        if (num > copyCount && newRegions[i].cpuAddress)
        {
            auto* dst = static_cast<uint8_t*>(newRegions[i].cpuAddress) + static_cast<size_t>(copyCount) * sizeof(T);
            std::memset(dst, 0, static_cast<size_t>(num - copyCount) * sizeof(T));
        }

        // 旧領域は元の allocator_ に返却
        if (regions_[i].IsValid() && allocator_)
        {
            allocator_->Free(regions_[i]);
        }

        regions_[i] = newRegions[i];
        SetState(i, D3D12_RESOURCE_STATE_GENERIC_READ);

        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
        srvDesc.Format = DXGI_FORMAT_UNKNOWN;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;
        srvDesc.Buffer.FirstElement = regions_[i].allocation.offset / sizeof(T);
        srvDesc.Buffer.NumElements = num;
        srvDesc.Buffer.StructureByteStride = sizeof(T);

        device->CreateShaderResourceView(regions_[i].parentBuffer->GetResource(), &srvDesc, handle_[i].cpuHandle);
    }

    allocator_ = allocator;
    oldSize_ = static_cast<int32_t>(num);
}
