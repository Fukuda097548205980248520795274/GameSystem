#pragma once
#include <string>
#include <vector>

class BehaviorTreeProjectManager
{
public:

    /// @brief コンストラクタ
    BehaviorTreeProjectManager();

    /// @brief 保存されているツリーのファイル名一覧を返す
    /// @return 
    std::vector<std::string> GetFileList();

    /// @brief プロジェクトファイルを削除する
    /// @param fileName 
    /// @return 
    bool DeleteProjectFile(const std::string& fileName);

    /// @brief プロジェクトファイルをコピーする
    /// @param sourceFileName 
    /// @param destFileName 
    /// @return 
    bool CopyProjectFile(const std::string& sourceFileName, const std::string& destFileName);

    /// @brief プロジェクトファイルをリネームする
    /// @param oldFileName 
    /// @param newFileName 
    /// @return 
    bool RenameProjectFile(const std::string& oldFileName, const std::string& newFileName);


private:

    // 保存先のフォルダ名
    const std::string kAssetsDirectory = "./Assets/Data/BehaviorTree/";

    // 出力用のディレクトリ名
    const std::string kCookedDirectory = "./Cooked/Data/BehaviorTree/";
};

