#pragma once
#include <string>
#include <unordered_map>
#include "Vector/Vector2/Vector2.hpp"

// ノードの種類
enum class EditorNodeType
{
    PersistentSelector,
    PersistentSequence,
    RestartingSelector,
    RestartingSequence,
    UtilitySelector,
    WeightedRandomSelector,
    Condition,
    Action,
    SubTree,
};

// エディタ上のノードを表す構造体
struct EditorNode
{
    // ノードのID
    int id = -1;

    // ノードの種類
    EditorNodeType type = EditorNodeType::Action;

    // 入力ピンのID（親とつなげる）
    int inputPinId = -1;

    // 出力ピンのID（子とつなげる）
    int outputPinId = -1;

    // サブツリーノードの場合のサブツリーファイル名
    char subTreeFileName[64] = "";

    // ノードの名前
    char name[128] = "";

    // ノードの位置
    Vector2 pos;

    // WeightedRandomSelectorノードの場合の子ノードごとの重みを保持するマップ
    std::unordered_map<int, float> childWeightMap;

    // ノードが展開されているかどうかを示すフラグ
    bool isCollapsed = false;

    // ノードの位置を次の描画フレームでImNodesに反映する必要があるかどうかを示すフラグ
    bool needSetPos = true;

    // Actionノードの場合のアクションタイプ
    std::string scriptMethodName = "";

    // UtilitySelectorノードの場合のユーティリティメソッド名を保持するマップ
    std::unordered_map<int, std::string> childUtilityMethodMap;
};

// エディタ上のリンクを表す構造体
struct EditorLink
{
    // リンクのID
    int id;

    // リンクの開始ピンのID（親）
    int startPinId;

    // リンクの終了ピンのID（子）
    int endPinId;

    // 入力ピンの親ノードID
    int startNodeId;

    // 出力ピンの子ノードID
    int endNodeId;
};
