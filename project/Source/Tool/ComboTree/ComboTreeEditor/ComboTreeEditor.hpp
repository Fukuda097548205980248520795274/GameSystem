#pragma once
#include "ComboTreeData/ComboTreeData.hpp"
#include "ComboTreeEditorClipboard/ComboTreeEditorClipboard.hpp"
#include "ComboTreeEditorHistory/ComboTreeEditorHistory.hpp"
#include "ComboTreeProjectManager/ComboTreeProjectManager.hpp"

struct ImNodesEditorContext;

class ComboTreeEditor
{
public:

    /// @brief コンストラクタ
    ComboTreeEditor();

    /// @brief デストラクタ
    ~ComboTreeEditor();

    /// @brief ノードを追加する
    /// @param type 
    void AddNode();

    /// @brief アセットタブを描画する
    void DrawAssetTab();

    /// @brief エディタ上のノードとリンクからビヘイビアツリーを生成する
    /// @param fileName 
    /// @return 
    std::unique_ptr<ComboTree> CreateTree(const std::string& fileName, Entity entity);

    /// @brief コンボツリーファイルの一覧を取得する
    /// @return 
    std::vector<std::string> GetComboTreeFileList() { return projectManager_->GetFileList(); }

    /// @brief UI描画処理
    void DrawUI();

    /// @brief 変更があったことを通知する関数
    void HandleChange();

    /// @brief ユニークなIDを発行する関数
    /// @return 
    int GetNextId() { return currentId_++; }


    /// @brief ノードリストを取得する
    /// @return 
    std::vector<ComboEditorNode>& GetNodes() { return nodes_; }

    /// @brief リンクリストを取得する
    /// @return 
    std::vector<ComboEditorLink>& GetLinks() { return links_; }

    /// @brief 現在のユニークIDを取得する
    /// @return 
    int GetCurrentId() const { return currentId_; }


    /// @brief ノードリストを設定する
    /// @param nodes 
    void SetNodes(const std::vector<ComboEditorNode>& nodes) { nodes_ = nodes; }

    /// @brief リンクリストを設定する
    /// @param links 
    void SetLinks(const std::vector<ComboEditorLink>& links) { links_ = links; }

    /// @brief 現在のユニークIDを設定する
    /// @param currentId 
    void SetCurrentId(int currentId) { currentId_ = currentId; }


private:

    /// @brief ノードエディタを描画する
    void DrawNodeEditor();

    /// @brief プロパティパネルを描画する
    void DrawPropertyPanel();


private:

    /// @brief エディタを初期状態にリセットする
    void ClearEditor();

    /// @brief ファイルにコンボツリーを保存する
    /// @param filePath 
    void SaveToFile();

    /// @brief ファイルからコンボツリーを読み込む
    /// @param filePath 
    void LoadFromFile(const std::string& filePath);


private:

    /// @brief 指定ノードに分岐（出力ピン）を追加する
    /// @param node 
    void AddBranch(ComboEditorNode& node);

    /// @brief 指定ノードの分岐（出力ピン）と接続リンクを削除する
    /// @param node 
    /// @param branchIndex 
    void RemoveBranch(ComboEditorNode& node, size_t branchIndex);

    /// @brief リンクを削除する
    void DeleteLink();

    /// @brief 選択されているノードを削除する
    void DeleteSelectedNodes();

    /// @brief 指定されたIDのノードを取得する関数
    /// @param id 
    /// @return 
    ComboEditorNode* GetNodeById(int id);

    /// @brief ルートノードのIDを取得する関数
    /// @return 
    int FindRootNodeId() const;

    /// @brief このエディタ専用の ImNodes コンテキストを生成・設定する
    void BindEditorContext();


private:

    /// @brief プロジェクトマネージャー
    std::unique_ptr<ComboTreeProjectManager> projectManager_;

    // @brief コピー用のクリップボード管理クラス
    std::unique_ptr<ComboTreeEditorClipboard> clipboard_;

    /// @brief 履歴管理クラス
    std::unique_ptr<ComboTreeEditorHistory> history_;

    // ノード情報を保持する配列
    std::vector<ComboEditorNode> nodes_;

    // リンク情報を保持する配列
    std::vector<ComboEditorLink> links_;

    // ユニークなIDを発行するためのカウンタ
    int currentId_ = 1;

    // 現在のファイル名を保持する変数
    std::string currentFileName_{};

    // 関数候補を絞り込むスクリプトクラス名
    std::string selectedScriptPath_{};

    // スクリプトがロード済みかどうかのフラグ
    bool isScriptLoadFailed_ = false;

    // ノードをドラッグ中かどうかのフラグ
    bool isDraggingNode_ = false;

    // エディタのコンテキスト
    ImNodesEditorContext* editorContext_ = nullptr;
};

