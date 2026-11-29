#pragma once
#include "../BehaviorTreeData/BehaviorTreeData.hpp"
#include <string>
#include <vector>

class BehaviorTreeFileManager
{
public:

    /// @brief コンストラクタ
    /// @param folderName 
    BehaviorTreeFileManager() = default;

    /// @brief ツリー構造をファイルに保存する
    /// @param fileName 
    /// @param nodes 
    /// @param links 
    void SaveTree(const std::string& fileName, const std::vector<EditorNode>& nodes, const std::vector<EditorLink>& links);

    /// @brief ファイルからツリー構造を読み込む
    /// @param fileName 
    /// @param outNodes 
    /// @param outLinks 
    void LoadTree(const std::string& fileName, std::vector<EditorNode>& outNodes, std::vector<EditorLink>& outLinks);


private:

    // 保存先のフォルダ名
    const std::string kAssetsDirectory = "./Assets/Data/BehaviorTree/";

    // 出力用のディレクトリ名
    const std::string kCookedDirectory = "./Cooked/Data/BehaviorTree/";
};

