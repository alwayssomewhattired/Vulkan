#pragma once

#include <PxPhysicsAPI.h>
#include <glm/fwd.hpp>

#include "../glm_config.h"

#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#include <cstdint>
#include <vector>

#include "../Vertex.hpp"
#include "../Texture.h"
#include "../animation/AnimatorStruct.h"

class Item {
public:
	std::vector<VkBuffer> vertexBuffers;
};

// | blueprint for all items
struct ItemInterface {

	// | per mesh data
	// | 
	// | each element of each vector is in order
	// |
	// | only fill data when no cache present
	struct MeshData {

		std::vector<std::vector<Vertex>> vertices;
		std::vector<std::vector<uint32_t>> indices;

		std::vector<size_t> vertexCount;

		std::vector<uint32_t> meshOffset;

		// | DO add to index buffer values
		// | DONT byte offset into vertex buffer because we already offset indices
		std::vector<uint32_t> vertexOffset;

		std::vector<uint32_t> indexCount;
	};

	MeshData meshData;

	uint32_t vertexCount = 0;
	uint32_t indexCount = 0;

	struct MaterialData {

		// | item-owned materials
		std::vector<Texture::ItemMaterial> itemMaterials;

		std::string optionalTexturePath;

		// | indexing: frame * materials.size() + materialIdx
		std::vector<VkDescriptorSet> descriptorSets;

		// | contiguous (material index + frame)
		std::vector<VkBuffer> materialUniformBuffers;
		std::vector<VkDeviceMemory> materialUniformBuffersMemory;
		std::vector<void*> materialUniformBuffersMapped;

		// | indices to globalItemMaterials
		std::vector<uint32_t> materialIndices;
	};

	MaterialData materialData;

	// bones
	//

	//
	AnimatorStruct::Skeleton skeleton;

	float currentTimeAnim = 0.0f;

	std::vector<glm::mat4> localTransforms;
	std::vector<glm::mat4> globalTransforms;

	AnimatorStruct::AnimatorData animatorData;

	struct ModelMatrix {
		alignas(16) glm::mat4 model;
	};

	ModelMatrix modelMatrix;

	struct alignas(16) MaterialUBO {
		glm::vec4 baseColorFactor;
	};
	
	virtual void updatePC() = 0;

	bool hasCollision = false;
	physx::PxRigidStatic* collisionBody = nullptr;

	// | These two vecs should be stored PER MESH
	// | NOT PER MODEL
	glm::vec3 center;
	glm::vec3 extents;

	virtual ~ItemInterface() = default;
};