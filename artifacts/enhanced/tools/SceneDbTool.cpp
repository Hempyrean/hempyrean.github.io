///////////////////////////////////////////////////////////////////////////////
// SceneDbTool.cpp
//
// Command-line tool for the scene database (Milestone Four).
//
//   scene_db_tool create <out.db> <schema.sql> <seed.sql>
//       Builds a new database from the schema and a seed script. The
//       build runs this after every compile to create mushroom_scene.db
//       next to the program, so the program never needs write access
//       to its own scene file.
//
//   scene_db_tool export-builtin <out.db> <schema.sql>
//       Saves the built-in scene from HardcodedSceneSource into a new
//       database using prepared INSERT statements. This is how the seed
//       script's values were checked against the original scene.
//
//   scene_db_tool check <file.db> [scene name]
//       Opens a database the same way the program does and reports
//       whether the scene loads and passes SceneValidator.
//
// The new file is first written under a temporary name and only renamed
// into place when it is complete, so a failed build never leaves half a
// database behind for the program to read.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "HardcodedSceneSource.h"
#include "SQLiteSceneSource.h"
#include "SceneDatabase.h"
#include "SceneValidator.h"
#include "SqliteHandle.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
	// Prints how to use the tool and returns a failure code.
	int Usage()
	{
		std::cerr <<
			"usage:\n"
			"  scene_db_tool create <out.db> <schema.sql> <seed.sql>\n"
			"  scene_db_tool export-builtin <out.db> <schema.sql>\n"
			"  scene_db_tool check <file.db> [scene name]\n";
		return EXIT_FAILURE;
	}

	// Prints an error and returns a failure code, so each command can end
	// with "return Fail(...)".
	int Fail(const std::string& message)
	{
		std::cerr << "scene_db_tool: " << message << '\n';
		return EXIT_FAILURE;
	}

	// Moves the finished temporary file over the real one.
	bool ReplaceFile(const std::string& temporary, const std::string& target, std::string& outError)
	{
		std::error_code ec;
		std::filesystem::rename(temporary, target, ec);
		if (ec)
		{
			// some systems refuse to rename over an existing file
			std::filesystem::remove(target, ec);
			std::filesystem::rename(temporary, target, ec);
		}
		if (ec)
		{
			outError = "could not move '" + temporary + "' to '" + target + "': " + ec.message();
			return false;
		}
		return true;
	}

	// The new database is built under a temporary name first and only renamed
	// to its real name once it is complete. A failed build can never leave a
	// half-finished scene file where the program would load it.
	std::string TemporaryPath(const std::string& target)
	{
		std::string path = target + ".tmp";
		std::error_code ec;
		std::filesystem::remove(path, ec);   // left over from a crash
		return path;
	}

	// "create" command: builds a database from the schema and seed scripts.
	int Create(const std::string& out, const std::string& schemaPath, const std::string& seedPath)
	{
		std::string schema;
		std::string seed;
		std::string error;
		if (!ReadTextFile(schemaPath, schema, SceneDatabase::kMaxScriptBytes, error) ||
			!ReadTextFile(seedPath, seed, SceneDatabase::kMaxScriptBytes, error))
		{
			return Fail(error);
		}

		const std::string temporary = TemporaryPath(out);
		if (!SceneDatabase::CreateFromScripts(temporary, schema, seed, error))
		{
			std::error_code ec;
			std::filesystem::remove(temporary, ec);
			return Fail(error);
		}
		if (!ReplaceFile(temporary, out, error))
		{
			return Fail(error);
		}
		std::cout << "Created " << out << '\n';
		return EXIT_SUCCESS;
	}

	// "export-builtin" command: saves the scene from HardcodedSceneSource
	// into a new database. The tests use this to prove the code scene and the
	// seed script describe exactly the same scene.
	int ExportBuiltin(const std::string& out, const std::string& schemaPath)
	{
		std::string schema;
		std::string error;
		if (!ReadTextFile(schemaPath, schema, SceneDatabase::kMaxScriptBytes, error))
		{
			return Fail(error);
		}

		HardcodedSceneSource source;
		SceneDefinition scene;
		source.Load(scene, error);

		const std::string temporary = TemporaryPath(out);
		{
			if (!SceneDatabase::CreateFromScripts(temporary, schema, "", error))
			{
				return Fail(error);
			}
			SqliteConnection db;
			if (!db.Open(temporary, SqliteConnection::Mode::ReadWrite, error) ||
				!SceneDatabase::WriteScene(db, scene, "Exported from HardcodedSceneSource", error) ||
				!SceneDatabase::CheckDatabase(db, error))
			{
				db.Close();
				std::error_code ec;
				std::filesystem::remove(temporary, ec);
				return Fail(error);
			}
		}
		if (!ReplaceFile(temporary, out, error))
		{
			return Fail(error);
		}
		std::cout << "Exported '" << scene.name << "' (" << scene.PartCount() << " parts) to " << out << '\n';
		return EXIT_SUCCESS;
	}

	// "check" command: loads a database the same way the program does and runs
	// the SceneValidator on it, so a scene file can be tested without opening
	// a window.
	int Check(const std::string& path, const std::string& sceneName)
	{
		SQLiteSceneSource source(path, sceneName);
		SceneDefinition scene;
		std::string error;
		if (!source.Load(scene, error))
		{
			return Fail(error);
		}
		// OpenGL 3.3 guarantees 16 texture units, and TextureManager keeps
		// one for its fallback checkerboard, so 15 is the safe limit
		// without a graphics context
		const ValidationResult result = SceneValidator::Validate(scene, 15);
		if (!result.IsValid())
		{
			for (const std::string& message : result.errors)
			{
				std::cerr << "  - " << message << '\n';
			}
			return Fail("scene '" + scene.name + "' failed validation");
		}
		std::cout << "OK: '" << scene.name << "' has " << scene.objects.size() << " objects, "
			<< scene.PartCount() << " parts, " << scene.textures.size() << " textures, "
			<< scene.materials.size() << " materials, and " << scene.lights.size() << " lights\n";
		return EXIT_SUCCESS;
	}
}

// Picks the command from the first argument. Any other combination of
// arguments prints the usage message.
int main(int argc, char* argv[])
{
	if (argc < 2)
	{
		return Usage();
	}
	const std::string command = argv[1];

	if (command == "create" && argc == 5)
	{
		return Create(argv[2], argv[3], argv[4]);
	}
	if (command == "export-builtin" && argc == 4)
	{
		return ExportBuiltin(argv[2], argv[3]);
	}
	if (command == "check" && (argc == 3 || argc == 4))
	{
		return Check(argv[2], argc == 4 ? argv[3] : SceneDatabase::kDefaultSceneName);
	}
	return Usage();
}
