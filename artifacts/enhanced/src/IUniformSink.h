///////////////////////////////////////////////////////////////////////////////
// IUniformSink.h
//
// A small interface for sending values to shader uniforms. The material
// and lighting classes write through this interface instead of calling
// ShaderManager directly. In the running program, ShaderUniformSink passes
// the values to OpenGL. In the unit tests, a recording sink captures them
// so the logic can be tested without opening a window.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include <glm/glm.hpp>
#include <string>

class IUniformSink
{
public:
	virtual ~IUniformSink() = default;

	virtual void SetInt(const std::string& name, int value) = 0;
	virtual void SetFloat(const std::string& name, float value) = 0;
	virtual void SetVec2(const std::string& name, const glm::vec2& value) = 0;
	virtual void SetVec3(const std::string& name, const glm::vec3& value) = 0;
	virtual void SetVec4(const std::string& name, const glm::vec4& value) = 0;
	virtual void SetMat4(const std::string& name, const glm::mat4& value) = 0;
};
