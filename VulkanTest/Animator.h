#pragma once

#include "glm_config.h"
//#include <glm/fwd.hpp>
//#include <glm/glm.hpp>
//#include <glm/gtc/quaternion.hpp>
//#include <glm/gtc/matrix_transform.hpp>

#include "items/EntityInterface.h"
#include "animation/AnimatorStruct.h"

#include <vector>
#include <iostream>

class Animator
{
public:

	Animator();

	void initialize(EntityInterface& item);
	void update(float deltaTime, EntityInterface& item);

	AnimatorStruct::GlobalSkeleton globalSkeleton{};
	std::vector<glm::mat4> globalBoneMatrices;

private:


	glm::vec3 InterpolatePosition(const AnimatorStruct::AnimatorChannel& channel, float time);
	glm::quat InterpolateRotation(const AnimatorStruct::AnimatorChannel& channel, float time);
	glm::vec3 InterpolateScale(const AnimatorStruct::AnimatorChannel& channel, float time);

	void computeLocalTransforms(EntityInterface& item);
	void computeGlobalTransforms(EntityInterface& item);
	void computeFinalMatrices(EntityInterface& item);

};

