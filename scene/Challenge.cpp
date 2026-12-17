#include "Challenge.h"

#include "ArenaStage.h"
#include "RangeFacility.h"
#include "../gameobject/player.h"
#include "../gameobject/ChallengeTuning.h"
#include "../system/MenuUI.h"
#include "../system/ResultPanel.h"
#include "../system/DebugUI.h"
#include "../system/GlobalTuning.h"
#include "../system/renderer.h"
#include "../system/ViewModel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>	// snprintf
#include <fstream>
#include <string>
#include <vector>

namespace
{
	// 自己ベストの保存先（実行する場所の直下。1行に「名前=点数」）
	constexpr const char* BEST_FILE = "challenge_best.ini";

	// 台の上の銃の置き方：横倒しにして、銃口を右（+X）、上側を奥（+Z）に向ける
	constexpr float TABLE_GUN_OFFSET_X = -0.17f;	// 銃の原点（握る所）を、台の中心から、左右にずらす量
	constexpr float TABLE_GUN_LIFT = 0.04f;			// 台の上面から、銃の中心までの高さ（銃の厚みの半分）

	int LoadBest(const char* key)
	{
		std::ifstream file(BEST_FILE);
		const std::string prefix = std::string(key) + "=";
		std::string line;
		while (std::getline(file, line))
		{
			if (line.rfind(prefix, 0) == 0)
			{
				return std::atoi(line.c_str() + prefix.size());
			}
		}
		return 0;
	}

	// ほかのチャレンジの行は残して、key の行だけを書き換える
	void SaveBest(const char* key, int score)
	{
		const std::string prefix = std::string(key) + "=";
		std::vector<std::string> lines;
		{
			std::ifstream file(BEST_FILE);
			std::string line;
			while (std::getline(file, line))
			{
				if (!line.empty() && line.rfind(prefix, 0) != 0)
				{
					lines.push_back(line);
				}
			}
		}
		lines.push_back(prefix + std::to_string(score));

		std::ofstream file(BEST_FILE, std::ios::trunc);
		for (const std::string& line : lines)
		{
			file << line << "\n";
		}
	}
}

Challenge::Challenge(const char* name, const char* saveKey, const char* scoreLabel, int weaponIndex,
	const Vector3& tablePosition, const Vector3& tableFront)
	: m_Name(name), m_SaveKey(saveKey), m_ScoreLabel(scoreLabel), m_WeaponIndex(weaponIndex),
	m_TableFront(tableFront), m_TablePosition(tablePosition)
{
	m_BestScore = LoadBest(m_SaveKey);
}

void Challenge::BuildTable(ArenaStage& stage, RangeFacility& facility, int group)
{
	// 台の箱は、正面の向きに合わせて、X と Z の大きさを入れ替える
	const float sizeX = GetTableSizeX(m_TableFront);
	const float sizeZ = GetTableSizeZ(m_TableFront);
	m_TablePlatform = stage.AddPlatform(m_TablePosition.x, m_TablePosition.z, sizeX, sizeZ, TABLE_HEIGHT, group);
	m_TableTrim = facility.AddPlatformTrim(m_TablePosition.x, m_TablePosition.z, sizeX, sizeZ, TABLE_HEIGHT, group);
}

bool Challenge::MoveTable(ArenaStage& stage, RangeFacility& facility, const Vector3& position)
{
	if (position.x == m_TablePosition.x && position.z == m_TablePosition.z)
	{
		return false;
	}
	m_TablePosition.x = position.x;
	m_TablePosition.z = position.z;
	stage.SetPlatformPosition(m_TablePlatform, position.x, position.z);
	facility.SetPlatformTrimPosition(m_TableTrim, position.x, position.z);
	return true;
}

bool Challenge::IsPlayerNearTable() const
{
	if (m_Player == nullptr)
	{
		return false;
	}
	// 台の端（上から見た長方形の、一番近い所）までの距離で調べる
	const Vector3 position = m_Player->GetSRT().pos;
	const float dx = (std::max)(std::fabs(position.x - m_TablePosition.x) - GetTableSizeX(m_TableFront) * 0.5f, 0.0f);
	const float dz = (std::max)(std::fabs(position.z - m_TablePosition.z) - GetTableSizeZ(m_TableFront) * 0.5f, 0.0f);
	const float reach = ChallengeTuning::Get().challengeTableReach;
	return dx * dx + dz * dz <= reach * reach;
}

void Challenge::Update(float deltaSeconds, bool interactTriggered, bool closeTriggered)
{
	if (m_Player == nullptr)
	{
		return;
	}

	switch (m_State)
	{
	case State::Idle:
		if (interactTriggered && IsPlayerNearTable())
		{
			Start();
		}
		break;

	case State::Armed:
		if (interactTriggered && IsPlayerNearTable())
		{
			Leave();
		}
		// 最初の1発で、時間が動き始める
		else if (m_Player->GetHUD().GetShotsFired() > m_StartShots)
		{
			m_State = State::Running;
		}
		break;

	case State::Running:
		if (interactTriggered && IsPlayerNearTable())
		{
			Leave();
			break;
		}
		m_Score += CollectScore();
		m_Remaining -= deltaSeconds;
		if (m_Remaining <= 0.0f)
		{
			Finish();
		}
		break;

	case State::Result:
		m_ResultTime += deltaSeconds;
		if (closeTriggered && m_ResultTime >= ChallengeTuning::Get().challengeResultInputDelay)
		{
			Leave();
		}
		break;
	}
}

void Challenge::Start()
{
	const HUD& hud = m_Player->GetHUD();
	m_StartShots = hud.GetShotsFired();
	m_StartHits = hud.GetHits();
	m_StartHeadshots = hud.GetHeadshotHits();

	m_Score = 0;
	m_IsNewBest = false;
	m_Remaining = ChallengeTuning::Get().challengeTimeLimit;
	m_State = State::Armed;

	m_Player->LockToWeapon(m_WeaponIndex);	// 専用の銃に持ち替えて、弾を満タンにする

	OnStart();
}

void Challenge::Finish()
{
	m_Remaining = 0.0f;
	m_ResultTime = 0.0f;
	m_State = State::Result;

	// 命中率とヘッドショット率は、このチャレンジの間だけで計算する
	const HUD& hud = m_Player->GetHUD();
	const int shots = hud.GetShotsFired() - m_StartShots;
	const int hits = hud.GetHits() - m_StartHits;
	const int headshots = hud.GetHeadshotHits() - m_StartHeadshots;
	m_Accuracy = (shots > 0) ? 100.0f * static_cast<float>(hits) / static_cast<float>(shots) : 0.0f;
	m_HeadshotRate = (hits > 0) ? 100.0f * static_cast<float>(headshots) / static_cast<float>(hits) : 0.0f;

	if (m_Score > m_BestScore)
	{
		m_BestScore = m_Score;
		m_IsNewBest = true;
		SaveBest(m_SaveKey, m_BestScore);
	}
}

void Challenge::Leave()
{
	m_State = State::Idle;
	OnEnd();					// 的を片付ける
	m_Player->UnlockWeapon();	// 元の銃に戻る
}

void Challenge::DrawTableWeapon()
{
	if (m_Player == nullptr || m_State != State::Idle)
	{
		return;
	}
	IWeapon* weapon = m_Player->GetWeaponAt(m_WeaponIndex);
	if (weapon == nullptr)
	{
		return;
	}

	// 隠す部品（アイアンサイトや、レンズ）の指定は、武器の Update で反映されるので、一度だけ、時間を進めずに呼ぶ
	if (!m_TableWeaponPrepared)
	{
		weapon->Update(0);
		m_TableWeaponPrepared = true;
	}

	// 台の上の置き場所と向き。銃口は、立った人から見て、右を向く
	//   台の正面が -Z の時の向きを基準に、台の向きに合わせて、Y 軸の回りに回す
	const float tableYaw = std::atan2(-m_TableFront.x, -m_TableFront.z);
	const Matrix4x4 place =
		Matrix4x4::CreateRotationX(DirectX::XM_PI) *
		Matrix4x4::CreateTranslation(Vector3(TABLE_GUN_OFFSET_X, 0.0f, 0.0f)) *
		Matrix4x4::CreateRotationY(tableYaw) *
		Matrix4x4::CreateTranslation(Vector3(m_TablePosition.x, TABLE_HEIGHT + TABLE_GUN_LIFT, m_TablePosition.z));

	// 銃とマガジンは、同じ行列。スコープは、手に持った時と同じ取り付け位置（Player::Draw と同じ組み方）
	const Matrix4x4 gunWorld = Matrix4x4::CreateScale(weapon->GetGunScale()) * place;
	const Vector3 scopeRot = weapon->GetScopeOffsetRot();
	const Matrix4x4 scopeWorld =
		Matrix4x4::CreateScale(weapon->GetScopeScale()) *
		Matrix4x4::CreateFromYawPitchRoll(scopeRot.y, scopeRot.x, scopeRot.z) *
		Matrix4x4::CreateTranslation(weapon->GetScopeOffsetPos()) *
		place;

	ViewModel::DrawGun(gunWorld, weapon->GetGunMeshRenderer());
	if (CStaticMeshRenderer* magazine = weapon->GetMagazineMeshRenderer())
	{
		ViewModel::DrawGun(gunWorld, *magazine);
	}
	ViewModel::DrawGun(scopeWorld, weapon->GetScopeMeshRenderer());
}

void Challenge::DrawHud() const
{
	ImDrawList* drawList = ImGui::GetBackgroundDrawList();
	const ImVec2 screen = ImGui::GetIO().DisplaySize;
	const float s = MenuUI::GetScale();
	const float centerX = screen.x * 0.5f;
	const float shadow = 2.0f * s;
	char text[96];

	// 台の近くの案内の位置（画面の下の方）
	const float promptY = screen.y * 0.66f;

	// ---- 台の近く：始め方の案内 ----
	if (m_State == State::Idle)
	{
		if (!IsPlayerNearTable())
		{
			return;
		}
		const float y = promptY;
		// 後ろの台のオレンジ色に、文字が埋もれないように、下地を敷く
		drawList->AddRectFilled(ImVec2(centerX - 220.0f * s, y - 28.0f * s), ImVec2(centerX + 220.0f * s, y + 92.0f * s), IM_COL32(0, 0, 0, 170));
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 28.0f * s, ImVec2(centerX, y), MenuUI::White(1.0f), m_Name, shadow);
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 26.0f * s, ImVec2(centerX, y + 38.0f * s), MenuUI::Accent(1.0f), MenuUI::TEXT_CHALLENGE_START_PROMPT, shadow);
		snprintf(text, sizeof(text), "%s  %d", MenuUI::TEXT_CHALLENGE_BEST, m_BestScore);
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 22.0f * s, ImVec2(centerX, y + 70.0f * s), MenuUI::Gray(1.0f), text, shadow);
		return;
	}

	if (m_State == State::Result)
	{
		return;	// 結果の箱（DrawResult）が、中央に出る
	}

	// ---- 始めている間に、台の近くに来たら：やめ方の案内 ----
	if (IsPlayerNearTable())
	{
		drawList->AddRectFilled(ImVec2(centerX - 220.0f * s, promptY - 24.0f * s), ImVec2(centerX + 220.0f * s, promptY + 24.0f * s), IM_COL32(0, 0, 0, 170));
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 26.0f * s, ImVec2(centerX, promptY), MenuUI::Accent(1.0f), MenuUI::TEXT_CHALLENGE_QUIT_PROMPT, shadow);
	}

	// ---- 始めている間：画面の上の中央に、残り時間・点数・自己ベスト ----
	const ImVec2 boxHalf(240.0f * s, 62.0f * s);
	const float top = 16.0f * s;
	// 最初の1発を撃つ前は、その案内の分だけ、枠を下へ広げる（天井の照明に、文字が埋もれないように）
	const float armedExtra = (m_State == State::Armed) ? 44.0f * s : 0.0f;
	drawList->AddRectFilled(ImVec2(centerX - boxHalf.x, top), ImVec2(centerX + boxHalf.x, top + boxHalf.y * 2.0f + armedExtra), IM_COL32(0, 0, 0, 120));

	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 20.0f * s, ImVec2(centerX, top + 18.0f * s), MenuUI::Gray(1.0f), m_Name, shadow);

	// 左：残り時間、中：点数（大きく）、右：自己ベスト
	const float labelY = top + 48.0f * s;
	const float valueY = top + 88.0f * s;
	const float sideX = 160.0f * s;

	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 18.0f * s, ImVec2(centerX - sideX, labelY), MenuUI::Gray(1.0f), MenuUI::TEXT_CHALLENGE_TIME, shadow);
	snprintf(text, sizeof(text), "%.1f", std::ceil(m_Remaining * 10.0f) / 10.0f);
	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 34.0f * s, ImVec2(centerX - sideX, valueY), MenuUI::White(1.0f), text, shadow);

	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 18.0f * s, ImVec2(centerX, labelY), MenuUI::Gray(1.0f), m_ScoreLabel, shadow);
	snprintf(text, sizeof(text), "%d", m_Score);
	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Logo, 46.0f * s, ImVec2(centerX, valueY), MenuUI::Accent(1.0f), text, shadow);

	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 18.0f * s, ImVec2(centerX + sideX, labelY), MenuUI::Gray(1.0f), MenuUI::TEXT_CHALLENGE_BEST, shadow);
	snprintf(text, sizeof(text), "%d", m_BestScore);
	MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 34.0f * s, ImVec2(centerX + sideX, valueY), MenuUI::White(1.0f), text, shadow);

	if (m_State == State::Armed)
	{
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 24.0f * s, ImVec2(centerX, top + boxHalf.y * 2.0f + 20.0f * s), MenuUI::Accent(1.0f), MenuUI::TEXT_CHALLENGE_FIRST_SHOT, shadow);
	}
}

void Challenge::DrawResult() const
{
	if (m_State != State::Result)
	{
		return;
	}

	char best[96];
	if (m_IsNewBest)
	{
		snprintf(best, sizeof(best), "%s", MenuUI::TEXT_CHALLENGE_NEW_BEST);
	}
	else
	{
		snprintf(best, sizeof(best), "%s  %d", MenuUI::TEXT_CHALLENGE_BEST, m_BestScore);
	}

	ResultPanel::Content content;
	content.scoreLabel = m_ScoreLabel;
	content.score = m_Score;
	content.accuracy = m_Accuracy;
	content.headshotRate = m_HeadshotRate;
	content.leftHint = best;
	content.rightHint = MenuUI::TEXT_CHALLENGE_CLOSE;
	content.acceptsInput = m_ResultTime >= ChallengeTuning::Get().challengeResultInputDelay;
	ResultPanel::Draw(content);
}
