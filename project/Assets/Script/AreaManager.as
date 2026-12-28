
// 各エリアエンティティのキャッシュ情報
class AreaZone
{
    Entity entity;
    string bgmPath = "";
    float targetVolume = 1.0f;
    float currentVolume = 0.0f;

    AreaZone() {}
}

class AreaManager
{
    // エリア判定に使うタグ名
    string areaTag_ = "Area";

    // BGMのクロスフェードにかける時間（秒）
    float fadeDuration_ = 1.5f;

    // true: Transform.scale を「半サイズ（半径）」として扱う
    // false: Transform.scale を「全体の幅・高さ・奥行き」として扱う（キューブ配置向け）
    bool scaleIsHalfSize_ = false;

    // 登録されたエリア一覧
    private array<AreaZone@> zones_;

    // 現在アクティブなエリアのインデックス（-1 = エリア外）
    private int activeZoneIndex_ = -1;

    AreaManager()
    {
    }

    // 初期化
    void Initialize()
    {
        RefreshAreas();
    }

    // 更新処理（毎フレーム呼ぶ）
    void Update(const Vector3 &in playerPos)
    {
        // プレイヤー座標を含むエリアを検索
        int nextIndex = FindBestZoneIndex(playerPos);

        // エリアが変化したかチェック
        if (nextIndex != activeZoneIndex_)
        {
            OnAreaChanged(activeZoneIndex_, nextIndex);
            activeZoneIndex_ = nextIndex;
        }

        // 全エリアの音量を目標値へ向けてフェード更新
        UpdateAudioFade(GetDeltaTime());
    }



    // エリアを再検索して登録し直す（エリアが動的に生成・破棄される場合に呼ぶ）
    void RefreshAreas()
    {
        zones_.resize(0);
        activeZoneIndex_ = -1;

        array<Entity>@ areaEntities = FindEntitiesWithTag(areaTag_);
        if (areaEntities is null) { return; }

        // エリアエンティティごとにキャッシュ情報を作成
        for (uint i = 0; i < areaEntities.length(); ++i)
        {
            // エリアエンティティの AudioComponent から BGMパスと音量を取得
            Entity e = areaEntities[i];
            AudioComponent audio = GetAudioComponent(e);

            // エリア情報を登録
            AreaZone@ zone = AreaZone();
            zone.entity = e;
            zone.bgmPath = audio.filePath;
            zone.targetVolume = Clamp(audio.volume, 0.0f, 1.0f);
            zone.currentVolume = 0.0f;

            // 初期状態は音量を0にして停止しておく
            Audio::SetVolume(e, 0.0f);
            if (Audio::IsPlaying(e))
            {
                Audio::Stop(e);
            }

            zones_.insertLast(@zone);
        }

        Log("AreaManager: " + zones_.length() + " 個のエリアを登録しました");
    }


    // 現在いるエリアのエンティティを取得（エリア外なら無効なEntity）
    Entity GetCurrentAreaEntity() const
    {
        if (activeZoneIndex_ < 0 || activeZoneIndex_ >= int(zones_.length()))
        {
            return Entity();
        }
        return zones_[activeZoneIndex_].entity;
    }

    // 現在再生中のBGMパスを取得
    string GetCurrentBgmPath() const
    {
        if (activeZoneIndex_ < 0 || activeZoneIndex_ >= int(zones_.length()))
        {
            return "";
        }
        return zones_[activeZoneIndex_].bgmPath;
    }


    // ==========================================
    // 内部処理
    // ==========================================

    // プレイヤー座標を含むエリアのうち、体積が最小のものを返す
    private int FindBestZoneIndex(const Vector3 &in pos)
    {
        int bestIndex = -1;
        float bestVolume = 0.0f;

        // 登録されたエリアにキャラクター座標が含まれるかチェック
        for (int i = 0; i < int(zones_.length()); ++i)
        {
            Transform3DComponent tf = GetTransform3DComponent(zones_[i].entity);
            Vector3 halfSize = GetHalfSize(tf.scale);

            // 座標がエリアの内部に含まれるか判定
            if (!ContainsPoint(pos, tf.position, halfSize))
            {
                continue;
            }

            // 体積を計算（小さいエリアほど優先度が高い）
            float volume = (halfSize.x * 2.0f) * (halfSize.y * 2.0f) * (halfSize.z * 2.0f);
            if (bestIndex == -1 || volume < bestVolume)
            {
                bestIndex = i;
                bestVolume = volume;
            }
        }

        return bestIndex;
    }

    // エリア切り替え時の処理
    private void OnAreaChanged(int prevIndex, int nextIndex)
    {
        // 前のエリアと次のエリアのBGMパスを取得
        string prevBgm = (prevIndex >= 0) ? zones_[prevIndex].bgmPath : "";
        string nextBgm = (nextIndex >= 0) ? zones_[nextIndex].bgmPath : "";

        // 同じBGMパスのエリア同士（L字型エリアの連結など）なら再生状態を引き継ぐ
        if (prevIndex >= 0 && nextIndex >= 0 && prevBgm != "" && prevBgm == nextBgm)
        {
            return;
        }

        // 前のエリアのBGMを停止する
        if (nextIndex >= 0 && nextBgm != "")
        {
            AreaZone@ nextZone = zones_[nextIndex];
            if (!Audio::IsPlaying(nextZone.entity))
            {
                Audio::SetVolume(nextZone.entity, nextZone.currentVolume);
                Audio::Play(nextZone.entity);
            }
            Log("エリア遷移 -> BGM: " + nextBgm);
        }
        else
        {
            Log("エリア外に移動しました");
        }
    }

    // 各エリアのBGM音量をフェードイン／フェードアウトする
    private void UpdateAudioFade(float dt)
    {
        float fadeSpeed = (fadeDuration_ > 0.001f) ? (1.0f / fadeDuration_) : 100.0f;
        string activeBgm = GetCurrentBgmPath();

        for (int i = 0; i < int(zones_.length()); ++i)
        {
            AreaZone@ zone = zones_[i];
            if (zone.bgmPath == "") { continue; }

            // アクティブなエリア（または同一BGM再生中の元のエリア）か判定
            bool isTargetActive = (i == activeZoneIndex_);

            // 同じBGMパスの別ボックスへ移動した直後、再生中だった方を維持したい場合の考慮
            if (!isTargetActive && activeZoneIndex_ >= 0 &&
                zone.bgmPath == activeBgm && Audio::IsPlaying(zone.entity) &&
                !Audio::IsPlaying(zones_[activeZoneIndex_].entity))
            {
                isTargetActive = true;
            }

            // 目標音量を決定
            float goalVol = isTargetActive ? zone.targetVolume : 0.0f;

            // 音量を目標値に向かってフェードさせる
            if (zone.currentVolume < goalVol)
            {
                // フェードイン
                zone.currentVolume += zone.targetVolume * fadeSpeed * dt;
                if (zone.currentVolume > goalVol) { zone.currentVolume = goalVol; }

                if (!Audio::IsPlaying(zone.entity))
                {
                    Audio::Play(zone.entity);
                }
                Audio::SetVolume(zone.entity, zone.currentVolume);
            }
            else if (zone.currentVolume > goalVol)
            {
                // フェードアウト
                zone.currentVolume -= zone.targetVolume * fadeSpeed * dt;
                if (zone.currentVolume <= 0.0f)
                {
                    zone.currentVolume = 0.0f;
                    Audio::SetVolume(zone.entity, 0.0f);
                    if (Audio::IsPlaying(zone.entity))
                    {
                        Audio::Stop(zone.entity);
                    }
                }
                else
                {
                    Audio::SetVolume(zone.entity, zone.currentVolume);
                }
            }
        }
    }

    // 指定座標が指定エリアの内部に含まれるか判定する
    private bool ContainsPoint(const Vector3 &in p, const Vector3 &in center, const Vector3 &in halfSize) const
    {
        return Abs(p.x - center.x) <= halfSize.x && Abs(p.y - center.y) <= halfSize.y && Abs(p.z - center.z) <= halfSize.z;
    }

    // 現在アクティブなエリアのBGMパスを返す（エリア外なら空文字列）
    private Vector3 GetHalfSize(const Vector3 &in scale) const
    {
        float factor = scaleIsHalfSize_ ? 1.0f : 0.5f;
        return Vector3(Abs(scale.x) * factor, Abs(scale.y) * factor, Abs(scale.z) * factor);
    }

    // 整数の絶対値を返す
    private float Abs(float v) const
    {
        return (v < 0.0f) ? -v : v;
    }

    // Clamp関数（vを[minV, maxV]の範囲に収める）
    private float Clamp(float v, float minV, float maxV) const
    {
        if (v < minV) { return minV; }
        if (v > maxV) { return maxV; }
        return v;
    }
}
