#include "ResultPanel.h"

#include "MenuUI.h"

#include <cstdio>	// snprintf

namespace ResultPanel
{
	void Draw(const Content& content)
	{
		ImDrawList* drawList = ImGui::GetForegroundDrawList();
		const ImVec2 screen = ImGui::GetIO().DisplaySize;
		const float s = MenuUI::GetScale();

		// 画面全体を、薄暗くする
		drawList->AddRectFilled(ImVec2(0.0f, 0.0f), screen, IM_COL32(0, 0, 0, 150));

		// 中央の灰色の箱
		const ImVec2 center(screen.x * 0.5f, screen.y * 0.5f);
		const ImVec2 half(330.0f * s, 290.0f * s);
		drawList->AddRectFilled(ImVec2(center.x - half.x, center.y - half.y), ImVec2(center.x + half.x, center.y + half.y), IM_COL32(70, 70, 70, 240));

		// 見出しと、点数（大きく）
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 30.0f * s, ImVec2(center.x, center.y - half.y + 52.0f * s), MenuUI::Gray(1.0f), MenuUI::TEXT_RESULT_HEADING, 0.0f);
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 26.0f * s, ImVec2(center.x, center.y - 150.0f * s), MenuUI::Gray(1.0f), content.scoreLabel, 0.0f);

		char scoreText[16];
		snprintf(scoreText, sizeof(scoreText), "%d", content.score);
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Logo, 130.0f * s, ImVec2(center.x, center.y - 50.0f * s), MenuUI::White(1.0f), scoreText, 0.0f);

		// 区切りの線
		const float left = center.x - half.x + 44.0f * s;
		const float right = center.x + half.x - 44.0f * s;
		drawList->AddLine(ImVec2(left, center.y + 28.0f * s), ImVec2(right, center.y + 28.0f * s), IM_COL32(255, 255, 255, 70), 1.0f * s);

		// 命中率・ヘッドショット率（左に名前、右に値）
		const float rowSize = 30.0f * s;
		auto drawRow = [&](float y, const char* label, float percent)
		{
			char valueText[32];
			snprintf(valueText, sizeof(valueText), "%.1f%%", percent);

			const ImVec2 labelExtent = MenuUI::CalcTextSize(MenuUI::FontKind::Body, rowSize, label);
			const ImVec2 valueExtent = MenuUI::CalcTextSize(MenuUI::FontKind::Body, rowSize, valueText);
			MenuUI::DrawTextShadow(drawList, MenuUI::FontKind::Body, rowSize, ImVec2(left, y - labelExtent.y * 0.5f), MenuUI::Gray(1.0f), label, 0.0f);
			MenuUI::DrawTextShadow(drawList, MenuUI::FontKind::Body, rowSize, ImVec2(right - valueExtent.x, y - valueExtent.y * 0.5f), MenuUI::White(1.0f), valueText, 0.0f);
		};
		drawRow(center.y + 76.0f * s, MenuUI::TEXT_RESULT_ACCURACY, content.accuracy);
		drawRow(center.y + 136.0f * s, MenuUI::TEXT_RESULT_HEADSHOT, content.headshotRate);

		// 操作の案内（入力を受け付けるまでは、薄く出す）
		const float hintAlpha = content.acceptsInput ? 1.0f : 0.35f;
		const float hintSize = 24.0f * s;
		const float hintY = center.y + half.y - 46.0f * s;
		const ImVec2 leftExtent = MenuUI::CalcTextSize(MenuUI::FontKind::Body, hintSize, content.leftHint);
		const ImVec2 rightExtent = MenuUI::CalcTextSize(MenuUI::FontKind::Body, hintSize, content.rightHint);
		MenuUI::DrawTextShadow(drawList, MenuUI::FontKind::Body, hintSize, ImVec2(left, hintY - leftExtent.y * 0.5f), MenuUI::White(hintAlpha), content.leftHint, 0.0f);
		MenuUI::DrawTextShadow(drawList, MenuUI::FontKind::Body, hintSize, ImVec2(right - rightExtent.x, hintY - rightExtent.y * 0.5f), MenuUI::White(hintAlpha), content.rightHint, 0.0f);
	}
}
