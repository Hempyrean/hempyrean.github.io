///////////////////////////////////////////////////////////////////////////////
// RecordingUniformSink.h
//
// A test double for IUniformSink. It stores every value written to it so
// tests can check what would have been sent to the shader, without
// needing an OpenGL window.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "IUniformSink.h"

#include <map>
#include <string>

class RecordingUniformSink : public IUniformSink
{
public:
	void SetInt(const std::string& name, int value) override { ints[name] = value; ++writes; }
	void SetFloat(const std::string& name, float value) override { floats[name] = value; ++writes; }
	void SetVec2(const std::string& name, const glm::vec2& value) override { vec2s[name] = value; ++writes; }
	void SetVec3(const std::string& name, const glm::vec3& value) override { vec3s[name] = value; ++writes; }
	void SetVec4(const std::string& name, const glm::vec4& value) override { vec4s[name] = value; ++writes; }
	void SetMat4(const std::string& name, const glm::mat4& value) override { mat4s[name] = value; ++writes; }

	std::map<std::string, int> ints;
	std::map<std::string, float> floats;
	std::map<std::string, glm::vec2> vec2s;
	std::map<std::string, glm::vec3> vec3s;
	std::map<std::string, glm::vec4> vec4s;
	std::map<std::string, glm::mat4> mat4s;
	int writes = 0;
};
