#include "LoadingScreen.h"

#include "DebugUI.h"
#include "renderer.h"
#include "../Application.h"

#include <algorithm>

bool LoadingScreen::s_Active = false;
float LoadingScreen::s_Done = 0.0f;

void LoadingScreen::Begin()
{
	s_Active = true;
	s_Done = 0.0f;
	DrawFrame();
}

void LoadingScreen::Advance(float weight)
{
	if (!s_Active)
	{
		return;
	}

	s_Done += weight;
	DrawFrame();
}

void LoadingScreen::End()
{
	if (!s_Active)
	{
		return;
	}

	// 100% の画面を1枚見せてから、終わる
	s_Done = WEIGHT_TOTAL;
	DrawFrame();

	s_Active = false;
	DebugUI::SetLoadingProgress(-1.0f);
}

void LoadingScreen::DrawFrame()
{
	// 読み込みの間も、ウィンドウが「応答なし」にならないようにする
	Application::PumpMessages();

	DebugUI::SetLoadingProgress((std::min)(s_Done / WEIGHT_TOTAL, 1.0f));

	// ゲームの描画（game.cpp の gamedraw）と同じ手順で、1枚描く。ロード画面の間は、シーンの描画は、無い
	Renderer::Begin();
	DebugUI::Render();
	Renderer::End();
}
