#include "DebugCamera.h"
#include "../Application.h"

#include <algorithm>
#include <cmath>

void DebugCamera::Update(float deltaYaw, float deltaPitch, float zoomDelta)
{
	m_yaw += deltaYaw;
	m_pitch += deltaPitch;

	// 真上・真下でひっくり返らないよう制限
	m_pitch = std::clamp(m_pitch, -ORBIT_PITCH_LIMIT, ORBIT_PITCH_LIMIT);

	m_distance -= zoomDelta;	// zoomDelta が + のとき近づく
	m_distance = std::clamp(m_distance, ORBIT_MIN_DIST, ORBIT_MAX_DIST);
}

void DebugCamera::Reset()
{
	m_yaw = ORBIT_INIT_YAW;
	m_pitch = ORBIT_INIT_PITCH;
	m_distance = ORBIT_INIT_DIST;
}

Matrix4x4 DebugCamera::GetViewMatrix() const
{
	// yaw/pitch から「カメラが向く方向(pivot へ向かう向き)」を作る
	float cosPitch = cosf(m_pitch);
	Vector3 viewDir(
		sinf(m_yaw) * cosPitch,
		sinf(m_pitch),
		cosf(m_yaw) * cosPitch);
	viewDir.Normalize();

	// カメラ位置は pivot から viewDir の逆方向に distance だけ離れた点
	Vector3 camPos = m_pivot - viewDir * m_distance;

	return DirectX::XMMatrixLookAtLH(
		camPos,
		m_pivot,
		Vector3(0.0f, 1.0f, 0.0f));
}

Matrix4x4 DebugCamera::GetProjMatrix() const
{
	float fov = DirectX::XMConvertToRadians(ORBIT_FOV_DEG);
	float aspect = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());

	return DirectX::XMMatrixPerspectiveFovLH(fov, aspect, ORBIT_NEAR_CLIP, ORBIT_FAR_CLIP);
}
