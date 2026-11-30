#include "BehaviorTreeSerializer.hpp"
#include <fstream>

/// @brief json形式にシリアライズする
/// @param registry 
/// @param btName 
/// @return 
bool ToJson(const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links, const std::string& btName)
{
    nlohmann::json rootJson;

    // ノードの保存
    for (const auto& node : nodes)
    {
        nlohmann::json n;
        n["id"] = node.id;
        n["type"] = node.type;
        n["pos"] = { node.pos.x, node.pos.y };
        n["input_pin"] = node.inputPinId;
        n["output_pin"] = node.outputPinId;
        n["name"] = node.name;
        n["is_collapsed"] = node.isCollapsed;

        // ノードの種類に応じて追加情報を保存する
        if (node.type == EditorNodeType::Condition || node.type == EditorNodeType::Action)
        {
            n["script_method_name"] = node.scriptMethodName;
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
        else if (node.type == EditorNodeType::UtilitySelector)
        {
            // 子ノードごとのユーティリティメソッド名を保存する
            for (auto& [childId, methodName] : node.childUtilityMethodMap)
            {
                n["child_utility_method_map"][std::to_string(childId)] = methodName;
            }
        }

        rootJson["nodes"].push_back(n);
    }

    // リンクの保存
    for (const auto& link : links)
    {
        nlohmann::json l;
        l["id"] = link.id;
        l["start"] = link.startPinId;
        l["end"] = link.endPinId;
        l["start_node"] = link.startNodeId;
        l["end_node"] = link.endNodeId;

        rootJson["links"].push_back(l);
    }

    // 保存先ディレクトリの作成確認
    std::filesystem::create_directories("./Assets/Data/BehaviorTree");
    std::filesystem::create_directories("./Cooked/Data/BehaviorTree");

    // JSONファイルとして保存
    std::string jsonPath = "./Assets/Data/BehaviorTree/" + btName + ".json";
    std::ofstream jsonFile(jsonPath);
    if (jsonFile.is_open())
    {
        jsonFile << rootJson.dump(4); // インデント付きで保存
        jsonFile.close();
    }

    // バイナリファイルとして保存
    std::string binPath = "./Cooked/Data/BehaviorTree/" + btName + ".bin";
    std::ofstream binFile(binPath, std::ios::binary);
    if (binFile.is_open())
    {
        // MessagePack形式でバイナリデータ化
        std::vector<uint8_t> binaryData = nlohmann::json::to_msgpack(rootJson);
        binFile.write(reinterpret_cast<const char*>(binaryData.data()), binaryData.size());
        binFile.close();
    }

    return true;
}

/// @brief jsonファイルからロードする
/// @param registry 
/// @param btName 
/// @return 
bool LoadJson(std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks, const std::string& btName)
{
    // jsonファイルのパスを作成
    std::string jsonPath = "./Assets/Data/BehaviorTree/" + btName + ".json";
    std::ifstream jsonFile(jsonPath);
    if (!jsonFile.is_open()) return false;

    // JSONファイルを読み込む
    nlohmann::json rootJson;
    jsonFile >> rootJson;
    jsonFile.close();

    // JSONデータからエンティティ／コンポーネントを再構築する
    bool isDeserialized = Deserialize(outNodes, outLinks, rootJson);

    // jsonから読み込んだ場合は、バイナリファイルも同時に生成しておく
    if (isDeserialized)
    {
        // 保存先ディレクトリの作成確認
        std::filesystem::create_directories("./Cooked/Data/BehaviorTree");

        // バイナリファイルとして保存
        std::string binPath = "./Cooked/Data/BehaviorTree/" + btName + ".bin";
        std::ofstream binFile(binPath, std::ios::binary);
        if (binFile.is_open())
        {
            // MessagePack形式でバイナリデータ化
            std::vector<uint8_t> binaryData = nlohmann::json::to_msgpack(rootJson);
            binFile.write(reinterpret_cast<const char*>(binaryData.data()), binaryData.size());
            binFile.close();
        }
    }

    return isDeserialized;
}

/// @brief バイナリファイルからロードする
/// @param registry 
/// @param btName 
/// @return 
bool LoadBin(std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks, const std::string& btName)
{
    // バイナリファイルのパスを作成
    std::string binPath = "./Cooked/Data/BehaviorTree/" + btName + ".bin";
    std::ifstream binFile(binPath, std::ios::binary);
    if (!binFile.is_open()) return false;

    // バイナリファイルを読み込む
    std::vector<uint8_t> binaryData((std::istreambuf_iterator<char>(binFile)), std::istreambuf_iterator<char>());
    binFile.close();

    // MessagePack形式のバイナリデータをJSONに変換
    nlohmann::json rootJson = nlohmann::json::from_msgpack(binaryData);

    return Deserialize(outNodes, outLinks, rootJson);
}

/// @brief jsonデータからのエンティティ／コンポーネント再構築処理
/// @param registry 
/// @param rootJson 
/// @return 
bool Deserialize(std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks, const nlohmann::json& rootJson)
{
    // 読み込む前に出力用のコンテナをクリア
    outNodes.clear();
    outLinks.clear();

    // ノードが存在しない場合はfalseを返す
    if (!rootJson.contains("nodes") && !rootJson.contains("links")) return false;

    // ノードの読み込み
    for (auto& n : rootJson["nodes"])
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
        if (n.contains("script_method_name"))
        {
            node.scriptMethodName = n["script_method_name"].get<std::string>();
        }
        else if (n.contains("child_utility_method_map"))
        {
            // UtilitySelectorノードの場合は子ノードごとのユーティリティメソッド名を読み込む
            for (auto& [childIdStr, methodName] : n["child_utility_method_map"].items())
            {
                int childId = std::stoi(childIdStr);
                node.childUtilityMethodMap[childId] = methodName.get<std::string>();
            }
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

    // リンクの読み込み
    if (rootJson.contains("links"))
    {
        for (auto& l : rootJson["links"])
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

    return true;
}
