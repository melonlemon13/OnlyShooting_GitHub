#include	<iostream>
#include	"CAnimationMeshBlender.h"
#include    "transform.h"

void CAnimationMeshBlender::SetFromAnimation(
	const aiAnimation* animatiodata,
	bool loop, 
	float speed) 
{
	m_fromblendstate.animatiodata = animatiodata;
	m_fromblendstate.loop = loop;
	m_fromblendstate.speed = speed;
}

void CAnimationMeshBlender::SetToAnimation(
	const aiAnimation* animatiodata,
	bool loop, 
	float speed) 
{
	m_toblendstate.animatiodata = animatiodata;
	m_toblendstate.loop = loop;
	m_toblendstate.speed = speed;
}

// ローカルポーズのブレンド
void CAnimationMeshBlender::BlendLocalPose(
    const std::unordered_map<std::string, SRTQ>& localposefrom,
    const std::unordered_map<std::string, SRTQ>& localposeto,
    float rate,
    std::unordered_map<std::string, SRTQ>& blendedlocalpose) {

    blendedlocalpose.clear();
    blendedlocalpose.reserve(std::max(localposefrom.size(), localposeto.size()));

    // 1) まず toPose のキーを基準にブレンド（最終姿勢に存在するボーンを優先）
    for (const auto& [bone, toSrtq] : localposeto) {
        auto itFrom = localposefrom.find(bone);
        const SRTQ& fromSrtq = (itFrom != localposefrom.end()) ? itFrom->second : SRTQ();

        SRTQ blended{};
        blended.pos = Vector3::Lerp(fromSrtq.pos, toSrtq.pos, rate);
        blended.scale = Vector3::Lerp(fromSrtq.scale, toSrtq.scale, rate);
        blended.quat = Quaternion::Slerp(fromSrtq.quat, toSrtq.quat, rate); 

        blendedlocalpose.emplace(bone, blended);
    }

    // 2) from にのみ存在するキーも取りこぼさない（to に無いなら to=Identity とみなす）
    for (const auto& [bone, fromSrtq] : localposefrom) {
        if (blendedlocalpose.find(bone) != blendedlocalpose.end()) continue; // 既に処理済み
        const SRTQ& toSrtq = SRTQ();

        SRTQ blended{};
        blended.pos = Vector3::Lerp(fromSrtq.pos, toSrtq.pos, rate);
        blended.scale = Vector3::Lerp(fromSrtq.scale, toSrtq.scale, rate);
        blended.quat = Quaternion::Slerp(fromSrtq.quat, toSrtq.quat, rate);

        blendedlocalpose.emplace(bone, blended);
    }
}

void CAnimationMeshBlender::UpdateBlended(BoneCombMatrix& bonecombarray, float CurrentFrame)
{
    // from と to に、同じ再生位置を使う
    UpdateBlended(bonecombarray, CurrentFrame, CurrentFrame);
}

void CAnimationMeshBlender::UpdateBlended(BoneCombMatrix& bonecombarray, float fromFrame, float toFrame)
{
    // 重ねる動きの再生位置は 0（割合が 0 なら、重ねない）
    UpdateBlended(bonecombarray, fromFrame, toFrame, 0.0f);
}

void CAnimationMeshBlender::UpdateBlended(BoneCombMatrix& bonecombarray, float fromFrame, float toFrame, float overlayFrame)
{
    // 12/1：姿勢を作る部分（BuildBlendedPose）と、ボーン行列へ当てはめる部分（ApplyLocalPose）に分けた
    LocalPose blendedlocalpose;
    BuildBlendedPose(fromFrame, toFrame, overlayFrame, blendedlocalpose);
    ApplyLocalPose(bonecombarray, blendedlocalpose);
}

void CAnimationMeshBlender::BlendIntoKeepMissing(LocalPose& base, const LocalPose& other, float rate)
{
    for (auto& [bone, baseSrtq] : base) {
        auto itOther = other.find(bone);
        if (itOther == other.end()) continue;	// 混ぜる側に無い骨は、そのまま
        const SRTQ& otherSrtq = itOther->second;
        baseSrtq.pos = Vector3::Lerp(baseSrtq.pos, otherSrtq.pos, rate);
        baseSrtq.scale = Vector3::Lerp(baseSrtq.scale, otherSrtq.scale, rate);
        baseSrtq.quat = Quaternion::Slerp(baseSrtq.quat, otherSrtq.quat, rate);
    }
}

void CAnimationMeshBlender::UpdateFromPoseAndAnimation(BoneCombMatrix& bonecombarray, const LocalPose& basePose,
    const aiAnimation* animation, float frame, float rate)
{
    LocalPose pose = basePose;
    if (animation != nullptr && rate > 0.0f) {
        LocalPose animPose;
        BuildLocalPoseMap(animation, frame, animPose);
        BlendIntoKeepMissing(pose, animPose, (std::min)(rate, 1.0f));
    }
    ApplyLocalPose(bonecombarray, pose);
}

void CAnimationMeshBlender::BuildBlendedPose(float fromFrame, float toFrame, float overlayFrame, LocalPose& blendedlocalpose)
{
    // 1) Aローカル姿勢マップを構築
    std::unordered_map<std::string, SRTQ> localposefrom;
    std::unordered_map<std::string, SRTQ> localposeto;

    // ※ 11/30 修正：from の有無を、to で調べていた（from が無いと、nullptr の動きを読みに行く）ので、from で調べるようにした
    if (m_fromblendstate.animatiodata != nullptr) {
        BuildLocalPoseMap(m_fromblendstate.animatiodata, fromFrame, localposefrom);
    }

    if (m_toblendstate.animatiodata != nullptr) {
        BuildLocalPoseMap(m_toblendstate.animatiodata, toFrame, localposeto);
    }

    // ブレンドしたローカルポーズを生成
    BlendLocalPose(localposefrom, localposeto, m_blendrate, blendedlocalpose);

    // ---- 3つ目の動き（重ねる動き）を、割合で混ぜる（11/30 追加。敵の被弾の反応）----
    // from と to を混ぜた姿勢 ×（1 − 割合）＋ 重ねる動きの姿勢 × 割合（体全体で混ぜる）
    if (m_overlayblendstate.animatiodata != nullptr && m_overlayrate > 0.0f) {
        std::unordered_map<std::string, SRTQ> localposeoverlay;
        BuildLocalPoseMap(m_overlayblendstate.animatiodata, overlayFrame, localposeoverlay);

        // ※ BlendLocalPose は、片方にしか無い骨を、もう片方では「何も動かない（単位）」として混ぜる。
        //   被弾の動き（Getting Hit）には、左手の指先の骨が2本（LeftHandIndex3・LeftHandRing3）無いので、
        //   それを使うと、指先が根元へつぶれる。そこで、重ねる動きに無い骨は、混ぜる前の姿勢のままにする
        BlendIntoKeepMissing(blendedlocalpose, localposeoverlay, (std::min)(m_overlayrate, 1.0f));
    }
}

void CAnimationMeshBlender::ApplyLocalPose(BoneCombMatrix& bonecombarray, const LocalPose& blendedlocalpose)
{

    // ---- 修正：以前ここにあった「blendedlocalposeをm_BoneDictionary[名前]へ書き込むループ」は削除した ----
    // CAnimationMesh::Updateと同じ理由（operator[]による制御ノードの誤登録で、
    // idx=0のGPUスロットを本物のボーンと奪い合ってしまう）で、
    // アニメーション行列の計算・反映はUpdateBoneMatrix側（find()を使う安全な形）に一本化した。

    // ボーンコンビネーション行列をすべて再帰を使用して更新する
    // ※blendedlocalposeを渡すように変更（制御ノード分も含めて、子ボーンへ正しく行列を伝播するため）
    UpdateBoneMatrix(&m_AssimpNodeNameTree, Matrix4x4::Identity, blendedlocalpose);

    // ボーンコンビネーション行列の配列をセット
    for (const auto& bone : m_BoneDictionary)
    {
        bonecombarray.ConstantBufferMemory.BoneCombMtx[bone.second.idx] = bone.second.Matrix.Transpose();
    }
}
