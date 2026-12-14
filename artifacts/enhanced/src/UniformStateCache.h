///////////////////////////////////////////////////////////////////////////////
// UniformStateCache.h
//
// Sends a part's values to the shader, but skips any value that is the
// same as what the shader already has. Because the render queue puts
// parts with the same material and texture next to each other, many of
// these writes repeat, and skipping them saves a call into the OpenGL
// driver each time.
//
// The model matrix is always sent, since every part has its own.
//
// It writes through IUniformSink, so the tests can count exactly which
// values would be sent without opening a window.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "IUniformSink.h"
#include "RenderPlanner.h"
#include "SceneTypes.h"

#include <cstddef>
#include <cstdint>

namespace UniformNames
{
	constexpr const char* kModel = "model";
	constexpr const char* kColor = "objectColor";
	constexpr const char* kTexture = "objectTexture";
	constexpr const char* kUseTexture = "bUseTexture";
	constexpr const char* kUVScale = "UVscale";
	constexpr const char* kDiffuse = "material.diffuseColor";
	constexpr const char* kSpecular = "material.specularColor";
	constexpr const char* kShininess = "material.shininess";
}

class UniformStateCache
{
public:
	explicit UniformStateCache(IUniformSink& sink) : m_sink(sink) {}

	// Forgets what the shader holds. Call once at the start of each frame
	// in case something else changed a uniform in between.
	void Reset()
	{
		m_known = false;
		m_textureKnown = false;
		m_colorKnown = false;
	}

	void Apply(const DrawItem& item, const glm::mat4& model, const MaterialDefinition& material)
	{
		m_sink.SetMat4(UniformNames::kModel, model);
		++m_writes;

		const int useTexture = item.useTexture ? 1 : 0;
		if (!m_known || useTexture != m_useTexture)
		{
			m_sink.SetInt(UniformNames::kUseTexture, useTexture);
			m_useTexture = useTexture;
			++m_writes;
			// switching modes means the other values must be sent again
			m_textureKnown = false;
			m_colorKnown = false;
		}
		else
		{
			++m_skipped;
		}

		if (item.useTexture)
		{
			WriteIf(!m_textureKnown || item.textureSlot != m_textureSlot, [&] {
				m_sink.SetInt(UniformNames::kTexture, item.textureSlot);
				m_textureSlot = item.textureSlot;
			});
			WriteIf(!m_textureKnown || item.uvScale != m_uvScale, [&] {
				m_sink.SetVec2(UniformNames::kUVScale, item.uvScale);
				m_uvScale = item.uvScale;
			});
			m_textureKnown = true;
		}
		else
		{
			WriteIf(!m_colorKnown || item.color != m_color, [&] {
				m_sink.SetVec4(UniformNames::kColor, item.color);
				m_color = item.color;
			});
			m_colorKnown = true;
		}

		if (!m_known || item.materialIndex != m_materialIndex)
		{
			m_sink.SetVec3(UniformNames::kDiffuse, material.diffuseColor);
			m_sink.SetVec3(UniformNames::kSpecular, material.specularColor);
			m_sink.SetFloat(UniformNames::kShininess, material.shininess);
			m_materialIndex = item.materialIndex;
			m_writes += 3;
		}
		else
		{
			m_skipped += 3;
		}
		m_known = true;
	}

	std::size_t Writes() const { return m_writes; }
	std::size_t Skipped() const { return m_skipped; }
	void ResetCounters() { m_writes = 0; m_skipped = 0; }

private:
	template <typename WriteFn>
	void WriteIf(bool needed, WriteFn write)
	{
		if (needed)
		{
			write();
			++m_writes;
		}
		else
		{
			++m_skipped;
		}
	}

	IUniformSink& m_sink;

	bool m_known = false;
	bool m_textureKnown = false;
	bool m_colorKnown = false;
	int m_useTexture = 0;
	int m_textureSlot = 0;
	glm::vec2 m_uvScale{ 0.0f };
	glm::vec4 m_color{ 0.0f };
	std::uint16_t m_materialIndex = 0;

	std::size_t m_writes = 0;
	std::size_t m_skipped = 0;
};
