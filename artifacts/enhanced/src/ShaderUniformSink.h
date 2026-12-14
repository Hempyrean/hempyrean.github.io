///////////////////////////////////////////////////////////////////////////////
// ShaderUniformSink.h
//
// Connects the IUniformSink interface to the SNHU ShaderManager so that
// values written by the material and lighting classes reach OpenGL.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "IUniformSink.h"
#include "ShaderManager.h"

class ShaderUniformSink : public IUniformSink
{
public:
	explicit ShaderUniformSink(ShaderManager& shader) : m_shader(shader) {}

	void SetInt(const std::string& name, int value) override { m_shader.setIntValue(name, value); }
	void SetFloat(const std::string& name, float value) override { m_shader.setFloatValue(name, value); }
	void SetVec2(const std::string& name, const glm::vec2& value) override { m_shader.setVec2Value(name, value); }
	void SetVec3(const std::string& name, const glm::vec3& value) override { m_shader.setVec3Value(name, value); }
	void SetVec4(const std::string& name, const glm::vec4& value) override { m_shader.setVec4Value(name, value); }
	void SetMat4(const std::string& name, const glm::mat4& value) override { m_shader.setMat4Value(name, value); }

private:
	ShaderManager& m_shader;
};
