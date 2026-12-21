#pragma once
#include <vector>
#include <cstdint>
#include <cassert>
#include <functional>
#include <memory>

// @brief エンティティの型
using Entity = uint32_t;

// @brief 無効なエンティティの定数
constexpr Entity kNullEntity = UINT32_MAX;

/// @brief コンポーネント配列のインターフェース
class IComponentArray
{
public:

    // 仮想デストラクタ
    virtual ~IComponentArray() = default;

    /// @brief エンティティが削除されたときに呼ばれるコールバック
    /// @param entity 
    virtual void RemoveCallback(Entity entity) = 0;

	/// @brief エンティティを削除する
	/// @param entity 
	virtual void RemoveEntity(Entity entity) = 0;

	/// @brief コンポーネント配列を複製する
	/// @return 
	virtual std::unique_ptr<IComponentArray> Clone() const = 0;

    /// @brief クリア
    virtual void Clear() = 0;

    /// @brief コンポーネントをコピーする
    /// @param source 
    /// @param target 
    virtual void CopyEntity(Entity source, Entity target) = 0;
};

/// @brief コンポーネント配列
/// @tparam T 
template<typename T>
class ComponentArray : public IComponentArray
{
public:

	// エンティティが削除されたときに呼ばれるコールバックの型
	using OnRemoveCallback = std::function<void(Entity, T&)>;


public:

	/// @brief コンポーネントを追加する
	/// @param entity 
	/// @param component 
	void Insert(Entity entity, T component)
	{
        // エンティティがすでに存在する場合は、コンポーネントを更新する
        if (Has(entity))
        {
            dense_[sparse_[entity]] = std::move(component);
            return;
        }

        if (entity >= sparse_.size())
            sparse_.resize(entity + 1, kNullEntity);

        // インデックスを取得し、スパース配列にエンティティを登録する
        size_t index = dense_.size();
        sparse_[entity] = static_cast<uint32_t>(index);
        denseToEntity_.push_back(entity);
        dense_.push_back(std::move(component));
	}

	/// @brief エンティティを削除する
	/// @param entity 
	void RemoveEntity(Entity entity) override
	{
		// エンティティが存在しない場合は何もしない
		if (!Has(entity)) return;

		// 削除前にコールバックを呼び出す
        if (onRemoveCallback_)
        {
            onRemoveCallback_(entity, Get(entity));
        }

		uint32_t indexOfRemoved = sparse_[entity];
		uint32_t indexOfLast = static_cast<uint32_t>(dense_.size() - 1);

		// 末尾の要素を削除位置に移動
		dense_[indexOfRemoved] = std::move(dense_[indexOfLast]);
		Entity entityOfLast = denseToEntity_[indexOfLast];
		denseToEntity_[indexOfRemoved] = entityOfLast;
		sparse_[entityOfLast] = indexOfRemoved;

		// 末尾の要素を削除
		dense_.pop_back();
		denseToEntity_.pop_back();
		sparse_[entity] = kNullEntity;
	}

	/// @brief コンポーネントを取得する
	/// @param entity 
	/// @return 
	T& Get(Entity entity)
	{
		assert(Has(entity));
		return dense_[sparse_[entity]];
	}

	/// @brief エンティティが存在するか確認する
	/// @param entity 
	/// @return 
	bool Has(Entity entity) const
	{
		return entity < sparse_.size() && sparse_[entity] != kNullEntity;
	}

	/// @brief データを取得する
	/// @return 
	std::vector<T>& GetData() { return dense_; }

	/// @brief エンティティを取得する
	/// @return 
	const std::vector<Entity>& GetEntities() const { return denseToEntity_; }

	/// @brief エンティティが削除されたときに呼ばれるコールバックを設定する
	/// @param callback 
	void SetOnRemoveCallback(OnRemoveCallback callback) { onRemoveCallback_ = callback; }

    /// @brief エンティティが削除されたときに呼ばれるコールバック
    /// @param entity 
    void RemoveCallback(Entity entity) override
    {
        if (onRemoveCallback_)
        {
            onRemoveCallback_(entity, Get(entity));
        }
    }

	/// @brief コンポーネント配列を複製する
	/// @return 
	std::unique_ptr<IComponentArray> Clone() const override
	{
        // 新しいコンポーネント配列を作成し、データをコピーする
        auto cloned = std::make_unique<ComponentArray<T>>();
        cloned->dense_ = dense_;
        cloned->denseToEntity_ = denseToEntity_;
        cloned->sparse_ = sparse_;

        // コールバックはコピー元と同じものを保持させる場合：
        cloned->onRemoveCallback_ = onRemoveCallback_;

        // 複製後の個別処理
        cloned->PostCopyProcess();

        return cloned;
	}

    // @brief クリア
    void Clear() override
    {
        dense_.clear();
        denseToEntity_.clear();
        sparse_.clear();
    }

    /// @brief コンポーネントをコピーする
    /// @param source 
    /// @param target 
    void CopyEntity(Entity source, Entity target) override
    {
        // source エンティティが存在する場合のみコピーを行う
        if (Has(source))
        {
            Insert(target, Get(source));
        }
    }


private:

	/// @brief 複製後の個別処理
	void PostCopyProcess()
	{
		
	}


private:

	// エンティティに対応するコンポーネントを保持する配列
	std::vector<T> dense_;
	
	// エンティティのインデックスを保持する配列
	std::vector<Entity> denseToEntity_;

	// スパース配列
	std::vector<uint32_t> sparse_;

	// エンティティが削除されたときに呼ばれるコールバック
	OnRemoveCallback onRemoveCallback_ = nullptr;
};
