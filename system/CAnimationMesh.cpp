#include	<iostream>
#include	"CAnimationMesh.h"
#include	"utility.h"
#include	<cmath>

void CAnimationMesh::SetCurentAnimation(aiAnimation* currentanimation) {
	m_CurrentAnimation = currentanimation;
}

// ノードツリー表示(debug用)
static void DispNodeTree(CTreeNode<std::string>* ptree)
{
	std::cout << ptree->m_nodedata << std::endl;

	for (unsigned int n = 0; n < ptree->m_children.size(); n++)
	{
		DispNodeTree(ptree->m_children[n].get());
	}
}

void CAnimationMesh::Draw()
{
	// メッシュ描画
	m_StaticMeshRenderer.Draw();
}


void CAnimationMesh::Load(std::string filename, std::string texturedirectory)
{
	// メッシュ読み込み
	CStaticMesh::Load(filename, texturedirectory);

	// アニメーションデータ(ASSIMP用）
	std::unordered_map<std::string, GM31::GE::myAssimp::BONE> assimp_BoneDictionary{};	// 20240714 DX化

	// ボーン辞書取得（ボーン名をキーにしてボーン情報が取れる）
	assimp_BoneDictionary = GM31::GE::myAssimp::GetBoneDictionary();					// 20240714 DX化

	for (auto& asimpbone : assimp_BoneDictionary) {										// 20240714 DX化
		BONE dxbone;																	// 20240714 DX化	

		dxbone.meshname = asimpbone.second.meshname;									// 20240714 DX化
		dxbone.armaturename = asimpbone.second.armaturename;							// 20240714 DX化
		dxbone.bonename = asimpbone.second.bonename;									// 20240714 DX化
		dxbone.idx = asimpbone.second.idx;												// 20240714 DX化

		dxbone.OffsetMatrix = utility::aiMtxToDxMtx(asimpbone.second.OffsetMatrix);
		dxbone.AnimationMatrix = Matrix4x4::Identity;										// 20240714 DX化
		dxbone.Matrix = Matrix4x4::Identity;												// 20240714 DX化

		dxbone.weights.clear();															// 20240714 DX化
		for (auto& asimpweight : asimpbone.second.weights)								// 20240714 DX化	
		{
			WEIGHT dxweight;															// 20240714 DX化			
			dxweight.bonename = asimpweight.bonename;									// 20240714 DX化
			dxweight.meshname = asimpweight.meshname;									// 20240714 DX化
			dxweight.vertexindex = asimpweight.vertexindex;								// 20240714 DX化
			dxweight.weight = asimpweight.weight;										// 20240714 DX化
			dxbone.weights.push_back(dxweight);											// 20240714 DX化		
		}																				// 20240714 DX化

		m_BoneDictionary[asimpbone.first] = dxbone;										// 20240714 DX化
	}

	// ボーン名ツリー取得
	m_AssimpNodeNameTree = GM31::GE::myAssimp::GetBoneNameTree();

	// レンダラ初期化
	m_StaticMeshRenderer.Init(*this);

}

// 階層構造を考慮したボーンコンビネーション行列を更新
// ※修正：以前はここでm_BoneDictionary[ptree->m_nodedata]（operator[]）を使っていたが、
//   root/spine/camera/ctrl_*などの「スキニングに使わない制御ノード」まで辞書に
//   自動登録されてしまい、それらが全員デフォルト値のidx=0を持つせいで、
//   本来idx=0の本物のボーンとGPU側の配列スロット（BoneCombMtx[0]）を奪い合ってしまい、
//   ハッシュの走査順次第でどちらかが上書きされて消える、という不具合の原因になっていた。
//   これを避けるため、m_BoneDictionaryへのアクセスはfind()のみにし、
//   見つかった場合（＝本物のスキニング用ボーンの場合）だけ書き込むようにしている。
//   制御ノード自身の変形は、localpose（引数）から直接計算して、子ノードへの伝播だけに使う。
void CAnimationMesh::UpdateBoneMatrix(
	CTreeNode<std::string>* ptree,
	Matrix4x4 matrix,
	const std::unordered_map<std::string, SRTQ>& localpose)
{
	// このノード自身のローカル変形行列を求める
	// ※localposeには、制御ノードも含めた全ノード分のアニメーションデータが入っている
	Matrix4x4 animationMatrix = Matrix4x4::Identity;
	auto poseIt = localpose.find(ptree->m_nodedata);
	if (poseIt != localpose.end())
	{
		const SRTQ& srtq = poseIt->second;
		Matrix4x4 scalemtx = Matrix4x4::CreateScale(srtq.scale);
		Matrix4x4 rotmtx = Matrix4x4::CreateFromQuaternion(srtq.quat);
		Matrix4x4 transmtx = Matrix4x4::CreateTranslation(srtq.pos);
		animationMatrix = scalemtx * rotmtx * transmtx;
	}

	// 自分の姿勢を表す行列を作成（親からの伝播を含む）
	Matrix4x4 mybonemtx = animationMatrix * matrix;

	// ---- m_BoneDictionaryに登録されている「本物のスキニング用ボーン」の場合だけ、
	//      Matrix（GPU書き込み用）とWorldMatrix（外部アタッチ用）を更新する ----
	auto boneIt = m_BoneDictionary.find(ptree->m_nodedata);
	if (boneIt != m_BoneDictionary.end())
	{
		BONE& bone = boneIt->second;

		bone.AnimationMatrix = animationMatrix;

		// ボーンオフセット行列×ボーンアニメーション行列×親ボーンオフセット行列
		bone.Matrix = bone.OffsetMatrix * bone.AnimationMatrix * matrix;

		// ---- 追加：OffsetMatrixを含まない「今このボーンが実際にどこにあるか」を保存する ----
		// GetBoneWorldMatrix()経由で、銃などの追従アタッチに使われる
		bone.WorldMatrix = mybonemtx;
	}

	// 子ノードに対して再帰的に処理
	// ※本物のボーンかどうかに関わらず、制御ノードの子にも必ず正しく行列を伝える
	for (unsigned int n = 0; n < ptree->m_children.size(); n++)
	{
		UpdateBoneMatrix(ptree->m_children[n].get(), mybonemtx, localpose);
	}
}

// 時刻timeを挟む、前後2つのキーを探す（aiVectorKey / aiQuatKey 共通）
// i0 = 手前のキー、i1 = 次のキー、rate = 2つのキーの間のどのあたりか（0〜1）
// ※ 最初のキーより前・最後のキーより後は、端のキーに固定する（i0 == i1、rate = 0）
template<typename KEY>
static void FindKeyPair(const KEY* keys, unsigned int num, double time,
	unsigned int& i0, unsigned int& i1, float& rate)
{
	if (num <= 1 || time <= keys[0].mTime)
	{
		i0 = 0; i1 = 0; rate = 0.0f;
		return;
	}
	if (time >= keys[num - 1].mTime)
	{
		i0 = num - 1; i1 = num - 1; rate = 0.0f;
		return;
	}

	unsigned int i = 0;
	while (i + 1 < num && keys[i + 1].mTime <= time)
	{
		i++;
	}
	i0 = i;
	i1 = i + 1;

	double span = keys[i1].mTime - keys[i0].mTime;
	rate = (span > 0.0) ? static_cast<float>((time - keys[i0].mTime) / span) : 0.0f;
}

// ローカルポーズ生成
// ※ CurrentFrameは小数のまま受け取り、前後のキーの間を補間する（60fpsでもカクつかないように）
void CAnimationMesh::BuildLocalPoseMap(
	const aiAnimation* animationdata,
	float CurrentFrame,
	std::unordered_map<std::string, SRTQ>& localposemap)
{
	// アニメーションデータ取得
	const aiAnimation* animation = animationdata;

	// アニメーションの長さを超えた分は、先頭へ戻す（ループ再生用）
	double time = static_cast<double>(CurrentFrame);
	if (animation->mDuration > 0.0 && time > animation->mDuration)
	{
		time = fmod(time, animation->mDuration);
	}

	// ボーン数分ループしてボーン行列を作成
	for (unsigned int c = 0; c < animation->mNumChannels; c++)
	{
		aiNodeAnim* nodeAnim = animation->mChannels[c];

		// 回転：前後2つのキーを球面補間（slerp）する
		unsigned int r0 = 0, r1 = 0;
		float rrate = 0.0f;
		FindKeyPair(nodeAnim->mRotationKeys, nodeAnim->mNumRotationKeys, time, r0, r1, rrate);
		const aiQuaternion& rotA = nodeAnim->mRotationKeys[r0].mValue;
		const aiQuaternion& rotB = nodeAnim->mRotationKeys[r1].mValue;
		Quaternion qa(rotA.x, rotA.y, rotA.z, rotA.w);
		Quaternion qb(rotB.x, rotB.y, rotB.z, rotB.w);
		Quaternion r = Quaternion::Slerp(qa, qb, rrate);

		// 位置：前後2つのキーを直線補間（lerp）する
		unsigned int p0 = 0, p1 = 0;
		float prate = 0.0f;
		FindKeyPair(nodeAnim->mPositionKeys, nodeAnim->mNumPositionKeys, time, p0, p1, prate);
		const aiVector3D& posA = nodeAnim->mPositionKeys[p0].mValue;
		const aiVector3D& posB = nodeAnim->mPositionKeys[p1].mValue;
		Vector3 t = Vector3::Lerp(Vector3(posA.x, posA.y, posA.z), Vector3(posB.x, posB.y, posB.z), prate);

		// assimp SRT=>DX版　SRT
		Vector3 s = { 1.0f,1.0f,1.0f };		// 20240714 DX化

		SRTQ srtq;
		srtq.scale = s;
		srtq.pos = t;
		srtq.rot = Vector3(0, 0, 0);
		srtq.quat = r;

		localposemap[nodeAnim->mNodeName.C_Str()] = srtq;
	}
}

// アニメーションの更新
void CAnimationMesh::Update(BoneCombMatrix& bonecombarray, float CurrentFrame)
{
	// アニメーションデータ取得
	aiAnimation* animation = m_CurrentAnimation;

	// ローカルポーズを生成（制御ノードも含めた全ノード分）
	std::unordered_map<std::string, SRTQ> localpose;
	BuildLocalPoseMap(
		m_CurrentAnimation,
		CurrentFrame,
		localpose);

	UpdateBoneMatrix(&m_AssimpNodeNameTree, Matrix4x4::Identity, localpose);		// 20240714 DX化	

	// ボーンコンビネーション行列の配列をセット
	for (const auto& bone : m_BoneDictionary)
	{
		bonecombarray.ConstantBufferMemory.BoneCombMtx[bone.second.idx] = bone.second.Matrix.Transpose();	// 20240714 DX化
	}
}