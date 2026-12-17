#include "ViewModel.h"
#include "CShader.h"
#include "MeshManager.h"		// ShaderManagerがこのファイルに定義されている
#include "renderer.h"
#include <memory>

void ViewModel::DrawGun(const Matrix4x4& worldMatrix, CStaticMeshRenderer& gunRenderer)
{
	Matrix4x4 worldmtx = worldMatrix;

	// 銃は動かない静的モデルなので、通常の（ボーン変形をしない）シェーダーを使う
	// ※vertexLightingではこのモデルが真っ黒になる問題があり、unlitTextureに変更して対応している
	if (ShaderManager::Get<CShader>("ShaderViewModelStatic") == nullptr)
	{
		std::unique_ptr<CShader> shader = std::make_unique<CShader>();
		shader->Create(
			"shader/unlitTextureVS.hlsl",
			"shader/unlitTexturePS.hlsl"
		);
		ShaderManager::Register<CShader>("ShaderViewModelStatic", std::move(shader));
	}
	ShaderManager::Get<CShader>("ShaderViewModelStatic")->SetGPU();

	// 銃モデル自体はもう持っていないので、呼び出し元（Player）から
	// 装備中のWeaponのレンダラーを渡してもらい、それを描画する。
	// ※ Draw(world) 経由にすることで、スライドなどサブセット個別のローカル行列が効くようになる
	//   （ローカルを設定していないサブセットは world がそのまま掛かるので従来と同じ）
	gunRenderer.Draw(worldmtx);
}