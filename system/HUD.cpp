#include "HUD.h"
#include "imGui/imgui.h"

#include "IWeapon.h"

void HUD::RecordShotFired()
{
	m_shotsFired++;
}

void HUD::RecordHit(bool isHeadshot)
{
	// ヘッドショットならヘッドショットヒット数も増やす
	if (isHeadshot)
	{
		m_headshotHits++;
	}

	m_hits++;

	// ヒットマーカーを出す（連続で命中した時は、表示時間を最初に戻す）
	m_hitMarkerTimer = HIT_MARKER_DURATION;
}

void HUD::Draw(const IWeapon& weapon, const std::vector<std::unique_ptr<IWeapon>>& weapons, int equippedIndex,
               float diffusion, bool isAiming, float fovScaleY)
{
	ImGuiIO& io = ImGui::GetIO();
	float screenWidth = io.DisplaySize.x;
	float screenHeight = io.DisplaySize.y;

	ImDrawList* drawList = ImGui::GetForegroundDrawList();
	ImVec2 center(screenWidth * 0.5f, screenHeight * 0.5f);

	// ---- レティクル ----
	// 腰撃ち中とADS中で見た目を完全に切り替える。
	// ※ 以前はADS中も腰撃ち用クロスヘアが隙間1pxで描かれ続けており、Player::Draw()側で
	//   別途描いていたADSの赤いホロレティクルと画面中央で二重に重なっていた。
	//   ここで一本化し、isAimingで排他的に切り替える形にする。
	if (isAiming)
	{
		// ---- ADS用：EOTech風の赤いホロレティクル（画面中央＝着弾点に固定）----
		// ※ 元はPlayer::Draw()内に直書きされていたものをこちらへ集約した
		const ImU32 red = IM_COL32(255, 45, 45, 235);
		const float ring = 16.0f;	// 外円の半径

		drawList->AddCircle(center, ring, red, 24, 1.8f);
		drawList->AddCircleFilled(center, 2.2f, red);	// 中心ドット
		// 上下左右のティック
		drawList->AddLine(ImVec2(center.x, center.y - ring - 5.0f), ImVec2(center.x, center.y - ring + 3.0f), red, 1.8f);
		drawList->AddLine(ImVec2(center.x, center.y + ring - 3.0f), ImVec2(center.x, center.y + ring + 5.0f), red, 1.8f);
		drawList->AddLine(ImVec2(center.x - ring - 5.0f, center.y), ImVec2(center.x - ring + 3.0f, center.y), red, 1.8f);
		drawList->AddLine(ImVec2(center.x + ring - 3.0f, center.y), ImVec2(center.x + ring + 5.0f, center.y), red, 1.8f);
	}
	else
	{
		// ---- 腰撃ち用：APEXのような、四方に分散する4本の線 ----
		// diffusion（拡散量）に応じて4本の線が外側に開いていく（拡散が大きいほど中心からの距離が広がる）
		const float lineLength = 18.0f;							// 4方向の線の長さ（固定）
		const float lineThickness = 2.0f;
		const float baseGap = 30.0f;							// 線と中心との基準となる離れ距離（常時開いている分、演出用の固定値）
		// diffusionは「進行方向からの角度のtan」そのものなので、射影行列のfovScaleY(=1/tan(縦FOV/2))と
		// 画面の高さ/2を掛けることで、実際に弾が散らばる角度と正確に対応するピクセル数へ変換する
		const float gapScale = fovScaleY * (screenHeight * 0.5f);
		const float gap = baseGap + diffusion * gapScale;

		ImU32 crosshairColor = IM_COL32(255, 255, 255, 220);

		// 上
		drawList->AddLine(
			ImVec2(center.x, center.y - gap - lineLength),
			ImVec2(center.x, center.y - gap),
			crosshairColor, lineThickness);
		// 下
		drawList->AddLine(
			ImVec2(center.x, center.y + gap),
			ImVec2(center.x, center.y + gap + lineLength),
			crosshairColor, lineThickness);
		// 左
		drawList->AddLine(
			ImVec2(center.x - gap - lineLength, center.y),
			ImVec2(center.x - gap, center.y),
			crosshairColor, lineThickness);
		// 右
		drawList->AddLine(
			ImVec2(center.x + gap, center.y),
			ImVec2(center.x + gap + lineLength, center.y),
			crosshairColor, lineThickness);
	}

	// ---- ヒットマーカー：命中した直後だけ、中心の周りに白い×印を出す ----
	// 経過時間で残り時間を減らし、時間が経つほど薄くして消す。真ん中は、中心から離して空けてある
	if (m_hitMarkerTimer > 0.0f)
	{
		m_hitMarkerTimer -= io.DeltaTime;
		if (m_hitMarkerTimer < 0.0f)
		{
			m_hitMarkerTimer = 0.0f;
		}

		const float innerDistance = 14.0f;		// 中心から線の内側の端までの距離（真ん中を空ける分）
		const float markerLength = 14.0f;		// 線の長さ
		const float markerThickness = 3.0f;
		const float alpha = m_hitMarkerTimer / HIT_MARKER_DURATION;	// 1→0（最初が一番濃い）
		const ImU32 markerColor = IM_COL32(255, 255, 255, static_cast<int>(255.0f * alpha));

		// 斜め4方向（×の形）。各方向の単位ベクトルは(±0.707, ±0.707)
		const float diag = 0.70710678f;
		const float dirs[4][2] = { { -diag, -diag }, { diag, -diag }, { -diag, diag }, { diag, diag } };
		for (int i = 0; i < 4; i++)
		{
			const float dx = dirs[i][0];
			const float dy = dirs[i][1];
			drawList->AddLine(
				ImVec2(center.x + dx * innerDistance, center.y + dy * innerDistance),
				ImVec2(center.x + dx * (innerDistance + markerLength), center.y + dy * (innerDistance + markerLength)),
				markerColor, markerThickness);
		}
	}

	// ---- 弾数・命中率（既存のオーバーレイで表示）----
	float accuracy = (m_shotsFired > 0)
		? (static_cast<float>(m_hits) / static_cast<float>(m_shotsFired) * 100.0f)
		: 0.0f;

	ImGui::SetNextWindowPos(ImVec2(20.0f, screenHeight - 90.0f));
	ImGui::SetNextWindowBgAlpha(0.35f);

	ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
		ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs |
		ImGuiWindowFlags_AlwaysAutoResize;

	// 命中率は不要
	/*ImGui::Begin("HUD", nullptr, flags);

	ImGui::Text("Accuracy: %.1f%% (%d / %d)", accuracy, m_hits, m_shotsFired);

	ImGui::End();*/

	// ---- 弾数パネル（画面右下、銃アイコン＋現在弾数/総弾数）----
	// ※このプロジェクトは予備弾数を管理しない仕様（リロードすれば常にマガジン満タンに戻る）ので、
	//   「総弾数」＝マガジン容量（GetMagazineCapacity()）として表示する
	{
		const float panelWidth = 170.0f;
		const float panelHeight = 60.0f;
		const float margin = 20.0f;
		ImVec2 panelPos(screenWidth - panelWidth - margin, screenHeight - panelHeight - margin);

		ImGui::SetNextWindowPos(panelPos);
		ImGui::SetNextWindowSize(ImVec2(panelWidth, panelHeight));
		ImGui::SetNextWindowBgAlpha(0.35f);
		ImGui::Begin("AmmoHUD", nullptr, flags);

		ImVec2 winPos = ImGui::GetWindowPos();
		ImDrawList* ammoDrawList = ImGui::GetWindowDrawList();
		ImU32 iconColor = IM_COL32(255, 255, 255, 230);

		// 銃のアイコンは各武器ごとに用意する
		// レティクル更新時にまとめて変更予定
		// 銃アイコン（テクスチャ素材が無いので、L字型の輪郭線で簡易的な拳銃シルエットを描く）
		// 　左端は上から下まで1本の縦線（グリップの背）、右側は「バレル→グリップ」の
		// 　1段だけの折れ線にする（トリガーガード部分は無し）
		ImVec2 iconOrigin(winPos.x + 12.0f, winPos.y + 10.0f);
		ImVec2 iconPoints[] = {
			ImVec2(iconOrigin.x + 0.0f, iconOrigin.y + 0.0f),
			ImVec2(iconOrigin.x + 38.0f, iconOrigin.y + 0.0f),
			ImVec2(iconOrigin.x + 38.0f, iconOrigin.y + 9.0f),
			ImVec2(iconOrigin.x + 16.0f, iconOrigin.y + 9.0f),
			ImVec2(iconOrigin.x + 16.0f, iconOrigin.y + 30.0f),
			ImVec2(iconOrigin.x + 0.0f, iconOrigin.y + 30.0f),
		};
		ammoDrawList->AddPolyline(iconPoints, IM_ARRAYSIZE(iconPoints), iconColor, ImDrawFlags_Closed, 3.0f);

		// 現在弾数 / 総弾数（マガジン容量）
		// ※アイコン右端（原点+38、線の太さ3.0の分だけさらに外側にはみ出す）と数字が
		// 　くっつかないよう、開始X座標にアイコン右端からの余白を確保しておく
		ImGui::SetCursorPos(ImVec2(58.0f, 6.0f));
		if (weapon.IsReloading())
		{
			ImGui::Text("RELOADING");
		}
		else
		{
			ImGui::SetWindowFontScale(1.6f);
			ImGui::Text("%d", weapon.GetCurrentAmmo());
			ImGui::SetWindowFontScale(1.0f);
			ImGui::SameLine();
			ImGui::Text(" / %d", weapon.GetMagazineCapacity());
		}

		ImGui::End();

		// ---- 武器スロット（弾数パネルのすぐ上。持っている武器を並べ、装備中を明るく、他は暗く出す）----
		// ※ 1丁しか持っていない時も出す（「もう1丁は持っていない」ことが、見て分かるように）
		if (!weapons.empty())
		{
			const float slotHeight = 34.0f;
			const float slotGap = 6.0f;	// 弾数パネルとの間のすき間
			ImGui::SetNextWindowPos(ImVec2(panelPos.x, panelPos.y - slotHeight - slotGap));
			ImGui::SetNextWindowSize(ImVec2(panelWidth, slotHeight));
			ImGui::SetNextWindowBgAlpha(0.35f);
			ImGui::Begin("WeaponSlotHUD", nullptr, flags);

			ImGui::SetCursorPos(ImVec2(12.0f, 8.0f));
			for (int i = 0; i < static_cast<int>(weapons.size()); ++i)
			{
				const bool equipped = (i == equippedIndex);
				const ImVec4 color = equipped ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : ImVec4(0.55f, 0.55f, 0.55f, 0.8f);
				if (i > 0)
				{
					ImGui::SameLine();
				}
				ImGui::TextColored(color, "%d %s", i + 1, weapons[i]->GetDisplayName());
			}

			ImGui::End();
		}
	}
}