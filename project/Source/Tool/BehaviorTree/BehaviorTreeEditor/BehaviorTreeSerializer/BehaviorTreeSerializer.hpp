#pragma once
#include "../BehaviorTreeData/BehaviorTreeData.hpp"
#include <json.hpp>

/// @brief json形式にシリアライズする
/// @param registry 
/// @param btName 
/// @return 
bool ToJson(const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links, const std::string& btName = "Scene");

/// @brief jsonファイルからロードする
/// @param registry 
/// @param btName 
/// @return 
bool LoadJson(std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks, const std::string& btName = "Scene");

/// @brief バイナリファイルからロードする
/// @param registry 
/// @param btName 
/// @return 
bool LoadBin(std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks, const std::string& btName = "Scene");

/// @brief jsonデータからのエンティティ／コンポーネント再構築処理
/// @param registry 
/// @param rootJson 
/// @return 
bool Deserialize(std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks, const nlohmann::json& rootJson);
