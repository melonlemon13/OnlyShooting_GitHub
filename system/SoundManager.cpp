#include "SoundManager.h"

// ---- SEの設定表（音のバランスは、ここで一括して調整する）----
// 並び順は、SoundManager::SEType と同じにすること（添え字としてそのまま使うため）
namespace
{
	struct SEInfo
	{
		const wchar_t* file;	// 音のファイル
		float volume;			// 基準の音量（1.0が元の音量）
	};

	const SEInfo SE_TABLE[] =
	{
		{ L"assets/sound/universfield-pistol-shot-278821.wav",		0.2f },	// Gunshot：発砲音。命中音がかき消されないよう、小さめにしている
		{ L"assets/sound/打撃1.wav",								1.0f },	// Kill：キル音
		{ L"assets/sound/melbeebelbee-gun-full-reload-384507.wav",	1.0f },	// Reload：リロード音
		{ L"assets/sound/pixabay-punch-impact-hit.wav",				1.0f },	// Hit：命中音（通常）
		{ L"assets/sound/pixabay-hammer-steel-impact.wav",			1.0f },	// HeadshotHit：命中音（ヘッドショット）
	};

	// SEType を増やしたのに、表への追加を忘れた時に、コンパイルエラーで気づけるようにする
	static_assert(
		sizeof(SE_TABLE) / sizeof(SE_TABLE[0]) == static_cast<size_t>(SoundManager::SEType::Max_SE_Types),
		"SE_TABLE の数が SoundManager::SEType と合っていません");
}

// staticメンバ変数の定義
std::unique_ptr<DirectX::AudioEngine> SoundManager::s_AudioEngine;
std::array<std::unique_ptr<DirectX::SoundEffect>, static_cast<size_t>(SoundManager::SEType::Max_SE_Types)> SoundManager::s_SEList;
std::array<std::unique_ptr<DirectX::SoundEffect>, static_cast<size_t>(SoundManager::BGMType::Max_BGM_Types)> SoundManager::s_BGMList;
std::unique_ptr<DirectX::SoundEffectInstance> SoundManager::s_CurrentBGMInstance;

void SoundManager::Init()
{
	// AudioEngineを生成する（DirectXTK Audioで音を鳴らすには必ず必要）
	DirectX::AUDIO_ENGINE_FLAGS eflags = DirectX::AudioEngine_Default;
#ifdef _DEBUG
	eflags |= DirectX::AudioEngine_Debug;
#endif
	s_AudioEngine = std::make_unique<DirectX::AudioEngine>(eflags);

	// SEの読み込み（設定表の順に、全部読み込む）
	for (size_t i = 0; i < s_SEList.size(); i++)
	{
		s_SEList[i] = std::make_unique<DirectX::SoundEffect>(s_AudioEngine.get(), SE_TABLE[i].file);
	}

	// GMの読み込み
}

void SoundManager::Update()
{
	// AudioEngineは毎フレーム更新が必要（呼び忘れると音が鳴らなくなることがある）
	if (s_AudioEngine)
	{
		s_AudioEngine->Update();
	}
}

void SoundManager::Finalize()
{
	s_CurrentBGMInstance.reset();

	for (auto& se : s_SEList)
	{
		se.reset();
	}
	for (auto& bgm : s_BGMList)
	{
		bgm.reset();
	}

	s_AudioEngine.reset();
}

void SoundManager::PlaySE(SEType type, float volumeScale)
{
	const size_t index = static_cast<size_t>(type);
	auto& se = s_SEList[index];
	if (se)
	{
		// 設定表の基準の音量に、呼び出し側の倍率を掛けて鳴らす（ピッチ・パンは、元のまま・中央で固定）
		se->Play(SE_TABLE[index].volume * volumeScale, 0.0f, 0.0f);
	}
}

void SoundManager::PlayBGM(BGMType type)
{
	// 既に何か流れていれば先に止める
	// フェード処理とか入れたい
	StopBGM();

	auto& bgm = s_BGMList[static_cast<size_t>(type)];
	if (bgm)
	{
		s_CurrentBGMInstance = bgm->CreateInstance();
		s_CurrentBGMInstance->Play(true);
	}
}

void SoundManager::StopBGM()
{
	if (s_CurrentBGMInstance)
	{
		s_CurrentBGMInstance->Stop();
		s_CurrentBGMInstance.reset();
	}
}