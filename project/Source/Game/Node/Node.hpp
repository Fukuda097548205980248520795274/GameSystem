#pragma once
#include <string>
#include "BehaviorTree/BehaviorTreeEditor/BehaviorTreeData/BehaviorTreeData.hpp"
#include "Vector/Vector2/Vector2.hpp"
#include "ECS/EntityECS/EntityECS.hpp"

class Engine;

class Node
{
public:

    /// @brief ノードの状態
    enum class State
    {
        // 成功
        Success,

        // 失敗
        Failure,

        // 実行中
        Running,

        None,
    };


public:

    /// @brief コンストラクタ
    Node();

    /// @brief コンストラクタ
    virtual ~Node() = default;

    /// @brief ノードの更新
    /// @return 
    State UpdateNode();

    /// @brief 実行
    /// @return ノードの状態
    virtual State Exec() = 0;

    /// @brief 中断処理
    virtual void Abort() {};

    /// @brief 最後の状態を取得する
    /// @return 
    State GetLastState() const { return lastState_; }

    /// @brief 所有者を設定する
    /// @param owner 
    virtual void SetOwner(Entity owner) {}


#ifdef DEVELOPMENT

    /// @brief デバッグ状態のリセット（毎フレームのツリー更新の先頭で呼ぶ）
    virtual void ResetStatusRecursive() { lastState_ = State::None; }

    /// @brief デバッグ用の再帰描画処理
    /// @return 
    virtual void DrawDebuggerRecursive(float zoom = 1.0f);

    /// @brief デバッグ情報を設定する
    /// @param id 
    /// @param inPin 
    /// @param outPin 
    /// @param pos 
    /// @param name 
    /// @param type 
    void SetDebugInfo(int id, int inPin, int outPin, const Vector2& pos, const std::string& name, EditorNodeType type);

    /// @brief エディタ上のノードIDを取得する
    /// @return 
    int GetEditorNodeId() const { return editorNodeId_; }

    /// @brief 入力ピンIDを取得する
    /// @return 
    int GetInputPinId() const { return inputPinId_; }

    /// @brief 出力ピンIDを取得する
    /// @return 
    int GetOutputPinId() const { return outputPinId_; }

    /// @brief ノードの位置を取得する
    /// @return 
    float GetFadeTimer() const { return fadeTimer_; }

    /// @brief フェード状態を取得する
    /// @return 
    State GetFadeState() const { return fadeState_; }

    /// @brief ノードの位置を取得する
    /// @return 
    const Vector2& GetPos() const { return pos_; }

    /// @brief ノードの名前を取得する
    /// @param idCounter 
    virtual void AssignRuntimeIDs(int& idCounter);

    /// @brief レイアウト計算
    /// @param depth 
    /// @param currentX 
    /// @param offsetX 
    /// @param offsetY 
    /// @return 
    virtual float CalculateLayout(int depth, float& currentY, float offsetX, float offsetY);

    /// @brief ランタイム入力ピンIDを取得する
    /// @return 
    int GetRuntimeInputPinId() const { return runtimeInputPinId_; }


protected:

    /// @brief カスタムノードUIを描画する
    /// @param zoom 
    virtual void DrawCustomNodeUI(float zoom) {}

#endif


protected:

    /// @brief エンジン
    const Engine* engine_ = nullptr;


protected:

    // 最後の状態
    State lastState_ = State::None;

#ifdef DEVELOPMENT

    /// @brief ブレークポイントが設定されているかどうか
    bool isBreakpoint_ = false;

    // エディタ上のノードID
    int editorNodeId_ = -1;

    // 入力ピンID
    int inputPinId_ = -1;

    // 出力ピンID
    int outputPinId_ = -1;

    // ノードの位置
    Vector2 pos_ = { 0.0f, 0.0f };

    // ノードの名前
    std::string nodeName_ = "Unknown";

    // ノードのタイプ
    EditorNodeType type_;


    // フェード状態
    State fadeState_ = State::None;

    // フェードタイマー
    float fadeTimer_ = 0.0f;

    // フェード時間
    const float kFadeDuration = 0.5f;


    // ランタイム用のユニークID
    int runtimeNodeId_ = -1;
    int runtimeInputPinId_ = -1;
    int runtimeOutputPinId_ = -1;

    // ランタイム用のレイアウト座標
    float layoutX_ = 0.0f;
    float layoutY_ = 0.0f;

#endif
};

