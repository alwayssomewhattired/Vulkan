#pragma once
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>

#include <vector>
#include <stdexcept>

#include "Texture.h"
#include "animation/AnimatorStruct.h"

class Vertex;
class Devices;
class CommandBuffer;
class Texture;

// | a class of some buffer stuff
class Buffer
{
public:
	Buffer(Devices& devices, CommandBuffer& commandBuffer);

	void createIndexAndVertexBuffer();
	void createIndexBuffer(const std::vector<Vertex>& triangleVertices, VkBuffer& indexBuffer,
		VkDeviceMemory& indexBufferMemory);
	void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer,
		VkDeviceMemory& bufferMemory);
	void createVertexBuffer(const std::vector<Vertex>& triangleVertices,
		std::vector<VkBuffer>& triangleVertexBufferManager,
		std::vector<VkDeviceMemory>& triangleVertexBufferMemoryManager);
	void createSSBO(std::vector<Texture::ItemMaterial>& globalItemMaterials);
	void createBonesSSBO(std::vector<glm::mat4>& globalFinalBoneMatrices);
	void updateBonesSSBO(const std::vector<glm::mat4>& globalFinalBoneMatrices);

	VkBuffer globalVertexBuffer;
	VkBuffer globalIndexBuffer;

	std::vector<Vertex> globalVertices;
	std::vector<uint32_t> globalIndices;

	// | holds current vertex offset wheh processing files
	uint32_t globalVertexOffsetTracker = 0;
	uint32_t globalIndexOffsetTracker = 0;


	VkBuffer materialSSBO;
	VkDeviceMemory materialSSBOMemory;

	VkBuffer animationSSBO;
	VkDeviceMemory animationSSBOMemory;
	void* mappedBonesPtr = nullptr;


private:
	Devices& m_Devices;
	CommandBuffer& m_CommandBuffer;
};

