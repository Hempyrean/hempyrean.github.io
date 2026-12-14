///////////////////////////////////////////////////////////////////////////////
// ISceneSource.h
//
// The interface every scene provider implements. SceneManager asks a
// source for a SceneDefinition and does not care where the data comes
// from. HardcodedSceneSource rebuilds the original CS 330 scene in code.
// SQLiteSceneSource (Milestone Four) implements this same interface to
// load the scene from a database, and the renderer did not need to change.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "SceneTypes.h"

#include <string>

class ISceneSource
{
public:
	virtual ~ISceneSource() = default;

	// Fills outScene. Returns false and sets outError on failure.
	virtual bool Load(SceneDefinition& outScene, std::string& outError) = 0;

	// short description for log messages
	virtual std::string Describe() const = 0;
};
