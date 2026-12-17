#include "Arms.h"
#include "../system/CShader.h"
#include "../system/MeshManager.h"		// ShaderManagerがこのファイルに定義されている
#include "../system/renderer.h"
#include "../system/CTexture.h"
#include <memory>
#include "../system/DebugUI.h"


void Arms::Init(const ArmsAnimPaths& animPaths)
{
	// ---- ① シェーダーを登録する（まだ登録されていなければ）----
	// ボーンによる変形（スキニング）に対応したシェーダーを使う必要がある。
	// 通常のvertexLightingVSは「動かない静的モデル」専用で、ボーン行列を
	// 考慮しないため、腕モデルに使うとパーツがバラバラな位置に表示されてしまう。
	// vertexLightingOneSkinVSは、CAnimationObjectが計算したボーン行列
	// （BoneCombMatrix）を読み取って、頂点をボーンに追従させて変形させる。
	if (ShaderManager::Get<CShader>("ShaderViewModelAnim") == nullptr)
	{
		std::unique_ptr<CShader> shader = std::make_unique<CShader>();
		shader->Create(
			"shader/vertexLightingOneSkinVS.hlsl",
			"shader/vertexLightingPS.hlsl"
		);
		ShaderManager::Register<CShader>("ShaderViewModelAnim", std::move(shader));
	}

	// ---- ② 腕モデル（メッシュ＋ボーン構造）を読み込む ----
	// CAnimationMeshBlender::Load()は内部でCStaticMesh::Load()と同じ仕組みを使い、
	// 頂点データに加えて「どのボーンに、どれくらいの重みで影響されるか」という
	// スキニング情報・ボーンの階層構造を一緒に読み込む。
	m_ArmMesh.Load(
		"assets/model/viewmodel/FP_Arms.fbx",
		"assets/model/viewmodel");

	// ---- ③ テクスチャを手動で読み込んで、強制的に貼り付ける ----
	// 本来はLoad()の中でfbxに埋め込まれたテクスチャパスを解決するが、
	// このモデルはパスが壊れている（"."といった空同然の値になっている）ため、
	// 自前で解決を行う。重複しない正しいパスを直接指定して読み込み、
	// マテリアルに強制的にセットしている（ForceSetDiffuseTextureは今回の
	// ステップのために追加したエンジン側の関数）。
	// マテリアルインデックス0：このモデルにはマテリアルが1つしかないため固定値。
	std::unique_ptr<CTexture> armTexture = std::make_unique<CTexture>();
	armTexture->Load("assets/model/viewmodel/FPS_Arms_Albedo.png");
	m_ArmMesh.ForceSetDiffuseTexture(0, std::move(armTexture));

	// 静止ポーズ用のアニメーションを読み込む
	m_BasePoseData.LoadAnimation(
		animPaths.basePose,
		"BasePose");

	// Fire・Reloadアニメーションを読み込んでおく
	// ※BasePoseと同じCAnimationDataインスタンス（内部はImporter）を使い回すと、
	//   ReadFile()を呼ぶたびに前回読み込んだデータが破棄されてしまい、
	//   後からアクセスするとクラッシュする。3つとも別々のインスタンスにする必要がある
	m_FireData.LoadAnimation(
		animPaths.fire,
		"Fire");
	m_ReloadData.LoadAnimation(
		animPaths.reload,
		"Reload");

	m_BasePoseAnim = m_BasePoseData.GetAnimation("BasePose", 0);
	m_FireAnim = m_FireData.GetAnimation("Fire", 0);
	m_ReloadAnim = m_ReloadData.GetAnimation("Reload", 0);

	// 動作確認用
	assert(m_FireAnim != nullptr);
	assert(m_ReloadAnim != nullptr);

	aiAnimation* basePose = m_BasePoseAnim;
	m_ArmMesh.SetCurentAnimation(basePose);

	// ---- ④ CAnimationObjectと結び付ける ----
	// CAnimationObjectは「どのメッシュのボーン行列を計算するか」を
	// このポインタで管理し、Update()/Draw()の中でこのメッシュを操作する。
	m_AnimObject.SetAnimationMesh(&m_ArmMesh);
	m_AnimObject.Init();
}

void Arms::Update(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	if (m_ArmAnimState == ArmAnimState::Idle)
	{
		// ---- 静止ポーズ：フレームを0に固定し続ける ----
		// ※CAnimationMesh::Update()自体はフレーム計算が常にループする仕様のため、
		//   時間経過をそのまま与えると、BasePose内の別コマに勝手に進んでしまう。
		//   dt=0を与えることで、常にフレーム0（静止用ポーズ）を保持する。
		m_AnimObject.ResetFrame(0.0f);
		m_AnimObject.Update(0.0f);
	}
	else
	{
		// ワンショットアニメーション（Fire/Reload）再生中
		m_ArmAnimTimer += deltaSeconds;

		aiAnimation* currentOneShot = (m_ArmAnimState == ArmAnimState::Fire) ? m_FireAnim : m_ReloadAnim;
		float duration = GetAnimationDurationSeconds(currentOneShot);

		float effectiveDuration = (m_ArmAnimState == ArmAnimState::Fire) ? (duration / 1.8f) : duration;

		// リロードは、武器側のリロード時間（PlayReloadで渡された秒数）で再生しきる
		const bool fitReload = (m_ArmAnimState == ArmAnimState::Reload && m_ReloadPlaySeconds > 0.0f && duration > 0.0f);
		if (fitReload)
		{
			effectiveDuration = m_ReloadPlaySeconds;
		}

		if (m_ArmAnimTimer >= effectiveDuration)
		{
			// 再生が終わったら、静止ポーズに戻す
			m_ArmAnimState = ArmAnimState::Idle;
			m_ArmMesh.SetCurentAnimation(m_BasePoseAnim);
			m_AnimObject.ResetFrame(0.0f);
			m_AnimObject.Update(0.0f);
		}
		else
		{
			// ---- フレーム速度を、アニメーション自体の速度に変換する ----
			float ticksPerSecond = (currentOneShot != nullptr && currentOneShot->mTicksPerSecond > 0.0)
				? static_cast<float>(currentOneShot->mTicksPerSecond)
				: 24.0f;

			// Fireは動きが強めで目立ちにくいため、再生速度を上げて生々しさを出す
			// ※Reloadは、アニメーションの長さ ÷ リロード時間 の速度にして、リロード時間ぴったりに再生しきる
			float playbackSpeed = (m_ArmAnimState == ArmAnimState::Fire) ? 1.8f : 1.0f;
			if (fitReload)
			{
				playbackSpeed = duration / m_ReloadPlaySeconds;
			}

			m_AnimObject.Update(deltaSeconds * ticksPerSecond * playbackSpeed);
		}
	}
}

void Arms::PlayFire()
{
	m_debugFireCallCount++;
	m_ArmAnimState = ArmAnimState::Fire;
	m_ArmAnimTimer = 0.0f;
	m_ArmMesh.SetCurentAnimation(m_FireAnim);
	m_AnimObject.ResetFrame(0.0f);	// 必ずアニメーションの最初から再生する
}

void Arms::PlayReload(float playSeconds)
{
	m_ArmAnimState = ArmAnimState::Reload;
	m_ArmAnimTimer = 0.0f;
	m_ReloadPlaySeconds = playSeconds;
	m_ArmMesh.SetCurentAnimation(m_ReloadAnim);
	m_AnimObject.ResetFrame(0.0f);	// 必ずアニメーションの最初から再生する
}

void Arms::ResetAnimation()
{
	// 発砲・リロードの途中でも、静止ポーズへ戻す（Update の「再生が終わった時」と同じ戻し方）
	m_ArmAnimState = ArmAnimState::Idle;
	m_ArmAnimTimer = 0.0f;
	m_ArmMesh.SetCurentAnimation(m_BasePoseAnim);
	m_AnimObject.ResetFrame(0.0f);
	m_AnimObject.Update(0.0f);
}

float Arms::GetAnimationDurationSeconds(const aiAnimation* anim) const
{
	if (anim == nullptr || anim->mTicksPerSecond <= 0.0)
	{
		return 0.0f;
	}
	return static_cast<float>(anim->mDuration / anim->mTicksPerSecond);
}

void Arms::Draw(const Matrix4x4& worldMatrix)
{
	// 受け取ったワールド行列をそのままレンダラーにセットする。
	// カメラに合わせた位置・向きの計算は、呼び出し元（Player）の責務。
	Matrix4x4 worldmtx = worldMatrix;
	Renderer::SetWorldMatrix(&worldmtx);

	ShaderManager::Get<CShader>("ShaderViewModelAnim")->SetGPU();

	// ボーン行列（BoneCombMatrix）をGPUの定数バッファへ反映し、
	// メッシュを描画する。この「ボーン行列→GPUモデル描画」の流れが
	// あるからこそ、頂点がボーンに追従して正しい形に変形される。
	m_AnimObject.Draw();
}