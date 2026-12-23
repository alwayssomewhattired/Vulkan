#pragma once


#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#include <cstdint>
#include <chrono>

#include "EntityInterface.h"
#include "../Vertex.hpp"
#include "../glm_config.h"
#include "../Texture.h"
#include "../GPUTexture.h"
#include "../PhysXEngine.h"


class Home : public EntityInterface
{

public:

	void updatePC() override;

};

