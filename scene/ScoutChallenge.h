#pragma once

#include <vector>

#include "Challenge.h"

class TargetBoard;

/**
 * @class ScoutChallenge
 * @brief フリックチャレンジ：止まった的を撃つチャレンジ（APEX のスカウトチャレンジが手本。画面に出る名前は、12/6 に「フリックチャレンジ」にした）
 * @details
 *   ・的は11枚を、4列（射線から 10・17・24・31m。手前から 2・3・3・3枚）。奥の列ほど、高い台（0・1・2・3m）の上
 *   ・始めると、青（有効）が3枚、ほかは赤（無効）。青に当てると、その的は赤になり、赤の中の別の1枚が青になる
 *   ・点数は、当てた的の数（どこに当てても1点。減点なし）。専用の銃は、AR
 *   ・台は1つ（始める・やめる、どちらも同じ台）。左の壁ぎわの的の場所は、台の向こう（-X の向き）。テレポートはせず、台の前に立ったまま撃つ（12/7：向きを90°回して、壁にくっつけた。テレポートと壁は、なくした）
 *   ・的と、的を乗せる台は、始めている間だけ出る
 */
class ScoutChallenge : public Challenge
{
public:
	// 的1枚の置き場所（足元の台の高さが height）
	struct TargetPlace
	{
		float x;
		float z;
		float height;
		float yaw;		// 的の向き（Y 軸の回り。立つ位置の方を向く）
	};

	// 一番奥の列の、立つ位置からの距離（m）。シーンが、左の壁から逆算して、立つ位置を決めるのに使う
	static constexpr float FAR_DISTANCE = 31.0f;

	// standPosition：立つ位置の基準（的の距離は、ここから測る）、forward：的の方を向く向き（軸に平行。的は、この向きに並ぶ）
	// 台は、立つ位置の、すぐ前（forward の側）。位置は、調整値（ChallengeTuning）から取る
	ScoutChallenge(const Vector3& standPosition, const Vector3& forward);

	// 調整値の台の位置が変わっていたら、台を動かす。変わったら true（Player の障害物を、渡し直すこと）
	bool SyncTable(ArenaStage& stage, RangeFacility& facility);

	// 的を乗せる台を、ステージに足す（Player へ障害物を渡す前に呼ぶ）
	// group：まとまりの番号（シーンが、始めている間だけ、出す）
	void BuildPlatforms(ArenaStage& stage, RangeFacility& facility, int group) const;

	const std::vector<TargetPlace>& GetTargetPlaces() const { return m_Places; }

	// シーンが作った的を渡す（的は、シーンが持つ。ここでは、指すだけ）
	void AddTarget(TargetBoard* target);	// 受け取った的は、始めるまで、隠しておく

protected:
	void OnStart() override;
	int CollectScore() override;
	void OnEnd() override;

private:
	// 赤い的の中から、1枚をランダムに青にする。exclude（今当てた的）は、選ばない
	void ActivateRandom(const TargetBoard* exclude);

	Vector3 m_Forward;		// 的の方を向く向き
	std::vector<TargetPlace> m_Places;
	std::vector<TargetBoard*> m_Targets;
};
