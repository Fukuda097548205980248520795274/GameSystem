#pragma once
#include "ModelData.hpp"
#include <d3d12.h>
#include <dxgi1_6.h>
#include <queue>

namespace Detail
{
	/// @brief テクスチャ
	class TextureStore;

	/// @brief ヒープ
	class DXHeap;


	/// @brief モデルストア
	class ModelStore
	{
	public:

		/// @brief コンストラクタ
        ModelStore();

		/// @brief デストラクタ
		~ModelStore() = default;

		/// @brief 更新処理
		/// @param maxBufferCount 
		/// @param frameIndex 
		void Update(uint32_t maxBufferCount, uint32_t frameIndex);

		/// @brief 読み込み
		/// @param directory 
		/// @param fileName 
		/// @param device 
		/// @return 
		ModelHandle Load(const std::string& filePath, TextureStore* textureStore, DXHeap* heap, ID3D12Device* device, ID3D12GraphicsCommandList* commandList);

		/// @brief モデルの破棄
		/// @param handle 
		void Unload(ModelHandle handle, uint32_t frameIndex);

		/// @brief コマンドリストに登録する
		/// @param commandList 
		/// @param modelHandle 
		/// @param meshIndex 
		void Register(ID3D12GraphicsCommandList* commandList, ModelHandle handle, int32_t meshIndex);

		/// @brief モデルデータを取得する
		/// @param commandList 
		/// @param handle 
		/// @param meshIndex 
		void RegisterIndexBuffer(ID3D12GraphicsCommandList* commandList, ModelHandle handle, int32_t meshIndex);

		/// @brief モデルデータを取得する
		/// @param handle 
		/// @return 
		ModelData* GetModelData(ModelHandle handle);

		/// @brief モデルの数を取得する
		/// @return 
		size_t GetModelCount() const { return slots_.size(); }

		/// @brief インデックスでハンドルを取得する
		/// @param index 
		/// @return 
		ModelHandle GetHandleByIndex(uint32_t index) const;


        /// @brief 指定フォルダを走査してメタデータを登録する
        void ScanModelDirectory();

        /// @brief モデルのメタデータのみを登録する（実データはロードしない）
        /// @param filePath 
        /// @return 
        ModelHandle RegisterModelMetadata(const std::string& filePath);

        /// @brief 指定ハンドルのモデルが未ロードであればロードする（遅延ロード）
        /// @param handle 
        /// @param textureStore 
        /// @param heap 
        /// @param device 
        /// @param commandList 
        /// @return 
        bool EnsureLoaded(ModelHandle handle, TextureStore* textureStore, DXHeap* heap, ID3D12Device* device, ID3D12GraphicsCommandList* commandList);

        /// @brief モデルがロード済みか確認する
        /// @param handle 
        /// @return 
        bool IsLoaded(ModelHandle handle) const;

        /// @brief 指定ハンドルのモデルのファイルパスを取得する
        /// @param handle 
        /// @return 
        std::string GetFilePath(ModelHandle handle) const;


	private:

		// スロット内部情報
		struct Slot
		{
			// モデルデータ
			std::unique_ptr<ModelData> data = nullptr;

			// スロットの世代番号
			uint32_t generation = 1;

			// スロットが使用中かどうか
			bool inUse = false;

            // モデルがロード済みかどうか
            bool isLoaded = false;

            // モデルのファイルパス
            std::string filePath = "";
		};

		// データテーブル
		std::vector<Slot> slots_;

		// 空きスロットのインデックスキュー
		std::queue<uint32_t> freeSlots_;

		// キャッシュ
		std::unordered_map<std::string, ModelHandle> cache_;


	private:

		/// @brief 破棄を遅延処理する
		/// @param maxBufferCount 
		/// @param frameIndex 
		void ProcessDeferredDeletions(uint32_t maxBufferCount, uint32_t frameIndex);

		/// @brief 破棄待ちのデータ
		struct DeferredDeletionData
		{
			std::unique_ptr<ModelData> data;
			uint32_t requestedFrameIndex;
		};

		// 破棄待ちキュー
		std::queue<DeferredDeletionData> deferredDeletionQueue_;


	private:

        // モデルの格納ディレクトリ
        const std::string kModelDir = "./Assets/Model/";

		// 出力用ディレクトリ
		const std::string kCookedDir = "./Cooked/Model/";
	};
}
