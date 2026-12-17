#include "ScoutChallenge.h"

#include "ArenaStage.h"
#include "RangeFacility.h"
#include "../gameobject/TargetBoard.h"
#include "../gameobject/ChallengeTuning.h"
#include "../system/MenuUI.h"
#include "../system/RandomEngine.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr int SCOUT_WEAPON_INDEX = 1;	// 専用の銃：AR（TrainingScene が、Player に持たせた順の番号）

	// 的の並び（立つ位置からの距離、台の高さ、立つ位置からの左右のずれ）
	// ※ 立つ位置（左右の中央）から見て、手前の列の的が、奥の列の的に重ならないように、列ごとに左右をずらしてある
	struct Row
	{
		float distance;
		float height;
		int count;
		float offsets[3];
	};
	constexpr Row ROWS[] =
	{
		{ 10.0f, 0.0f, 2, { -3.0f,  3.0f, 0.0f } },
		{ 17.0f, 1.0f, 3, { -7.0f,  0.0f, 7.0f } },
		{ 24.0f, 2.0f, 3, { -5.0f,  3.0f, 8.0f } },
		{ 31.0f, 3.0f, 3, { -8.0f, -2.0f, 6.0f } },
	};

	constexpr float PLATFORM_WIDTH = 2.4f;	// 的を乗せる台（X方向）
	constexpr float PLATFORM_DEPTH = 1.2f;	// 同じく、Z方向
}

static_assert(ROWS[3].distance == ScoutChallenge::FAR_DISTANCE, "一番奥の列の距離は、FAR_DISTANCE と同じにする");

ScoutChallenge::ScoutChallenge(const Vector3& standPosition, const Vector3& forward)
	: Challenge(MenuUI::TEXT_CHALLENGE_SCOUT, "scout", MenuUI::TEXT_CHALLENGE_HITS, SCOUT_WEAPON_INDEX,
		Vector3(ChallengeTuning::Get().scoutTableX, 0.0f, ChallengeTuning::Get().scoutTableZ), Vector3(-forward.x, 0.0f, -forward.z)),
	m_Forward(forward)
{
	// 的は、立つ位置から forward に沿って並べ、左右のずれは、立った人から見た右（right）へ測る。向きは、立つ位置の方（-forward）
	const Vector3 right(forward.z, 0.0f, -forward.x);
	const float yaw = std::atan2(forward.x, forward.z);
	for (const Row& row : ROWS)
	{
		for (int i = 0; i < row.count; ++i)
		{
			m_Places.push_back(TargetPlace{
				standPosition.x + forward.x * row.distance + right.x * row.offsets[i],
				standPosition.z + forward.z * row.distance + right.z * row.offsets[i],
				row.height, yaw });
		}
	}
}

bool ScoutChallenge::SyncTable(ArenaStage& stage, RangeFacility& facility)
{
	const ChallengeTuningValues& t = ChallengeTuning::Get();
	return MoveTable(stage, facility, Vector3(t.scoutTableX, 0.0f, t.scoutTableZ));
}

void ScoutChallenge::AddTarget(TargetBoard* target)
{
	target->SetEnabled(false);
	m_Targets.push_back(target);
}

void ScoutChallenge::BuildPlatforms(ArenaStage& stage, RangeFacility& facility, int group) const
{
	// 台の横幅（的の左右）は、forward に垂直。forward が ±X なら、X が奥行き、Z が横幅
	const Vector3& forward = m_Forward;
	const bool alongX = (forward.x > 0.5f || forward.x < -0.5f);
	const float sizeX = alongX ? PLATFORM_DEPTH : PLATFORM_WIDTH;
	const float sizeZ = alongX ? PLATFORM_WIDTH : PLATFORM_DEPTH;
	for (const TargetPlace& place : m_Places)
	{
		if (place.height <= 0.0f)
		{
			continue;	// 一番手前の列は、床に置く
		}
		stage.AddPlatform(place.x, place.z, sizeX, sizeZ, place.height, group);
		facility.AddPlatformTrim(place.x, place.z, sizeX, sizeZ, place.height, group);
	}
}

void ScoutChallenge::OnStart()
{
	// いったん全部を赤にして、決めた数だけ、青にする
	for (TargetBoard* target : m_Targets)
	{
		target->SetEnabled(true);
		target->SetControlled(true, false);
	}
	const int count = std::clamp(static_cast<int>(std::lround(ChallengeTuning::Get().scoutActiveCount)),
		1, static_cast<int>(m_Targets.size()) - 1);
	for (int i = 0; i < count; ++i)
	{
		ActivateRandom(nullptr);
	}
}

int ScoutChallenge::CollectScore()
{
	// 当たった的は、その瞬間に赤になっている（TargetBoard::TakeDamage）。ここでは、まず全部を受け取ってから、代わりを出す
	std::vector<const TargetBoard*> hitTargets;
	for (TargetBoard* target : m_Targets)
	{
		if (target->ConsumeHit())
		{
			hitTargets.push_back(target);
		}
	}
	for (const TargetBoard* target : hitTargets)
	{
		ActivateRandom(target);
	}
	return static_cast<int>(hitTargets.size());
}

void ScoutChallenge::OnEnd()
{
	for (TargetBoard* target : m_Targets)
	{
		target->SetControlled(false, false);
		target->SetEnabled(false);
	}
}

void ScoutChallenge::ActivateRandom(const TargetBoard* exclude)
{
	std::vector<TargetBoard*> candidates;
	for (TargetBoard* target : m_Targets)
	{
		if (target != exclude && !target->IsHittable())
		{
			candidates.push_back(target);
		}
	}
	if (candidates.empty())
	{
		return;
	}
	const size_t index = RandomEngine::tls().uniformInt<size_t>(0, candidates.size() - 1);
	candidates[index]->SetControlled(true, true);
}
