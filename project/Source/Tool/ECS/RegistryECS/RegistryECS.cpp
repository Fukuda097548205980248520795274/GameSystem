#include "RegistryECS.hpp"
#include "../ComponentECS/ComponentECS.hpp"

/// @brief エンティティを作成する
/// @return 
Entity Detail::RegistryECS::CreateEntity()
{
	Entity id;

	// 削除されて再利用可能なIDがあればそれを使用する
	if (!availableEntities_.empty())
	{
		id = availableEntities_.front();
		availableEntities_.pop();
	}
	else
	{
		// 再利用可能なIDがなければ新しいIDを割り当てる
		id = nextEntityId_++;
	}

	activeEntities_.push_back(id);
	return id;
}

/// @brief エンティティを破棄する
/// @param entity 
void Detail::RegistryECS::DestroyEntity(Entity entity)
{
	// 階層構造を持つエンティティの場合、子エンティティも再帰的に削除する
	if (HasComponent<HierarchyComponent>(entity))
	{
		auto hierarchy = GetComponent<HierarchyComponent>(entity);
		if (hierarchy)
		{
            // 子エンティティのコピーを作成してから削除する（再帰的に削除するため）
            std::vector<Entity> childrenCopy = hierarchy->children;
            for (Entity child : childrenCopy)
            {
                DestroyEntity(child);
            }

			// 親エンティティの子リストから削除する
			if (hierarchy->parent != kNullEntity && HasComponent<HierarchyComponent>(hierarchy->parent))
			{
				auto parentHierarchy = GetComponent<HierarchyComponent>(hierarchy->parent);
				if (parentHierarchy)
				{
					auto it = std::find(parentHierarchy->children.begin(), parentHierarchy->children.end(), entity);
					if (it != parentHierarchy->children.end())
					{
						parentHierarchy->children.erase(it);
					}
				}
			}
		}
	}

    // ジョイントの階層構造を持つエンティティの場合、子エンティティも再帰的に削除する
    if (HasComponent<JointHierarchyComponent>(entity))
    {
        auto hierarchy = GetComponent<JointHierarchyComponent>(entity);
        if (hierarchy)
        {
            // 子エンティティも再帰的に削除
            for (Entity child : hierarchy->children)
            {
                DestroyEntity(child);
            }

            // 親エンティティの子リストから削除する
            if (hierarchy->parent != kNullEntity && HasComponent<JointHierarchyComponent>(hierarchy->parent))
            {
                auto parentHierarchy = GetComponent<JointHierarchyComponent>(hierarchy->parent);
                if (parentHierarchy)
                {
                    auto it = std::find(parentHierarchy->children.begin(), parentHierarchy->children.end(), entity);
                    if (it != parentHierarchy->children.end())
                    {
                        parentHierarchy->children.erase(it);
                    }
                }
            }
        }
    }

	// すべてのコンポーネント配列からエンティティを削除する
	for (auto& [type, array] : componentArrays_)
	{
		array->RemoveEntity(entity);
	}

	// 有効なエンティティの一覧からエンティティを削除する
	auto it = std::find(activeEntities_.begin(), activeEntities_.end(), entity);
	if (it != activeEntities_.end())
	{
		activeEntities_.erase(it);

		// 削除したエンティティのIDを再利用キューに追加する
		availableEntities_.push(entity);
	}
}

/// @brief ECSレジストリを複製する
/// @return 
std::unique_ptr<Detail::RegistryECS> Detail::RegistryECS::Clone() const
{
	auto cloned = std::make_unique<RegistryECS>();

	// エンティティ管理用IDの複製
	cloned->nextEntityId_ = nextEntityId_;
	cloned->activeEntities_ = activeEntities_;
	cloned->availableEntities_ = availableEntities_;

	// コンポーネント配列の複製
	for (const auto& [typeIndex, componentArray] : componentArrays_)
	{
		if (componentArray)
		{
			cloned->componentArrays_[typeIndex] = componentArray->Clone();
		}
	}

	return cloned;
}

/// @brief クリア
void Detail::RegistryECS::Clear()
{
    nextEntityId_ = 0;
	activeEntities_.clear();
    availableEntities_ = std::queue<Entity>();

    // コンポーネント配列のデータのみをクリアする
    for (auto& [type, array] : componentArrays_)
    {
        if (array)
        {
            array->Clear();
        }
    }
}

/// @brief コンポーネントをコピーする
/// @param source 
/// @param target 
void Detail::RegistryECS::CopyComponents(Entity source, Entity target)
{
    // 登録されている全てのコンポーネント配列を巡回する
    for (auto& [type, array] : componentArrays_)
    {
        if (array)
        {
            // 動的に型を解決しながらコピー処理を実行
            array->CopyEntity(source, target);
        }
    }
}
