#pragma once

#include	"CAnimationMesh.h"
#include    "transform.h"

class CAnimationMeshBlender : public CAnimationMesh
{
public:

    // モーションブレンドステート
    struct blendanimstate {
        const aiAnimation* animatiodata = nullptr;  // アニメーションデータ
        double             timeSec = 0.0;           // このアニメーションの再生位置
        float              speed = 1.0f;            // スピード
        bool               loop = true;             // ループ再生するか否か
    };

    void SetFromAnimation(
        const aiAnimation* animatiodata,
        bool loop=true,
        float = 1.0f);

    void SetToAnimation(
        const aiAnimation* animatiodata,
        bool loop = true, 
        float = 1.0f);

    void UpdateBlended(
        BoneCombMatrix& outBoneComb,
        float CurrentFrame);

    // from と to を、それぞれ別の再生位置で、混ぜる（11/30 追加）
    // ※ 上の UpdateBlended は、from と to に、同じ再生位置を使う。
    //   敵の横歩きでは、from（待機）は最初のコマで止めたまま、to（横歩き）だけを進めるので、別々の再生位置が要る
    // ※ 混ぜる動きと割合は、先に SetFromAnimation・SetToAnimation・SetBlendrate で設定しておく
    void UpdateBlended(
        BoneCombMatrix& outBoneComb,
        float fromFrame,
        float toFrame);

    // from と to を混ぜた姿勢に、さらに3つ目の動き（重ねる動き）を、割合で混ぜる（11/30 追加。敵の被弾の反応）
    // ※ 重ねる動きと割合は、先に SetOverlayAnimation・SetOverlayRate で設定しておく。
    //   割合が 0 以下・動きが無い時は、重ねない（上の2つ版と同じ結果）
    // ※ メッシュを複数の物で共有している時は、毎回、割合（0 も含む）を設定し直すこと（前の物の設定が残るため）
    void UpdateBlended(
        BoneCombMatrix& outBoneComb,
        float fromFrame,
        float toFrame,
        float overlayFrame);

    void SetBlendrate(float rate) {
        m_blendrate = rate;
    }

    // 重ねる動き（3つ目）と、その割合（0 ＝ 重ねない、1 ＝ 重ねる動きの姿勢そのもの）（11/30 追加）
    void SetOverlayAnimation(const aiAnimation* animatiodata) {
        m_overlayblendstate.animatiodata = animatiodata;
    }
    void SetOverlayRate(float rate) {
        m_overlayrate = rate;
    }

    // 骨ごとの姿勢（ローカル）の表（12/1 追加）
    using LocalPose = std::unordered_map<std::string, SRTQ>;

    // 上の UpdateBlended と同じ混ぜ方で、骨ごとの姿勢（ローカル）だけを作る（ボーン行列は、作らない）（12/1 追加）
    // ※ 敵が倒された瞬間の姿勢を、保存しておくために使う
    void BuildBlendedPose(
        float fromFrame,
        float toFrame,
        float overlayFrame,
        LocalPose& outPose);

    // 保存しておいた姿勢（basePose）と、動き（animation の frame の姿勢）を、割合で混ぜて、ボーン行列を作る（12/1 追加。敵の倒れる動き）
    // ※ 割合 0 で保存した姿勢、1 で動きの姿勢そのもの。動きに無い骨は、保存した姿勢のまま
    void UpdateFromPoseAndAnimation(
        BoneCombMatrix& outBoneComb,
        const LocalPose& basePose,
        const aiAnimation* animation,
        float frame,
        float rate);

private:

    // 骨ごとの姿勢（ローカル）から、ボーン行列を作って、outBoneComb へ写す（12/1 追加）
    void ApplyLocalPose(BoneCombMatrix& outBoneComb, const LocalPose& pose);

    // base に、other を割合で混ぜる。other に無い骨は、base のまま（12/1 追加）
    static void BlendIntoKeepMissing(LocalPose& base, const LocalPose& other, float rate);

    // ローカルポーズのブレンド
    void BlendLocalPose(
        const std::unordered_map<std::string, SRTQ>& localposefrom,
        const std::unordered_map<std::string, SRTQ>& localposeto,
        float rate,
        std::unordered_map<std::string, SRTQ>& blendedlocalpose);

	// cross fade用
	float	m_blendrate = 1.0f;    // ブレンド割合 from * (1-m_blendarate) + to*m_blendarate

	// ブレンドするアニメーションの設定
    blendanimstate    m_fromblendstate;
    blendanimstate    m_toblendstate;

    // 重ねる動き（3つ目。11/30 追加）。from と to を混ぜた結果に、この割合で混ぜる
    blendanimstate    m_overlayblendstate;
    float             m_overlayrate = 0.0f;

};
