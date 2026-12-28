#include "Player.as"
#include "AreaManager.as"

class GameScene
{
    // プレイヤーのエンティティ
    Entity player_;

    // BGMのクロスフェード時間（秒）
    float bgmFadeDuration_ = 1.5f;

    private AreaManager areaManager_;
    private bool hasPlayer_ = false;

    GameScene()
    {
    }

    // 初期化
    void Initialize()
    {
        // BGMクロスフェード用のエリアマネージャを初期化
        areaManager_.fadeDuration_ = bgmFadeDuration_;
        areaManager_.Initialize();

        ResolvePlayer();
    }

    // 更新処理（毎フレーム呼ぶ）
    void Update()
    {
        // プレイヤーが存在するか確認
        if (!hasPlayer_)
        {
            ResolvePlayer();
            if (!hasPlayer_) { return; }
        }

        // プレイヤーの座標を取得してエリアマネージャに渡す
        Transform3DComponent playerTf = GetTransform3DComponent(player_);
        areaManager_.Update(playerTf.position);
    }

    // プレイヤーエンティティを取得する
    private void ResolvePlayer()
    {
        // インスペクタ未設定なら "Player" タグから検索
        if (player_ == Entity())
        {
            array<Entity>@ players = FindEntitiesWithTag("Player");
            if (players !is null && players.length() > 0)
            {
                player_ = players[0];
                hasPlayer_ = true;
                return;
            }

            hasPlayer_ = false;
            return;
        }

        hasPlayer_ = true;
    }
}
