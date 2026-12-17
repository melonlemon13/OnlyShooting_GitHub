#include	"MoveController.h"
#include "GlobalTuning.h"
#include	"FPSCamera.h"
#include	"Inputmanager.h"
#include	<dinput.h>
#include	<algorithm>

Vector3 MoveController::CalcMoveDelta(uint64_t delta, const FPSCamera& camera, float speedMultiplier)
{
	CInputManager& input = CInputManager::GetInstance();
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// ---- 水平移動（XZ）----
	Vector3 forward = camera.GetForward();
	forward.y = 0.0f;
	forward.Normalize();

	Vector3 right = camera.GetRight();
	right.y = 0.0f;
	right.Normalize();

	Vector3 moveDir(0.0f, 0.0f, 0.0f);
	if (input.IsKeyPressed(DIK_W)) { moveDir += forward; }
	if (input.IsKeyPressed(DIK_S)) { moveDir -= forward; }
	if (input.IsKeyPressed(DIK_D)) { moveDir += right; }
	if (input.IsKeyPressed(DIK_A)) { moveDir -= right; }

	if (moveDir.LengthSquared() > 0.0f)
	{
		moveDir.Normalize();
	}

	// ---- しゃがみ ----
	// Ctrl（左右どちらでも）を押している間は、しゃがむ。Cキーは、押すたびに、しゃがむ・立つを切り替える
	const bool ctrlHeld = input.IsKeyPressed(DIK_LCONTROL) || input.IsKeyPressed(DIK_RCONTROL);
	if (input.IsKeyTriggered(DIK_C))
	{
		m_crouchToggled = !m_crouchToggled;
	}

	// ジャンプの入力（接地中に、Spaceを押した瞬間）
	const bool jumpRequested = m_isGrounded && input.IsKeyTriggered(DIK_SPACE);

	// Ctrlを押していない時に跳ぶと、Cで切り替えたしゃがみを解除する（Ctrlを押していれば、しゃがんだまま跳ぶ）
	if (jumpRequested && !ctrlHeld)
	{
		m_crouchToggled = false;
	}

	// ---- スプリントの意思 ----
	// Shiftを押していて、かつ、前へ進む入力がある時だけ、走ろうとしている（W、または、前斜めの W+A・W+D）。
	// 左右だけ・後ろ・後ろ斜めの入力では、Shiftを押しても、走らない。
	// ※ 「前へ進む入力」は、Wを押していて、Sを押していない時（W と S を同時に押すと、前後が打ち消し合うので、前進ではない）
	const bool forwardInput = input.IsKeyPressed(DIK_W) && !input.IsKeyPressed(DIK_S);
	const bool sprintIntent = input.IsKeyPressed(DIK_LSHIFT) && forwardInput;

	// Cで切り替えたしゃがみ中に、走ろうとした瞬間（意思が、「ない」から「ある」に変わった瞬間）は、しゃがみを解除して、走り出す
	// （Ctrlを押している間は、しゃがんだまま。「意思がある間ずっと」ではなく「変わった瞬間」だけ見るのは、
	//   走りながらCでしゃがんだ時に、すぐ解除されて、しゃがめなくなるのを防ぐため。
	//   左右・後ろだけの入力でShiftを押した時は、走らないので、しゃがみも解除しない）
	if (sprintIntent && !m_prevSprintIntent && !ctrlHeld)
	{
		m_crouchToggled = false;
	}
	m_prevSprintIntent = sprintIntent;

	m_isCrouching = ctrlHeld || m_crouchToggled;

	// しゃがみの度合いを、目標（しゃがむ＝1、立つ＝0）へ、一定の速さで近づける
	const float crouchTarget = m_isCrouching ? 1.0f : 0.0f;
	const float crouchStep = deltaSeconds / GlobalTuning::Get().moveCrouchTransitionSeconds;
	if (m_crouchAmount < crouchTarget)
	{
		m_crouchAmount = (std::min)(crouchTarget, m_crouchAmount + crouchStep);
	}
	else
	{
		m_crouchAmount = (std::max)(crouchTarget, m_crouchAmount - crouchStep);
	}

	// 移動の速さ：しゃがんでいる間は、スプリントできない（しゃがみ歩きだけ）。スプリントは、走ろうとしていて（Shift＋前進入力）、
	// しゃがんでいない時だけ
	float currentSpeed = GlobalTuning::Get().moveWalkSpeed;
	if (!m_isCrouching && sprintIntent)
	{
		currentSpeed *= GlobalTuning::Get().moveSprintMultiplier;
	}
	// しゃがみの度合いに応じて、遅くする（立つ時・しゃがむ時に、速さが、急に変わらないように）
	currentSpeed *= 1.0f - (1.0f - GlobalTuning::Get().moveCrouchSpeedMultiplier) * m_crouchAmount;
	// 持っている武器による、速さの倍率（重い武器ほど、遅い）
	currentSpeed *= speedMultiplier;

	Vector3 horizontalDelta = moveDir * currentSpeed * deltaSeconds;

	// ---- 垂直移動（重力・ジャンプ）----
	if (m_isGrounded)
	{
		// 接地中はSpaceキーでジャンプできる（しゃがんでいても、跳べる。しゃがみの扱いは、上で決めてある）
		if (jumpRequested)
		{
			m_verticalVelocity = GlobalTuning::Get().moveJumpSpeed;
		}
		else
		{
			// 接地中は重力を蓄積させない（地面に張り付かせる）
			m_verticalVelocity = 0.0f;
		}
	}
	else
	{
		// 空中にいる間は重力を加算し続ける
		m_verticalVelocity += GlobalTuning::Get().moveGravity * deltaSeconds;
	}

	float verticalDelta = m_verticalVelocity * deltaSeconds;

	return Vector3(horizontalDelta.x, verticalDelta, horizontalDelta.z);
}