#pragma once

#include <d3d11.h>
#include <vector>
#include <functional>
#include "../Application.h"

#include "imGui/imgui.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"

class DebugUI {
    static std::vector<std::function<void(void)>> m_debugfunction;
    static std::vector<std::function<void(void)>> m_overlayfunction;
    static float m_fadeAlpha;   // 画面全体を覆う黒い幕の濃さ（0：なし、1：真っ暗）
    static float m_loadingProgress;   // ロード画面の進み（0〜1）。負の値なら、ロード画面は出さない
public:

    // 登録済みの表示関数の一式（通常のものと、最前面のもの）。シーンごとに預けるために使う
    struct FunctionSet
    {
        std::vector<std::function<void(void)>> debug;
        std::vector<std::function<void(void)>> overlay;
    };

    static void Init(ID3D11Device* device, ID3D11DeviceContext* context);

    // デバッグ表示関数の登録
    static void RedistDebugFunction(std::function<void(void)> f);

    // 最前面の表示関数の登録（ポーズ画面・結果の画面など）。
    // 通常の表示関数（プレイヤーの照準など）が、全部描かれたあとに実行されるので、画面全体を覆う UI を、確実に、他の描画より手前に出せる
    static void RedistOverlayFunction(std::function<void(void)> f);

    // 登録済みのデバッグ表示関数（最前面のものも含む）をすべて解除する
    // シーン切り替え時に呼ぶことで、破棄済みオブジェクトのthisを握ったままの
    // ラムダが残り続けてダングリングポインタになる問題を防ぐ
    static void ClearDebugFunctions();

    // 登録済みの表示関数を、全部取り出して、空にする（シーンごとに預ける時に使う）
    static FunctionSet TakeFunctions();

    // TakeFunctions で取り出した一式を、戻す（今の登録は、置き換わる）
    static void PutFunctions(FunctionSet&& functions);

    // ロード画面（黒い背景に、中央にタイトルロゴ、右下に「Loading」の文字と進行バー）を、出す・消す
    //   progress：進み（0〜1）。負の値で、消す。出している間は、登録済みの表示関数は実行しない（ロード画面だけを描く）
    //   幕（SetFadeAlpha）より手前に描く
    static void SetLoadingProgress(float progress);

    // 画面全体を覆う黒い幕の濃さを決める（0：なし、1：真っ暗）。シーン切り替えの暗転で使う
    // 幕は、Render() の最後に、全ての UI より手前に描かれる
    static void SetFadeAlpha(float alpha);

    static void Render();

    static void DisposeUI();
};

