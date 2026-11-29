#include "BehaviorTreeFileManager.hpp"
#include <json.hpp>
#include <fstream>

using json = nlohmann::json;

/// @brief ツリー構造をファイルに保存する
/// @param fileName 
/// @param nodes 
/// @param links 
void BehaviorTreeFileManager::SaveTree(const std::string& fileName, const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links)
{
    json root;

    // ノードの保存
    for (const auto& node : nodes)
    {
        json n;
        n["id"] = node.id;
        n["type"] = node.type;
        n["pos"] = { node.pos.x, node.pos.y };
        n["input_pin"] = node.inputPinId;
        n["output_pin"] = node.outputPinId;
        n["name"] = node.name;
        n["is_collapsed"] = node.isCollapsed;

        if (node.type == EditorNodeType::Condition || node.type == EditorNodeType::Action)
        {
            n["script_method_name"] = (node.type == EditorNodeType::Condition) ? node.scriptMethodName : node.scriptMethodName;

        }
        else if (node.type == EditorNodeType::UtilitySelector)
        {
            n["utility_method_name"] = node.utilityMethodName;
        }
        else if (node.type == EditorNodeType::WeightedRandomSelector)
        {
            for (auto& [childId, weight] : node.childWeightMap)
            {
                n["child_weight_map"][std::to_string(childId)] = weight;
            }
        }
        else if (node.type == EditorNodeType::SubTree)
        {
            n["sub_tree_file_name"] = node.subTreeFileName;
        }

        root["nodes"].push_back(n);
    }

    // リンクの保存
    for (const auto& link : links)
    {
        json l;
        l["id"] = link.id;
        l["start"] = link.startPinId;
        l["end"] = link.endPinId;
        l["start_node"] = link.startNodeId;
        l["end_node"] = link.endNodeId;
        root["links"].push_back(l);
    }

    // ファイルパスの構築
    std::string filePath = kAssetsDirectory + fileName + ".json";
    std::ofstream ofs(filePath);
    if (ofs.is_open())
    {
        // JSONを整形して保存
        ofs << root.dump(4);
    }
}

/// @brief ファイルからツリー構造を読み込む
/// @param fileName 
/// @param outNodes 
/// @param outLinks 
void BehaviorTreeFileManager::LoadTree(const std::string& fileName, std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks)
{
    // ファイルパスの構築
    std::string filePath = kAssetsDirectory + fileName + ".json";
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) return;

    // JSONの読み込み
    json root;
    ifs >> root;

    // 読み込む前に出力用のコンテナをクリア
    outNodes.clear();
    outLinks.clear();

    // ノードの読み込み
    if (root.contains("nodes"))
    {
        for (auto& n : root["nodes"])
        {
            EditorNode node;
            node.id = n["id"];
            node.type = n["type"];
            node.pos.x = n["pos"][0];
            node.pos.y = n["pos"][1];
            node.inputPinId = n["input_pin"];
            node.outputPinId = n["output_pin"];
            std::string nodeName = n.value("name", "");
            strncpy_s(node.name, nodeName.c_str(), sizeof(node.name) - 1);
            node.isCollapsed = n.value("is_collapsed", false);
            node.needSetPos = true; // 読み込んだノードは位置をImNodesに反映する必要があるのでフラグを立てる

            // ActionノードとConditionノードの場合はスクリプトメソッド名を読み込む
            if (n.contains("scriptMethodName"))
            {
                node.scriptMethodName = n["scriptMethodName"].get<std::string>();
            }
            if (n.contains("utilityMethodName"))
            {
                node.utilityMethodName = n["utilityMethodName"].get<std::string>();
            }

            // nodeの復元部分に追加
            if (node.type == EditorNodeType::WeightedRandomSelector)
            {
                // WeightedRandomSelectorの場合は子ノードとその重みのマッピングを読み込む
                if (n.contains("child_weight_map") && n["child_weight_map"].is_object())
                {
                    for (const auto& [key, value] : n["child_weight_map"].items())
                    {
                        int childId = std::stoi(key);
                        float weight = value.get<float>();
                        node.childWeightMap[childId] = weight;
                    }
                }
            }
            else if (node.type == EditorNodeType::SubTree)
            {
                // サブツリーノードの場合はサブツリーファイル名を読み込む
                std::string subFileName = n.value("sub_tree_file_name", "");
                strncpy_s(node.subTreeFileName, subFileName.c_str(), sizeof(node.subTreeFileName) - 1);
            }

            outNodes.push_back(node);
        }
    }

    // リンクの読み込み
    if (root.contains("links"))
    {
        for (auto& l : root["links"])
        {
            EditorLink link;
            link.id = l["id"];
            link.startPinId = l["start"];
            link.endPinId = l["end"];
            link.startNodeId = l.value("start_node", -1); // デフォルト値を-1に設定
            link.endNodeId = l.value("end_node", -1); // デフォルト値を-1に設定
            outLinks.push_back(link);
        }
    }
}
