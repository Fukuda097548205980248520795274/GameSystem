#include "ComboTreeSerializer.hpp"
#include <fstream>

/// @brief json形式にシリアライズする
/// @param registry 
/// @param btName 
/// @return 
bool ToJson(const std::vector<ComboEditorNode>& nodes, const std::vector<ComboEditorLink>& links, const std::string& btName)
{
    nlohmann::json rootJson;
    rootJson["nodes"] = nlohmann::json::array();
    rootJson["links"] = nlohmann::json::array();

    // ノードの保存
    for (const auto& node : nodes)
    {
        nlohmann::json n;
        n["id"] = node.id;
        n["pos"] = { node.pos.x, node.pos.y };
        n["input_pin"] = node.inputPinId;
        n["action_name"] = node.actionName;
        n["node_name"] = node.nodeName;

        // 分岐（出力ピン）リストの保存
        nlohmann::json branchesJson = nlohmann::json::array();
        for (const auto& branch : node.branches)
        {
            nlohmann::json b;
            b["pin_id"] = branch.pinId;
            b["label"] = branch.label;
            b["match_mode"] = static_cast<int>(branch.matchMode);
            b["priority"] = branch.priority;

            nlohmann::json condsJson = nlohmann::json::array();
            for (const auto& cond : branch.conditions)
            {
                nlohmann::json c;
                c["method_name"] = cond.methodName;
                c["invert"] = cond.invert;
                condsJson.push_back(c);
            }
            b["conditions"] = condsJson;

            branchesJson.push_back(b);
        }
        n["branches"] = branchesJson;

        rootJson["nodes"].push_back(n);
    }

    // リンクの保存
    for (const auto& link : links)
    {
        nlohmann::json l;
        l["id"] = link.id;
        l["start"] = link.startPinId;
        l["end"] = link.endPinId;

        rootJson["links"].push_back(l);
    }

    // 保存先ディレクトリの作成確認
    std::filesystem::create_directories("./Assets/Data/ComboTree");
    std::filesystem::create_directories("./Cooked/Data/ComboTree");

    // JSONファイルとして保存
    std::string jsonPath = "./Assets/Data/ComboTree/" + btName + ".json";
    std::ofstream jsonFile(jsonPath);
    if (jsonFile.is_open())
    {
        jsonFile << rootJson.dump(4);
        jsonFile.close();
    }

    // バイナリファイルとして保存
    std::string binPath = "./Cooked/Data/ComboTree/" + btName + ".bin";
    std::ofstream binFile(binPath, std::ios::binary);
    if (binFile.is_open())
    {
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
bool LoadJson(std::vector<ComboEditorNode>& outNodes, std::vector<ComboEditorLink>& outLinks, const std::string& btName)
{
    // jsonファイルのパスを作成
    std::string jsonPath = "./Assets/Data/ComboTree/" + btName + ".json";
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
        std::filesystem::create_directories("./Cooked/Data/ComboTree");

        // バイナリファイルとして保存
        std::string binPath = "./Cooked/Data/ComboTree/" + btName + ".bin";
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
bool LoadBin(std::vector<ComboEditorNode>& outNodes, std::vector<ComboEditorLink>& outLinks, const std::string& btName)
{
    // バイナリファイルのパスを作成
    std::string binPath = "./Cooked/Data/ComboTree/" + btName + ".bin";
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
bool Deserialize(std::vector<ComboEditorNode>& outNodes, std::vector<ComboEditorLink>& outLinks, const nlohmann::json& rootJson)
{
    outNodes.clear();
    outLinks.clear();

    if (!rootJson.contains("nodes") && !rootJson.contains("links")) return false;

    // ノードの読み込み
    if (rootJson.contains("nodes"))
    {
        for (const auto& n : rootJson["nodes"])
        {
            ComboEditorNode node;
            node.id = n.value("id", 0);
            if (n.contains("pos") && n["pos"].is_array() && n["pos"].size() >= 2)
            {
                node.pos.x = n["pos"][0];
                node.pos.y = n["pos"][1];
            }
            node.inputPinId = n.value("input_pin", 0);
            node.actionName = n.value("action_name", "");
            node.nodeName = n.value("node_name", "");

            // 分岐（出力ピン）リストの読み込み
            if (n.contains("branches") && n["branches"].is_array())
            {
                for (const auto& b : n["branches"])
                {
                    ComboEditorBranch branch;
                    branch.pinId = b.value("pin_id", 0);
                    branch.label = b.value("label", "");
                    branch.matchMode = static_cast<ConditionMatchMode>(b.value("match_mode", static_cast<int>(ConditionMatchMode::All)));
                    branch.priority = b.value("priority", 0);

                    if (b.contains("conditions") && b["conditions"].is_array())
                    {
                        for (const auto& c : b["conditions"])
                        {
                            ComboCondition cond;
                            cond.methodName = c.value("method_name", "");
                            cond.invert = c.value("invert", false);
                            branch.conditions.push_back(std::move(cond));
                        }
                    }

                    node.branches.push_back(std::move(branch));
                }
            }

            outNodes.push_back(std::move(node));
        }
    }

    // リンクの読み込み
    if (rootJson.contains("links"))
    {
        for (const auto& l : rootJson["links"])
        {
            ComboEditorLink link;
            link.id = l.value("id", 0);
            link.startPinId = l.value("start", 0);
            link.endPinId = l.value("end", 0);

            outLinks.push_back(link);
        }
    }

    return true;
}
