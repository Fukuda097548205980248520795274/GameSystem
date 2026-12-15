#pragma once
#include <string>
#include <vector>
#include "Vector/Vector2/Vector2.hpp"
#include "ComboNode/ComboNode.h"
#include "ComboTree/ComboTree.hpp"

// 1つの分岐（アウトプットピン）情報を保持する構造体
struct ComboEditorBranch
{
    // この分岐に対応する出力ピンのID
    int pinId = 0;

    // エディタ表示用の分岐ラベル（空の場合は条件名などを自動表示）
    std::string label = "";

    // 遷移条件リスト（スクリプトの bool メソッド群）
    std::vector<ComboCondition> conditions;

    // 複数条件の評価方式（All: AND / Any: OR）
    ConditionMatchMode matchMode = ConditionMatchMode::All;

    // 評価優先度（値が大きいほど先に評価される）
    int priority = 0;
};

// ノード情報を保持する構造体
struct ComboEditorNode
{
    int id = 0;

    // 遷移元から入ってくるピン
    int inputPinId = 0;

    // 分岐ごとの出力ピンリスト
    std::vector<ComboEditorBranch> branches;

    // エディタ上の座標
    Vector2 pos = Vector2(0.0f, 0.0f);

    // スクリプト側のアクション名（空の場合はルート/条件分岐専用の経由ノード扱い）
    std::string actionName = "";

    // エディタ・デバッグ用の表示名
    std::string nodeName = "";
};

// リンク情報を保持する構造体
struct ComboEditorLink
{
    int id = 0;

    // 出力ピンのID
    int startPinId = 0;

    // 入力ピンのID
    int endPinId = 0;
};
