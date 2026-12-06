#pragma once
#include "../ComboTreeData/ComboTreeData.hpp"
#include <json.hpp>

/// @brief json形式にシリアライズする
/// @param registry 
/// @param btName 
/// @return 
bool ToJson(const std::vector<ComboEditorNode>& nodes, const std::vector<ComboEditorLink>& links, const std::string& btName = "Scene");

/// @brief jsonファイルからロードする
/// @param registry 
/// @param btName 
/// @return 
bool LoadJson(std::vector<ComboEditorNode>& outNodes, std::vector<ComboEditorLink>& outLinks, const std::string& btName = "Scene");

/// @brief バイナリファイルからロードする
/// @param registry 
/// @param btName 
/// @return 
bool LoadBin(std::vector<ComboEditorNode>& outNodes, std::vector<ComboEditorLink>& outLinks, const std::string& btName = "Scene");

/// @brief jsonデータからのエンティティ／コンポーネント再構築処理
/// @param registry 
/// @param rootJson 
/// @return 
bool Deserialize(std::vector<ComboEditorNode>& outNodes, std::vector<ComboEditorLink>& outLinks, const nlohmann::json& rootJson);
