#include "PopupMenu.h"

#include "MenuUI.h"

namespace
{
	// 色（灰色の UI と、白い文字）
	constexpr ImU32 COLOR_DIM = IM_COL32(0, 0, 0, 150);					// 画面全体の、薄暗い覆い
	constexpr ImU32 COLOR_PANEL = IM_COL32(70, 70, 70, 240);				// 箱（終了の確認）
	constexpr ImU32 COLOR_ITEM = IM_COL32(70, 70, 70, 235);				// 項目（通常）
	constexpr ImU32 COLOR_ITEM_HOVER = IM_COL32(222, 222, 222, 255);		// 項目（カーソルが乗っている）
	constexpr ImU32 COLOR_TEXT = IM_COL32(244, 244, 244, 255);				// 文字（通常）
	constexpr ImU32 COLOR_TEXT_HOVER = IM_COL32(28, 28, 28, 255);			// 文字（カーソルが乗っている）
}

void PopupMenu::Open(Layout layout, const char* heading, const char* const* items, int itemCount, const char* hint)
{
	m_Layout = layout;
	m_Heading = heading;
	m_Hint = hint;

	m_ItemCount = (itemCount < MAX_ITEMS) ? itemCount : MAX_ITEMS;
	for (int i = 0; i < m_ItemCount; ++i)
	{
		m_Items[i] = items[i];
	}

	m_Pressed = -1;
	m_Choice = -1;
	m_IsOpen = true;
}

void PopupMenu::Close()
{
	m_IsOpen = false;
	m_Pressed = -1;
	m_Choice = -1;
}

int PopupMenu::TakeChoice()
{
	const int choice = m_Choice;
	m_Choice = -1;
	return choice;
}

void PopupMenu::Draw()
{
	if (!m_IsOpen || m_ItemCount <= 0)
	{
		return;
	}

	ImGuiIO& io = ImGui::GetIO();
	ImDrawList* drawList = ImGui::GetForegroundDrawList();
	const ImVec2 screen = io.DisplaySize;
	const float s = MenuUI::GetScale();

	// 画面全体を、薄暗くする
	drawList->AddRectFilled(ImVec2(0.0f, 0.0f), screen, COLOR_DIM);

	// ---- 各項目の枠を決める ----
	ImVec2 rectMin[MAX_ITEMS];
	ImVec2 rectMax[MAX_ITEMS];

	if (m_Layout == Layout::Column)
	{
		const float width = 440.0f * s;
		const float left = screen.x * 0.5f - width * 0.5f;
		const float rowHeight = 62.0f * s;
		const float gap = 8.0f * s;
		const float totalHeight = rowHeight * m_ItemCount + gap * (m_ItemCount - 1);
		const float top = screen.y * 0.5f - totalHeight * 0.5f;

		for (int i = 0; i < m_ItemCount; ++i)
		{
			const float y = top + (rowHeight + gap) * i;
			rectMin[i] = ImVec2(left, y);
			rectMax[i] = ImVec2(left + width, y + rowHeight);
		}

		// 見出し（リストの上）と、案内（リストの下）。どちらも、中央に揃える
		if (m_Heading != nullptr)
		{
			MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 34.0f * s, ImVec2(screen.x * 0.5f, top - 48.0f * s), MenuUI::Gray(1.0f), m_Heading, 0.0f);
		}
		if (m_Hint != nullptr)
		{
			MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 22.0f * s, ImVec2(screen.x * 0.5f, top + totalHeight + 40.0f * s), MenuUI::Gray(0.8f), m_Hint, 0.0f);
		}
	}
	else
	{
		// 中央の灰色の箱
		const ImVec2 center(screen.x * 0.5f, screen.y * 0.5f);
		const ImVec2 half(300.0f * s, 120.0f * s);
		drawList->AddRectFilled(ImVec2(center.x - half.x, center.y - half.y), ImVec2(center.x + half.x, center.y + half.y), COLOR_PANEL);

		if (m_Heading != nullptr)
		{
			MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Heading, 30.0f * s, ImVec2(center.x, center.y - half.y + 52.0f * s), COLOR_TEXT, m_Heading, 0.0f);
		}

		// 横に並んだボタン
		const float padding = 28.0f * s;
		const float buttonHeight = 62.0f * s;
		const float buttonWidth = (half.x * 2.0f - padding * (m_ItemCount + 1)) / m_ItemCount;
		const float buttonTop = center.y + half.y - padding - buttonHeight;
		for (int i = 0; i < m_ItemCount; ++i)
		{
			const float x = center.x - half.x + padding + (buttonWidth + padding) * i;
			rectMin[i] = ImVec2(x, buttonTop);
			rectMax[i] = ImVec2(x + buttonWidth, buttonTop + buttonHeight);
		}

		// 案内（箱の下）
		if (m_Hint != nullptr)
		{
			MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, 22.0f * s, ImVec2(center.x, center.y + half.y + 36.0f * s), MenuUI::Gray(0.8f), m_Hint, 0.0f);
		}
	}

	// ---- マウス：どの項目に、カーソルが乗っているか ----
	int hovered = -1;
	for (int i = 0; i < m_ItemCount; ++i)
	{
		if (io.MousePos.x >= rectMin[i].x && io.MousePos.x <= rectMax[i].x &&
			io.MousePos.y >= rectMin[i].y && io.MousePos.y <= rectMax[i].y)
		{
			hovered = i;
		}
	}

	// ボタンを押した時の項目を覚え、離した時に、同じ項目の上にカーソルがあれば、選ばれたことにする
	if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		m_Pressed = hovered;
	}
	if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
	{
		if (hovered >= 0 && hovered == m_Pressed)
		{
			m_Choice = hovered;
		}
		m_Pressed = -1;
	}

	// ---- 項目を描く ----
	const float textSize = 30.0f * s;
	for (int i = 0; i < m_ItemCount; ++i)
	{
		const bool isHovered = (i == hovered);
		drawList->AddRectFilled(rectMin[i], rectMax[i], isHovered ? COLOR_ITEM_HOVER : COLOR_ITEM);

		const ImU32 textColor = isHovered ? COLOR_TEXT_HOVER : COLOR_TEXT;
		const float centerY = (rectMin[i].y + rectMax[i].y) * 0.5f;

		// 文字は、項目の中央に置く
		MenuUI::DrawTextCentered(drawList, MenuUI::FontKind::Body, textSize, ImVec2((rectMin[i].x + rectMax[i].x) * 0.5f, centerY), textColor, m_Items[i], 0.0f);
	}
}
