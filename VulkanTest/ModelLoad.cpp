
#include <tiny_gltf.h>

#include "ModelLoad.h"
#include "Constants.h"

#include <cstdint>
#include <stdexcept>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#include <functional>
#include <iostream>
#include <string.h>
#include <utility>

#include "Vertex.hpp"

// | transports model data from cpu to gpu storage
ModelLoad::ModelLoad(
	VkDevice device,
	VkPhysicalDevice physicalDevice,
	VkCommandPool commandPool,
	VkQueue graphicsQueue,
	Buffer& buffer,
	CommandBuffer& commandBuffer,
	Texture& texture,
	Animator& animator
) 
	: device(device),
	physicalDevice(physicalDevice),
	commandPool(commandPool),
	graphicsQueue(graphicsQueue),
	m_Buffer(buffer),
	m_CommandBuffer(commandBuffer),
	m_Texture(texture),
	m_Animator(animator)
{
}

glm::mat4 ModelLoad::convert(const aiMatrix4x4& m)
{
	return glm::transpose(glm::mat4(
		m.a1, m.a2, m.a3, m.a4,
		m.b1, m.b2, m.b3, m.b4,
		m.c1, m.c2, m.c3, m.c4,
		m.d1, m.d2, m.d3, m.d4
	));
}

glm::vec3 ModelLoad::convert(const aiVector3D& v)
{
	return glm::vec3(v.x, v.y, v.z);
}

glm::quat ModelLoad::convert(const aiQuaternion& q)
{
	return glm::quat(q.w, q.x, q.y, q.z);
}

// | modifies indices to match its place in our global buffer
void ModelLoad::indexExtractor(aiMesh* mesh, ItemInterface& item, uint32_t currentGlobalVerticesSize)
{
	auto& globalIndices = m_Buffer.globalIndices;

	for (uint32_t i = 0; i < mesh->mNumFaces; i++) {
		const aiFace& face = mesh->mFaces[i];
		for (uint32_t j = 0; j < face.mNumIndices; j++) {
			auto finalIndex = face.mIndices[j] + currentGlobalVerticesSize;
			globalIndices.push_back(finalIndex);
		}
	}

}

void ModelLoad::vertexExtractor(aiMesh* mesh, ItemInterface& item)
{
	auto& globalVertices = m_Buffer.globalVertices;

	glm::vec3 min(FLT_MAX);
	glm::vec3 max(-FLT_MAX);

	item.meshData.vertexCount.push_back(mesh->mNumVertices);

	for (uint32_t i = 0; i < mesh->mNumVertices; i++) {

		Vertex vertex{};
		vertex.pos = {
			mesh->mVertices[i].x,
			mesh->mVertices[i].y,
			mesh->mVertices[i].z
		};

		vertex.normal = {
			mesh->mNormals[i].x,
			mesh->mNormals[i].y,
			mesh->mNormals[i].z
		};

		if (mesh->mTextureCoords[0]) {
			vertex.texCoord = {
				mesh->mTextureCoords[0][i].x,
				mesh->mTextureCoords[0][i].y
			};
		}

		// | default color (white)
		vertex.color = glm::vec3(1.0f);

		if (mesh->mTangents) {
			vertex.tangent = {
				mesh->mTangents[i].x,
				mesh->mTangents[i].y,
				mesh->mTangents[i].z
			};
		}
		else {
			vertex.tangent = { 0.0f, 0.0f, 0.0f };
		}

		if (mesh->mBitangents) {
			vertex.bitangent = {
				mesh->mBitangents[i].x,
				mesh->mBitangents[i].y,
				mesh->mBitangents[i].z
			};
		}
		else {
			vertex.bitangent = { 0.0f, 0.0f, 0.0f };
		}


		min.x = std::min(min.x, vertex.pos.x);
		min.y = std::min(min.y, vertex.pos.y);
		min.z = std::min(min.z, vertex.pos.z);

		max.x = std::max(max.x, vertex.pos.x);
		max.y = std::max(max.y, vertex.pos.y);
		max.z = std::max(max.z, vertex.pos.z);

		globalVertices.push_back(std::move(vertex));

	}

	glm::vec3 center = (min + max) * 0.5f;
	glm::vec3 extents = (max - min) * 0.5f;

	item.center = center;
	item.extents = extents;

}

// | Mutates 'vertices' and 'indices' and 'vertexCount' params
void ModelLoad::modelFileParse(
	const aiScene* scene, aiMesh* mesh, size_t& vertexCount, 
	std::vector<Vertex>& globalVertices, VkIndexType& indexType, std::vector<uint32_t>& globalIndices,
	ItemInterface& classReference, const uint32_t meshOffset, const uint32_t globalVertexOffset) 
{
	// | bones

	auto& bones = m_Animator.globalSkeleton.bones;
	auto& boneMap = classReference.skeleton.boneMap;
	auto& globalInverseTransform = classReference.skeleton.globalInverseTransform;
	globalInverseTransform = glm::inverse(convert(scene->mRootNode->mTransformation));

	static int globalBoneIndex;
	classReference.skeleton.offset = bones.size();

	for (uint32_t i = 0; i < mesh->mNumBones; i++) {
		aiBone* aiBone = mesh->mBones[i];
		std::string name = aiBone->mName.C_Str();

		if (boneMap.find(name) == boneMap.end()) {
			globalBoneIndex = bones.size();
			boneMap[name] = globalBoneIndex;
			

			AnimatorStruct::Bone bone;
			bone.inverseBindMatrix = convert(aiBone->mOffsetMatrix);
			bone.name = name;
			bones.push_back(bone);
		}
		else
		{
			globalBoneIndex = boneMap[name];

		}

		// process vertex weights
		for (uint32_t w = 0; w < aiBone->mNumWeights; w++) {
			aiVertexWeight weight = aiBone->mWeights[w];

			int vertexID = weight.mVertexId;
			float value = weight.mWeight;

			//std::cout << globalVertexOffset << "\n";
			//std::cout << globalVertices.size() << "\n";
			//std::cout << vertexID << "\n";
			addBoneWeight(globalVertices[vertexID + globalVertexOffset], globalBoneIndex, value);
			//std::cout << "fuck you \n";
		}
	}
	classReference.skeleton.count = bones.size() - classReference.skeleton.offset;

	// | Animator
	if (scene->HasAnimations()) {
		// | selects animation from list
		aiAnimation* animator = scene->mAnimations[0];
		classReference.animatorData.channels.reserve(animator->mNumChannels);

		for (uint32_t i = 0; i < animator->mNumChannels; i++)
		{

			aiNodeAnim* channel = animator->mChannels[i];

			std::string nodeName = channel->mNodeName.C_Str();

			AnimatorStruct::AnimatorChannel animChannel;

			for (uint32_t k = 0; k < channel->mNumPositionKeys; k++)
			{
				aiVectorKey key = channel->mPositionKeys[k];

				animChannel.positions.push_back({
					(float)key.mTime,
					convert(key.mValue)
					});
			}

			for (uint32_t k = 0; k < channel->mNumRotationKeys; k++)
			{
				aiQuatKey key = channel->mRotationKeys[k];

				animChannel.rotations.push_back({
					(float)key.mTime,
					convert(key.mValue)
					});
			}

			for (uint32_t k = 0; k < channel->mNumScalingKeys; k++)
			{
				aiVectorKey key = channel->mScalingKeys[k];

				animChannel.scales.push_back({
					(float)key.mTime,
					convert(key.mValue)
					});
			}

			classReference.animatorData.channels[nodeName] = animChannel;
		}

		classReference.animatorData.duration = (float)animator->mDuration;
		classReference.animatorData.ticksPerSecond =
			animator->mTicksPerSecond != 0.0
			? (float)animator->mTicksPerSecond
			: 25.0f; // fallback

	}


	aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

	m_Texture.buildGPUMaterial(scene, material, mesh->mMaterialIndex, classReference, meshOffset);
	
}

void ModelLoad::addBoneWeight(Vertex& v, int boneID, float weight) {

	for (int i = 0; i < 4; i++) {

		if (v.weights[i] == 0.0f) {
			v.boneIDs[i] = boneID;
			v.weights[i] = weight;
			return;
		}
	}
}

void ModelLoad::loadModel(const std::string& path, ItemInterface& classReference, const bool isCache) {

	auto& globalVertices = m_Buffer.globalVertices;
	uint32_t& globalVertexOffsetTracker = m_Buffer.globalVertexOffsetTracker;
	//std::cout << globalVertexOffsetTracker << "\n" << globalVertices.size() << "\n";

	uint32_t& globalIndexOffsetTracker = m_Buffer.globalIndexOffsetTracker;
	auto& globalIndices = m_Buffer.globalIndices;
	VkIndexType indexType = Constants::INDEX_TYPE;

	Assimp::Importer importer;

	const aiScene* scene = importer.ReadFile(
		path,
		aiProcess_Triangulate |
		aiProcess_GenNormals |
		aiProcess_CalcTangentSpace |
		aiProcess_JoinIdenticalVertices |
		aiProcess_FlipUVs |
		aiProcess_LimitBoneWeights
	);

	if (!scene || !scene->HasMeshes()) {
		throw std::runtime_error(importer.GetErrorString());
	}
	classReference.materialData.itemMaterials.resize(scene->mNumMaterials);

	size_t totalSceneVertices = 0;
	size_t totalSceneIndices = 0;


	for (uint32_t i = 0; i < scene->mNumMeshes; i++) {
		totalSceneVertices += scene->mMeshes[i]->mNumVertices;
		totalSceneIndices += scene->mMeshes[i]->mNumFaces * 3;
	}

	classReference.vertexCount = totalSceneVertices;
	classReference.indexCount = totalSceneIndices;

	//std::cout << totalSceneVertices << "\n" << scene->m


	for (uint32_t i = 0; i < scene->mNumMeshes; i++) {

		aiMesh* mesh = scene->mMeshes[i];

		// | zero because we offset globalIndices instead
		classReference.meshData.vertexOffset.push_back(0);

		if (!isCache) {
			std::cout << "tell me how \n";
			globalVertices.reserve(totalSceneVertices);
			globalIndices.reserve(totalSceneIndices);
			vertexExtractor(mesh, classReference);
			indexExtractor(mesh, classReference, globalVertexOffsetTracker);
		}

		size_t meshVertexCount = mesh->mNumVertices;

		size_t meshIndicesCount = 0;
		for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
			meshIndicesCount += mesh->mFaces[i].mNumIndices;
		}

		modelFileParse(scene, mesh, meshVertexCount, globalVertices, indexType, globalIndices, 
			classReference, i, globalVertexOffsetTracker);
		classReference.meshData.meshOffset.push_back(globalIndexOffsetTracker);
		classReference.meshData.indexCount.push_back(meshIndicesCount);

		std::cout << globalVertexOffsetTracker << " and size: " << globalVertices.size() << "\n";
		std::cout << "in modelLoad: " << classReference.vertexCount << "\n";
		//std::cout << "in modelLoad mesh vertex: " << meshVertexCount << "\n";


		globalVertexOffsetTracker += meshVertexCount;
		globalIndexOffsetTracker += meshIndicesCount;

	}

	processNode(scene->mRootNode, -1, classReference);
}

// | currently only processes nodes that are bones
// - make this process the ENTIRE node tree
void ModelLoad::processNode(aiNode* node, int parentIndex, ItemInterface& classReference)
{

	auto& boneMap = classReference.skeleton.boneMap;
	auto& bones = m_Animator.globalSkeleton.bones;

	std::string name = node->mName.C_Str();

	auto it = boneMap.find(name);
	if (it != boneMap.end())
	{
		int index = it->second;


		bones[index].localBindTransform = convert(node->mTransformation);
		bones[index].parentIndex = parentIndex;

		for (uint32_t i = 0; i < node->mNumChildren; i++)
		{
			processNode(node->mChildren[i], index, classReference);
		}
		return;
	}

	for (uint32_t i = 0; i < node->mNumChildren; i++)
	{
		processNode(node->mChildren[i], parentIndex, classReference);
	}

}