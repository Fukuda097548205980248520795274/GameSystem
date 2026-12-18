#pragma once
#include "BehaviorTreeData/BehaviorTreeData.hpp"
#include "ECS/EntityECS/EntityECS.hpp"
#include "BehaviorTree/BehaviorTree.hpp"

#include <memory>
#include <unordered_set>
#include "BehaviorTreeEditorHistory/BehaviorTreeEditorHistory.hpp"
#include "BehaviorTreeEditorClipboard/BehaviorTreeEditorClipboard.hpp"
#include "BehaviorTreeProjectManager/BehaviorTreeProjectManager.hpp"

struct ImNodesEditorContext;

class BehaviorTreeEditor
{
public:

    /// @brief コンストラクタ
    BehaviorTreeEditor();

    /// @brief デストラクタ
    ~BehaviorTreeEditor();

    /// @brief セレクタノードを追加する
    void AddPersistentSelectorNode();

    /// @brief シーケンスノードを追加する
    void AddPersistentSequenceNode();

    /// @brief セレクタノードを追加する
    void AddRestartingSelectorNode();

    /// @brief シーケンスノードを追加する
    void AddRestartingSequenceNode();

    /// @brief ユーティリティセレクタノードを追加する
    void AddUtilitySelectorNode();

    /// @brief 重み付きランダムセレクタノードを追加する
    void AddWeightedRandomSelectorNode();

    /// @brief 条件ノードを追加する
    void AddConditionNode();

    /// @brief アクションノードを追加する
    void AddActionNode();

    /// @brief サブツリーノードを追加する
    void AddSubTreeNode();


    /// @brief アセットタブを描画する
    void DrawAssetTab();


    /// @brief エディタ上のノードとリンクからビヘイビアツリーを生成する
    /// @param fileName 
    /// @return 
    std::unique_ptr<BehaviorTree> CreateTree(const std::string& fileName, Entity npc);

    /// @brief ビヘイビアツリーファイルの一覧を取得する
    /// @return 
    std::vector<std::string> GetBehaviorTreeFileList() { return projectManager_.GetFileList(); }

    /// @brief UIを描画する
    void DrawUI();

    // 次のIDを取得してインクリメントする
    int GetNextId() { return currentId_++; }

    /// @brief 指定されたピンIDに対応するノードIDを取得する
    /// @param pinId 
    /// @return 
    int GetNodeIdFromPinId(int pinId) const;


    /// @brief クリップボード管理クラスを取得する
    /// @return 
    BehaviorTreeEditorClipboard* GetClipboard() { return clipboard_.get(); }

    /// @brief 履歴管理クラスを取得する
    /// @return 
    BehaviorTreeEditorHistory* GetHistory() { return history_.get(); }


    /// @brief ノードリストを取得する
    /// @return 
    std::vector<EditorNode>& GetNodes() { return nodes_; }

    /// @brief リンクリストを取得する
    /// @return 
    std::vector<EditorLink>& GetLinks() { return links_; }

    /// @brief 現在のIDを取得する
    /// @return 
    int GetCurrentId() const { return currentId_; }

    /// @brief 未保存の変更があるかどうかを取得する
    /// @return 
    bool IsDirty() const { return isDirty_; }


    /// @brief ノードリストを設定する
    /// @param nodes 
    void SetNodes(const std::vector<EditorNode>& nodes) { nodes_ = nodes; }

    /// @brief リンクリストを設定する
    /// @param links 
    void SetLinks(const std::vector<EditorLink>& links) { links_ = links; }

    /// @brief 現在のIDを設定する
    /// @param currentId 
    void SetCurrentId(int currentId) { currentId_ = currentId; }

    /// @brief 未保存の変更があるかどうかのフラグを設定する
    /// @param isDirty 
    void SetIsDirty(bool isDirty) { isDirty_ = isDirty; }


private:

    /// @brief 指定されたノードIDに対応するEditorNodeを取得する
    /// @param nodes 
    /// @param nodeId 
    /// @return 
    EditorNode GetEditorNode(const std::vector<EditorNode>& nodes, int nodeId) const;

    /// @brief 指定されたノードIDがユーティリティセレクタの子ノードかどうかを判定する
    /// @param nodeId 
    /// @return 
    bool IsChildOfUtilitySelector(int nodeId) const;

    /// @brief このエディタ専用の ImNodes コンテキストを生成・設定する
    void BindEditorContext();


private:

    /// @brief ノードテーブルを描画する
    void DrawNodeTable();

    /// @brief プロパティウィンドウを描画する
    void DrawPropertyWindow();


private:

    // ノードエディタのコンテキスト
    ImNodesEditorContext* editorContext_ = nullptr;

    /// @brief 現在編集中のツリーのファイル名
    std::string currentFileName_;

    /// @brief プロジェクトマネージャー
    BehaviorTreeProjectManager projectManager_;

    // / @brief スクリプトクラス名の絞り込み用の文字列
    std::string filterScriptClassName_ = "";


    /// @brief 履歴管理クラス
    std::unique_ptr<BehaviorTreeEditorHistory> history_ = nullptr;

    /// @brief クリップボード管理クラス
    std::unique_ptr<BehaviorTreeEditorClipboard> clipboard_ = nullptr;


private:

    // ノードの展開状態を管理するマップ（ノードIDと展開状態のペア）
    std::unordered_map<int, bool> collapsedNodes_;

    // 前のフレームで展開されていたノードのIDを保持するセット
    std::unordered_set<int> prevHiddenNodes_;


private:

    // ノードリスト
    std::vector<EditorNode> nodes_;

    // リンクリスト
    std::vector<EditorLink> links_;

    // ノードとリンクのID生成用カウンタ
    int currentId_ = 1;


    // ノードをウィンドウの中心に配置するための保留中のノードID
    int pendingCenterNodeId_ = -1;


private:

    // 未保存の変更があるかどうかのフラグ
    bool isDirty_ = false;

    // 次に読み込む、または新規作成するファイル名
    std::string pendingFileName_ = "";

    // 保留中の操作が「新規作成」かどうか
    bool isPendingNewTree_ = false;


private:

    // ズーム倍率
    float zoom_ = 1.0f;

    // 前フレームのズーム倍率
    float prevZoom_ = 1.0f;


private:

    /// @brief エディタを初期状態にリセットする
    void ClearEditor();

    /// @brief 現在のツリー構造をファイルに保存する
    void SaveCurrentTree();

    /// @brief 選択されているノードを削除する
    void DeleteSelectedNodes();

    /// @brief ノードを自動配置する
    void AutoArrangeNodes();

    /// @brief ファイルからツリー構造を読み込む
    /// @param fileName 
    void LoadTree(const std::string& fileName);

    /// @brief ノードをウィンドウの中心に配置する
    /// @param node 
    void SetNodeWindowCenter(const EditorNode& node);

    /// @brief ルートノードのIDを取得する関数
    /// @return 
    int FindRootNodeId() const;


private:

    /// @brief ノードエディタのキャンバスを描画する
    void DrawNodeEditorCanvas();

    /// @brief ノードの内容を描画する
    /// @param node 
    void DrawNodeContent(EditorNode& node);

    /// @brief Utilityセレクタノードの設定UIを描画する
    /// @param node 
    void DrawUtilitySelectorNodeSettings(EditorNode& node);

    /// @brief 重み付きランダムセレクタノードの設定UIを描画する
    /// @param node 
    void DrawWeightedRandomSelectorNodeSettings(EditorNode& node);

    /// @brief 条件ノードの設定UIを描画する
    /// @param node 
    void DrawConditionNodeSettings(EditorNode& node);

    /// @brief アクションノードの設定UIを描画する
    /// @param node 
    void DrawActionNodeSettings(EditorNode& node);

    /// @brief サブツリーノードの設定UIを描画する
    /// @param node 
    void DrawSubTreeNodeSettings(EditorNode& node);

    /// @brief スクリプトメソッド選択用のコンボボックスを描画する
    /// @param label 
    /// @param targetMethodName 
    /// @param methods 
    /// @return 
    bool DrawScriptMethodCombo(const char* label, std::string& targetMethodName, const std::vector<std::string>& methods);

    /// @brief 対象スクリプトクラスの絞り込みコンボボックスを描画する
    void DrawScriptClassFilterCombo();
};

