# Only Shooting

撃った時の手触りを作り込んだ FPS です。DirectX 11 / C++20 で、ゲームエンジンを使わずに作っています。
就職作品（志望方向：アプリケーションプログラマー）。

- 制作：西原 琉太
- 作品概要動画（字幕つき）：https://youtu.be/7adl0HLlf6g
- 実プレイ動画：https://youtu.be/nA5rcQilxGc
- 資料（Google Sites）：https://sites.google.com/view/only-shooting
- 遊ぶには：右の **Releases**（https://github.com/melonlemon13/OnlyShooting_GitHub/releases/tag/v1.0）から、zip をダウンロードして展開し、`OnlyShooting.exe` を起動（Windows 10 / 11、x64）

> このリポジトリは公開されています（学校と、選考先の企業に見せるために公開しています）。
> 他人が作った素材（Mixamo・RetroWeaponPack・効果音ラボ・Pixabay など）を含みます。素材そのものの再配布が禁止されているものがあるので、**素材を取り出して、再配布したり、ほかの作品に使ったりしないでください**。出どころとライセンスは「素材とライセンス」を見てください。

## 作品について

「撃った瞬間の感覚」を最優先にした FPS です。APEX Legends で、射撃がいちばん面白いと感じた部分を、自分で作り込むことを目的にしています。

作り込んだところ

- **反動**：連射の n 発目の動きを、あらかじめ決めたパターンで持つ。乱数に頼らない。跳ね上がった銃は、バネで戻る。腰撃ちと覗き込み（ADS）で、別の値
- **マズルフラッシュ**：オレンジから白へ、3 枚の画像を切り替える
- **弾道**：光の筋が、実際の弾に付いて飛ぶ（見えるけれど、目立ち過ぎない形）
- **当たった時**：ヒットマーカー、頭と通常で別の命中音、ダメージ数字、Bot の体力バー、被弾の反応と倒れる動き
- **ADS とリロード**：ホロサイトを覗ける。リロードでマガジンが抜けて入る。持っていない武器は自動でリロード
- **調整ツール**：ImGui / ImGuizmo で自作。武器・全体設定・Bot の値を、ゲームを動かしたまま変えて、ini に保存できる

遊べるもの

- 射撃訓練場：的と Bot を、好きなだけ撃てる
- フリックチャレンジ：60 秒で、青い的だけを撃つ。自己ベストを保存
- 武器：ピストル、アサルトライフル

## 操作

| 入力 | 動き |
|---|---|
| WASD | 移動 |
| マウス | 視点 |
| 左クリック | 射撃 |
| 右クリック | ADS（覗き込み） |
| R | リロード |
| 1・2 | 武器の切り替え |
| Shift | ダッシュ（前進時） |
| Space | ジャンプ |
| Ctrl 長押し／C | しゃがみ |
| E | チャレンジの台を操作 |
| ESC | ポーズ（再開・タイトルへ・終了） |

## 動作環境

- Windows 10 / 11（x64）、DirectX 11 が動く GPU
- 入力：キーボードとマウス

## ビルド方法

### 必要なもの

- Visual Studio 2022 以降（C++ デスクトップ開発。プラットフォームツールセット v143）
- DirectX Tool Kit：`C:\directxtk` に置く（`include` と `lib\x64\Debug`・`lib\x64\Release`）
- Assimp：`C:\assimp\5.2.5`（Debug 用）と `C:\assimp\6.0.2`（Release 用）に置く（それぞれ `include` と `lib`）

場所を変える場合は、`*.vcxproj` の `IncludePath` と `LibraryPath` を直してください。

### 構成

| 構成 | 内容 |
|---|---|
| Debug | 数値調整用。調整パネルあり。提出には使わない |
| Release | 提出用。最適化あり、静的ランタイム（/MT）。調整パネルなし |

プラットフォームは **x64**。ソリューション（`.slnx`）を VS で開いて、構成と x64 を選んでビルドします。
Release をビルドしたら、`assimp-vc143-mt.dll` を、実行ファイルと同じ場所に置いてください（このリポジトリの直下にあります）。実行時は `assets`・`shader`・`weapon_tuning.ini` も、実行ファイルと同じ場所から読み込みます。

> プロジェクト名やファイル名に、授業のひな形の名前（`20260420-01-GM11-ひな形(VS2026)`、`20260627-GM31-車 wall`）が残っています。

## フォルダ構成

| フォルダ | 内容 |
|---|---|
| `system/` | 描画・メッシュ・アニメーション・入力などの共通の部品（`system/imgui/` は Dear ImGui と ImGuizmo） |
| `gameobject/` | プレイヤー、武器、Bot、的、弾、エフェクトなどのゲームの物 |
| `scene/` | タイトル、訓練場、ロード画面などの場面 |
| `shader/` | HLSL のシェーダー |
| `assets/` | モデル、画像、音、フォント |

## 使っている技術

- DirectX 11、HLSL、C++20
- DirectX Tool Kit、Assimp（FBX の読み込み・スケルタルアニメーション）、stb_image
- Dear ImGui、ImGuizmo（調整ツール）

## 素材とライセンス

出どころとライセンスは、`素材クレジット.txt` にまとめています。

- CC BY のモデル（EoTech EXPS3-0 by valterjherson1、Low Poly | Holographic Sight by VyrianStudios）：作者名と配布元を明記しています
- CC0：Kenney Particle Pack、Poly Haven（砂・崖・空）
- OFL：Noto Sans JP
- 再配布に条件がある素材：Mixamo（Y Bot とアニメーション）、RetroWeaponPack_V1（kuptchi）、効果音ラボ、Pixabay の効果音

## 生成AI の利用

Claude（Anthropic）を、素材探し・作成と、コーディングに使いました。
