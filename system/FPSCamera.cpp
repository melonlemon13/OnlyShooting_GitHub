#include	"FPSCamera.h"
#include	"renderer.h"
#include	"../Application.h"
#include	<algorithm>
#include	<cmath>

void FPSCamera::Init(const Vector3& eyePosition)
{
	m_eyePosition = eyePosition;
	m_yaw = 0.0f;
	m_pitch = 0.0f;
}

void FPSCamera::Update(float deltaYaw, float deltaPitch)
{
	// ---- マウスで反動を打ち消した分は、反動の蓄積（あとで自動で戻す量）から引く ----
	// ※ 引かないと、引き下げた分と、自動の戻りが二重になり、撃ち止めた後に、撃つ前より下へ引かれてしまう
	if (deltaPitch < 0.0f && m_recoilPitch > 0.0f)
	{
		m_recoilPitch -= std::min(m_recoilPitch, -deltaPitch);
	}
	if (deltaYaw * m_recoilYaw < 0.0f)	// 蓄積と逆向きに動かした時だけ
	{
		const float cancel = std::min(fabsf(m_recoilYaw), fabsf(deltaYaw));
		m_recoilYaw += (m_recoilYaw > 0.0f) ? -cancel : cancel;
	}

	m_yaw += deltaYaw;
	m_pitch += deltaPitch;

	// 真上・真下付近で視点がひっくり返らないように制限する
	m_pitch = std::clamp(m_pitch, -PITCH_LIMIT, PITCH_LIMIT);

	// yawが際限なく大きくならないように±PIの範囲に収める
	if (m_yaw > PI) { m_yaw -= TWO_PI; }
	if (m_yaw < -PI) { m_yaw += TWO_PI; }
}

Vector3 FPSCamera::GetForward() const
{
	// yaw（Y軸回転）→ pitch（X軸回転）の順で前方ベクトルを算出する
	// ※ 呼吸の揺れ（m_swayYaw / m_swayPitch）を足した向きを返す。真上・真下付近で、ひっくり返らないように、縦は制限する
	const float yaw = m_yaw + m_swayYaw;
	const float pitch = std::clamp(m_pitch + m_swayPitch, -PITCH_LIMIT, PITCH_LIMIT);
	float cosPitch = cosf(pitch);

	Vector3 forward;
	forward.x = sinf(yaw) * cosPitch;
	forward.y = sinf(pitch);
	forward.z = cosf(yaw) * cosPitch;
	forward.Normalize();

	return forward;
}

Vector3 FPSCamera::GetRight() const
{
	// DirectX::XMMatrixLookAtLH内部と同じ計算式（Up × Forward）で求める
	// ※もし左右の移動（Aキー/Dキー）が逆に感じる場合は、ここの外積の順序を入れ替えて調整する
	Vector3 forward = GetForward();
	Vector3 up(0.0f, 1.0f, 0.0f);

	Vector3 right = up.Cross(forward);
	right.Normalize();

	return right;
}

void FPSCamera::Draw()
{
	// ---- 動作確認用：描画行列が外部から差し替えられている場合はそれを使う ----
	// ※ ビューモデルの位置計算は GetForward()/GetEyePosition() を使い続けるので影響しない
	if (m_hasRenderOverride)
	{
		m_viewmtx = m_overrideView;
		m_projmtx = m_overrideProj;
		Renderer::SetViewMatrix(&m_viewmtx);
		Renderer::SetProjectionMatrix(&m_projmtx);
		return;
	}

	// 正面を取得
	Vector3 forward = GetForward();
	Vector3 lookAt = m_eyePosition + forward;

	// ビュー変換行列を作成
	m_viewmtx =
		DirectX::XMMatrixLookAtLH(
			m_eyePosition,
			lookAt,
			Vector3(0.0f, 1.0f, 0.0f));	// 上方向（他のCameraクラスと合わせる）

	Renderer::SetViewMatrix(&m_viewmtx);

	// プロジェクション行列を作成
	// FPSは見える範囲が広い方が自然なので、標準Cameraの45度より広げて90度にしている
	// ADS時は武器のズーム倍率で視野を狭める(m_zoomMultiplierが1.0なら腰撃ちと同じ)
	float fieldOfView = DirectX::XMConvertToRadians(FIELD_OF_VIEW_DEG / m_zoomMultiplier);

	float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());

	m_projmtx =
		DirectX::XMMatrixPerspectiveFovLH(
			fieldOfView,
			aspectRatio,
			NEAR_PLANE,
			FAR_PLANE);

	Renderer::SetProjectionMatrix(&m_projmtx);
}

void FPSCamera::ApplyViewmodelProjection(float nearPlane) const
{
	// 動作確認用の描画差し替え中は、周回カメラのプロジェクションをそのまま使う
	// （周回カメラは離れた位置から見るのでビューモデル用のニアクリップ縮めは不要）
	if (m_hasRenderOverride)
	{
		Matrix4x4 projmtx = m_overrideProj;
		Renderer::SetProjectionMatrix(&projmtx);
		return;
	}

	// ビューモデルは常にカメラのすぐ近くにしか描かれないため、
	// 通常のFAR_PLANE(10000)をそのまま使うとnear:farの比率が極端になり、
	// 深度値の精度不足でGPU側の描画が破綻する。ビューモデル用に短いfar値を別に用意する
	constexpr float VIEWMODEL_FAR_PLANE = 10.0f;

	float fieldOfView = DirectX::XMConvertToRadians(FIELD_OF_VIEW_DEG / m_zoomMultiplier);
	float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());

	Matrix4x4 viewmodelProjmtx =
		DirectX::XMMatrixPerspectiveFovLH(fieldOfView, aspectRatio, nearPlane, VIEWMODEL_FAR_PLANE);

	Renderer::SetProjectionMatrix(&viewmodelProjmtx);
}

void FPSCamera::RestoreProjection() const
{
	Matrix4x4 projmtx = m_projmtx;
	Renderer::SetProjectionMatrix(&projmtx);
}

void FPSCamera::AddRecoil(float pitch, float yaw)
{
	// すぐには足さず、未適用の反動として溜める（UpdateRecoil が、毎フレーム少しずつ視点へ足す）
	m_pendingRecoilPitch += pitch;
	m_pendingRecoilYaw += yaw;

	// 撃ったら、戻りは中断する（残りは、次に戻り始める時に、まとめて戻す）
	m_recoveryDuration = 0.0f;
}

void FPSCamera::UpdateRecoil(float deltaSeconds, float kickSeconds)
{
	if (m_pendingRecoilPitch == 0.0f && m_pendingRecoilYaw == 0.0f &&
		m_movingRecoilPitch == 0.0f && m_movingRecoilYaw == 0.0f)
	{
		return;
	}

	// 2段の指数的な近づき方（時定数は、1段あたり kickSeconds の半分）。
	// 時間 deltaSeconds ぶんを、式で正確に進めるので、フレームレートに依存しない
	const float stageTime = std::max(kickSeconds * 0.5f, 0.001f);
	const float ratio = deltaSeconds / stageTime;
	const float decay = expf(-ratio);

	// 戻り値：今回、視点へ足す量
	auto advance = [ratio, decay](float& pending, float& moving)
	{
		const float before = pending + moving;
		moving = (moving + pending * ratio) * decay;
		pending *= decay;

		// ほぼ残っていない時は、残りを全部足して終わらせる（いつまでも、微小な値が残らないように）
		constexpr float SETTLE = 0.00001f;	// ラジアン（約0.0006°）
		if (fabsf(pending) + fabsf(moving) < SETTLE)
		{
			pending = 0.0f;
			moving = 0.0f;
		}
		return before - (pending + moving);
	};

	const float pitch = advance(m_pendingRecoilPitch, m_movingRecoilPitch);
	const float yaw = advance(m_pendingRecoilYaw, m_movingRecoilYaw);
	ApplyRecoil(pitch, yaw);
}

void FPSCamera::ApplyRecoil(float pitch, float yaw)
{
	// ---- 縦 ----
	// 蓄積済みの反動量 + 今回加える量が、視点の限界角度（PITCH_LIMIT）を超えないようにする
	float allowedPitch = pitch;
	if (m_recoilPitch + pitch > PITCH_LIMIT)
	{
		allowedPitch = PITCH_LIMIT - m_recoilPitch;
		if (allowedPitch < 0.0f)
		{
			allowedPitch = 0.0f;
		}
	}

	m_pitch += allowedPitch;
	m_recoilPitch += allowedPitch;

	// ---- 横 ----
	// 横方向は視点の限界角度が無い（Update()側で±PIに正規化される）ため、そのまま加える
	m_yaw += yaw;
	m_recoilYaw += yaw;
}

void FPSCamera::RecoverRecoil(float minSeconds, float maxSeconds, float fullAngle, float deltaSeconds)
{
	if (m_recoilPitch == 0.0f && m_recoilYaw == 0.0f)
	{
		m_recoveryDuration = 0.0f;
		return;
	}

	// ---- 戻り始め：残りの量から、戻る時間を決める ----
	if (m_recoveryDuration <= 0.0f)
	{
		const float amount = sqrtf(m_recoilPitch * m_recoilPitch + m_recoilYaw * m_recoilYaw);
		const float t = (fullAngle > 0.0f) ? std::clamp(amount / fullAngle, 0.0f, 1.0f) : 1.0f;
		m_recoveryDuration = std::max(minSeconds + (maxSeconds - minSeconds) * t, 0.001f);
		m_recoveryElapsed = 0.0f;
	}

	// 進み具合（0〜1）を、始めと終わりがゆっくりの曲線にする（3t²−2t³）
	auto ease = [](float s) { return s * s * (3.0f - 2.0f * s); };
	const float before = ease(std::min(m_recoveryElapsed / m_recoveryDuration, 1.0f));
	m_recoveryElapsed += deltaSeconds;
	const bool finished = m_recoveryElapsed >= m_recoveryDuration;
	const float after = finished ? 1.0f : ease(m_recoveryElapsed / m_recoveryDuration);

	// 「残りのうち、今回戻す割合」にして戻す。
	// ※ 途中でマウスを引き下げて、蓄積が減った時（Update）も、残りに対して、同じ進み方になる
	const float fraction = (finished || before >= 1.0f) ? 1.0f : (after - before) / (1.0f - before);
	const float pitch = finished ? m_recoilPitch : m_recoilPitch * fraction;
	const float yaw = finished ? m_recoilYaw : m_recoilYaw * fraction;

	m_pitch -= pitch;
	m_yaw -= yaw;
	m_recoilPitch -= pitch;
	m_recoilYaw -= yaw;

	if (finished)
	{
		m_recoveryDuration = 0.0f;
	}
}