#pragma once

#include <Audio.h>
#include <memory>
#include <array>

class SoundManager
{
public:
	// SEの種類
	enum class SEType
	{
		Gunshot,		// 発砲音
		Kill,			// キル音
		Reload,			// リロード音
		Hit,			// 命中音（的・敵に当たった時）
		HeadshotHit,	// ヘッドショットの命中音
		Max_SE_Types	// SEの最大種類数（enumの最後に置くことで、enum値をそのまま配列のインデックスとして使えるようにする）
	};

	// BGMの種類
	enum class BGMType
	{
		Title,			// タイトル画面の曲
		Max_BGM_Types
	};

	// AudioEngineの生成、SE/BGMファイルの読み込みを行う
	// ゲーム開始時に一度だけ呼ぶ
	static void Init();

	// 毎フレーム呼ぶ必要がある（AudioEngine内部の更新のため。呼び忘れると音が鳴らなくなる）
	static void Update();

	// AudioEngineの破棄
	// ゲーム終了時に一度だけ呼ぶ
	static void Finalize();

	// 指定したSEを1回再生する（同じSEが重なって鳴ってもよい）
	//   音量は、SoundManager.cppの設定表（SE_TABLE）で決めた基準の音量で鳴る。
	//   volumeScale : その基準の音量に掛ける倍率（普段は1.0のまま。武器ごとに少し変えたい時などに使う）
	static void PlaySE(SEType type, float volumeScale = 1.0f);

	// 指定したBGMをループ再生する（既に何か流れていれば止めてから再生する）
	static void PlayBGM(BGMType type);

	// 現在再生中のBGMを止める
	static void StopBGM();

private:
	// AudioEngine本体
	static std::unique_ptr<DirectX::AudioEngine> s_AudioEngine;

	// SE本体
	static std::array<std::unique_ptr<DirectX::SoundEffect>, static_cast<size_t>(SEType::Max_SE_Types)> s_SEList;

	// BGM本体
	static std::array<std::unique_ptr<DirectX::SoundEffect>, static_cast<size_t>(BGMType::Max_BGM_Types)> s_BGMList;

	// 現在再生中のBGMの再生インスタンス（ループ・停止の制御にはSoundEffect本体ではなく専用のインスタンスが要る）
	static std::unique_ptr<DirectX::SoundEffectInstance> s_CurrentBGMInstance;
};