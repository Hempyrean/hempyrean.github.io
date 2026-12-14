///////////////////////////////////////////////////////////////////////////////
// DatabaseTests.cpp
//
// Tests for the Milestone Four SQLite scene database:
//   1) Parity: the seed script and the export both give back exactly the
//      built-in scene, value for value.
//   2) Security: names are bound, not injected; the reader cannot write;
//      wrong, missing, or tampered files are refused.
//   3) Integrity: the schema's constraints refuse bad rows, and the
//      reader refuses broken references, parent cycles, and trees that
//      are nested too deep.
//   4) Defense in depth: data the database allows but the shader cannot
//      use is still caught by SceneValidator.
//
// Every test works on its own database in a temporary folder.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "TestDatabase.h"

#include "HardcodedSceneSource.h"
#include "LightingRig.h"
#include "RecordingUniformSink.h"
#include "SQLiteSceneSource.h"
#include "SceneDatabase.h"
#include "SceneValidator.h"

#include <filesystem>
#include <fstream>

namespace
{
	SceneDefinition BuiltInScene()
	{
		HardcodedSceneSource source;
		SceneDefinition scene;
		std::string error;
		source.Load(scene, error);
		return scene;
	}

	bool LoadFrom(const std::string& path, SceneDefinition& scene, std::string& error,
		const std::string& name = SceneDatabase::kDefaultSceneName)
	{
		SQLiteSceneSource source(path, name);
		return source.Load(scene, error);
	}

	bool Contains(const std::string& text, const std::string& part)
	{
		return text.find(part) != std::string::npos;
	}

	// Tries a statement that the schema should refuse. Returns true when
	// SQLite refuses it.
	bool Refused(const SqliteConnection& db, const char* sql)
	{
		std::string error;
		return !db.Exec(sql, error);
	}

	std::int64_t CountRows(const SqliteConnection& db, const char* sql)
	{
		SqliteStatement statement;
		std::string error;
		std::int64_t count = -1;
		if (db.Prepare(sql, statement, error) && statement.Step() == SqliteStatement::StepResult::Row)
		{
			statement.GetInt(0, count);
		}
		return count;
	}
}

// ---------------- parity with the built-in scene ----------------

TEST(SeedDatabaseMatchesBuiltInScene)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));

	SceneDefinition loaded;
	std::string error;
	CHECK(LoadFrom(path, loaded, error));
	CHECK(error.empty());

	// every object, part, texture, material, and light, compared exactly
	const std::string difference = testdb::FirstDifference(loaded, BuiltInScene());
	if (!difference.empty())
	{
		std::cerr << "    first difference: " << difference << '\n';
	}
	CHECK(difference.empty());
	CHECK_EQ(loaded.objects.size(), static_cast<std::size_t>(6));
	CHECK_EQ(loaded.PartCount(), static_cast<std::size_t>(26));
	CHECK_EQ(loaded.lights.size(), static_cast<std::size_t>(2));
}

TEST(WrittenSceneReadsBackUnchanged)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("export.db");
	std::string error;
	CHECK(SceneDatabase::CreateFromScripts(path, testdb::Schema(), "", error));
	{
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		CHECK(SceneDatabase::WriteScene(db, BuiltInScene(), "round trip test", error));
	}
	SceneDefinition loaded;
	CHECK(LoadFrom(path, loaded, error));
	CHECK(testdb::FirstDifference(loaded, BuiltInScene()).empty());
}

TEST(LoadedScenePassesValidator)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	SceneDefinition loaded;
	std::string error;
	CHECK(LoadFrom(path, loaded, error));
	CHECK(SceneValidator::Validate(loaded, 15).IsValid());
}

TEST(WriteSceneSavesNothingWhenOneRowFails)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("export.db");
	std::string error;
	CHECK(SceneDatabase::CreateFromScripts(path, testdb::Schema(), "", error));

	SceneDefinition scene = BuiltInScene();
	scene.objects[3].parts[1].local.scale.y = -1.0f;   // breaks a CHECK constraint
	SqliteConnection db;
	CHECK(testdb::OpenForWriting(path, db));
	CHECK(!SceneDatabase::WriteScene(db, scene, "", error));
	CHECK(Contains(error, "green_mushroom_figurine/cap"));
	// the transaction rolled back, so not even the scene row was kept
	CHECK_EQ(CountRows(db, "SELECT count(*) FROM scene"), 0);
	CHECK_EQ(CountRows(db, "SELECT count(*) FROM node"), 0);
}

// ---------------- security ----------------

TEST(SceneNameIsBoundNotInjected)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));

	SceneDefinition loaded;
	std::string error;
	// if the name were pasted into the SQL, this would match every scene
	CHECK(!LoadFrom(path, loaded, error, "x' OR '1'='1"));
	CHECK(Contains(error, "no scene named"));

	// and this would delete the scene graph
	CHECK(!LoadFrom(path, loaded, error, "'; DROP TABLE node; --"));
	SqliteConnection db;
	CHECK(testdb::OpenForWriting(path, db));
	CHECK_EQ(CountRows(db, "SELECT count(*) FROM node"), 32);
}

TEST(ReadOnlyConnectionCannotWrite)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));

	SqliteConnection db;
	std::string error;
	CHECK(db.Open(path, SqliteConnection::Mode::ReadOnly, error));
	CHECK(Refused(db, "DELETE FROM node"));
	CHECK(Refused(db, "UPDATE material SET shininess = 2.0"));
	CHECK(Refused(db, "CREATE TABLE extra (x INTEGER)"));
	CHECK_EQ(CountRows(db, "SELECT count(*) FROM node"), 32);
}

TEST(OnlyOneStatementCanBePrepared)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	SqliteConnection db;
	std::string error;
	CHECK(db.Open(path, SqliteConnection::Mode::ReadWrite, error));
	SqliteStatement statement;
	CHECK(!db.Prepare("SELECT 1; DELETE FROM node", statement, error));
	CHECK_EQ(CountRows(db, "SELECT count(*) FROM node"), 32);
}

TEST(MissingDatabaseIsNotCreated)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("does_not_exist.db");
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(!error.empty());
	CHECK(!std::filesystem::exists(path));
}

TEST(OtherDatabaseFilesAreRefused)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("other.db");
	{
		SqliteConnection db;
		std::string error;
		CHECK(db.Open(path, SqliteConnection::Mode::ReadWriteCreate, error));
		CHECK(db.Exec("CREATE TABLE scene (name TEXT)", error));
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(Contains(error, "not a mushroom scene database"));
}

TEST(WrongSchemaVersionIsRefused)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	{
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		std::string error;
		CHECK(db.Exec("PRAGMA user_version = 2", error));
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(Contains(error, "schema version is 2"));
}

TEST(NotADatabaseFileIsRefused)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("fake.db");
	{
		std::ofstream file(path, std::ios::binary);
		file << "this is a text file pretending to be a database";
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(!error.empty());
}

// ---------------- integrity: the schema refuses bad rows ----------------

TEST(SchemaRefusesBadValues)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	SqliteConnection db;
	CHECK(testdb::OpenForWriting(path, db));

	// numbers out of range
	CHECK(Refused(db, "UPDATE node SET scale_x = -1.0 WHERE name = 'stem'"));
	CHECK(Refused(db, "UPDATE node SET scale_y = 0.0 WHERE name = 'cap'"));
	CHECK(Refused(db, "UPDATE node SET position_x = 5000.0 WHERE name = 'dice_tower'"));
	CHECK(Refused(db, "UPDATE material SET shininess = 500.0 WHERE tag = 'metal'"));
	CHECK(Refused(db, "UPDATE material SET diffuse_r = 1.5 WHERE tag = 'wood'"));
	CHECK(Refused(db, "UPDATE light SET ambient_g = -0.1"));
	// STRICT tables refuse text in a number column
	CHECK(Refused(db, "UPDATE node SET color_r = 'red' WHERE name = 'cap'"));
	// duplicate tag in the same scene
	CHECK(Refused(db, "INSERT INTO material (scene_id, tag, diffuse_r, diffuse_g, diffuse_b, "
		"specular_r, specular_g, specular_b, shininess) VALUES (1, 'wood', 1, 1, 1, 0, 0, 0, 8)"));
	// an object with a mesh, and a part without a material
	CHECK(Refused(db, "UPDATE node SET mesh_type_id = 1 WHERE name = 'dice_tower'"));
	CHECK(Refused(db, "UPDATE node SET material_id = NULL WHERE name = 'log'"));
	// a node cannot be its own parent
	CHECK(Refused(db, "UPDATE node SET parent_id = node_id WHERE name = 'pebble'"));
}

TEST(SchemaRefusesUnsafeTexturePaths)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	SqliteConnection db;
	CHECK(testdb::OpenForWriting(path, db));

	SqliteStatement insert;
	std::string error;
	CHECK(db.Prepare("INSERT INTO texture (scene_id, tag, file) VALUES (1, ?1, ?2)", insert, error));

	const char* badPaths[] = {
		"../../secret.jpg", "/etc/passwd.png", "\\\\server\\share\\x.jpg",
		"C:/Windows/x.bmp", "textures/../x.jpg", "virus.exe", "image.jpg.bat"
	};
	int tag = 0;
	for (const char* bad : badPaths)
	{
		insert.BindText(1, "bad_" + std::to_string(tag++));
		insert.BindText(2, bad);
		CHECK(insert.Step() == SqliteStatement::StepResult::Error);
		insert.Reset();
	}

	// a normal path in a subfolder is still fine
	insert.BindText(1, "ok");
	insert.BindText(2, "extra/moss.png");
	CHECK(insert.Step() == SqliteStatement::StepResult::Done);
}

TEST(ForeignKeysRefuseMissingAndCrossSceneReferences)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	SqliteConnection db;
	CHECK(testdb::OpenForWriting(path, db));
	std::string error;

	// a material id that does not exist
	CHECK(Refused(db, "UPDATE node SET material_id = 999 WHERE name = 'trunk'"));
	// a parent that does not exist
	CHECK(Refused(db, "UPDATE node SET parent_id = 999 WHERE name = 'trunk'"));

	// a second scene with its own texture
	CHECK(db.Exec("INSERT INTO scene (scene_id, name) VALUES (2, 'Other Scene')", error));
	CHECK(db.Exec("INSERT INTO texture (texture_id, scene_id, tag, file) VALUES (100, 2, 'other', 'other.png')", error));
	// a part in scene 1 cannot borrow scene 2's texture, even though
	// texture 100 exists, because the key includes scene_id
	CHECK(Refused(db, "UPDATE node SET texture_id = 100 WHERE name = 'trunk'"));
}

// ---------------- integrity: the reader refuses broken data ----------------

TEST(BrokenReferencesWrittenWithKeysOffAreCaught)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	{
		// another tool could write to the file with foreign keys off
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		std::string error;
		CHECK(db.Exec("PRAGMA foreign_keys = OFF", error));
		CHECK(db.Exec("UPDATE node SET material_id = 999 WHERE name = 'trunk'", error));
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(Contains(error, "refers to something that does not exist"));
}

TEST(ParentCycleIsRefused)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	{
		// The lamp's stem and cap point to each other. Both rows exist, so
		// every foreign key is still valid, but neither can be reached
		// from an object.
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		std::string error;
		CHECK(db.Exec(
			"UPDATE node SET parent_id = (SELECT node_id FROM node WHERE name = 'cap' AND parent_id = "
			"(SELECT node_id FROM node WHERE name = 'mushroom_lamp')) "
			"WHERE name = 'stem' AND parent_id = (SELECT node_id FROM node WHERE name = 'mushroom_lamp')", error));
		CHECK(db.Exec(
			"UPDATE node SET parent_id = (SELECT node_id FROM node WHERE name = 'stem' AND parent_id = "
			"(SELECT node_id FROM node WHERE name = 'cap' AND parent_id = "
			"(SELECT node_id FROM node WHERE name = 'mushroom_lamp'))) "
			"WHERE name = 'cap' AND parent_id = (SELECT node_id FROM node WHERE name = 'mushroom_lamp')", error));
		CHECK_EQ(CountRows(db, "SELECT count(*) FROM node n JOIN node p ON p.node_id = n.parent_id "
			"WHERE p.parent_id = n.node_id"), 2);
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(Contains(error, "could not be reached"));
}

TEST(NestedPartIsReportedClearly)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	{
		// put the lattice ring under the trunk instead of under the tower
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		std::string error;
		CHECK(db.Exec("UPDATE node SET parent_id = (SELECT node_id FROM node WHERE name = 'trunk') "
			"WHERE name = 'lattice_ring'", error));
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(!LoadFrom(path, loaded, error));
	CHECK(Contains(error, "lattice_ring"));
	CHECK(Contains(error, "nested"));
}

TEST(EditingTheDatabaseChangesTheSceneWithoutRecompiling)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	{
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		std::string error;
		// recolor the red mushroom's cap and make the lamp shinier
		CHECK(db.Exec("UPDATE node SET color_r = 0.2, color_g = 0.4, color_b = 0.9 WHERE name = 'cap' "
			"AND parent_id = (SELECT node_id FROM node WHERE name = 'red_spotted_mushroom')", error));
		CHECK(db.Exec("UPDATE material SET shininess = 128.0 WHERE tag = 'plastic'", error));
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(LoadFrom(path, loaded, error));
	CHECK_NEAR(loaded.objects[1].parts[1].look.color.b, 0.9f, 1e-6f);
	CHECK_NEAR(loaded.materials[3].shininess, 128.0f, 1e-6f);
	CHECK(SceneValidator::Validate(loaded, 15).IsValid());
}

// ---------------- defense in depth ----------------

TEST(ValidatorCatchesWhatTheSchemaAllows)
{
	// The schema allows any number of lights, but the shader has only
	// one directional light. The database cannot know that, so the
	// validator must still check every loaded scene.
	testdb::TempFolder folder;
	const std::string path = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(path));
	{
		SqliteConnection db;
		CHECK(testdb::OpenForWriting(path, db));
		std::string error;
		CHECK(db.Exec("INSERT INTO light (scene_id, kind, sort_order, direction_x, direction_y, direction_z, "
			"ambient_r, ambient_g, ambient_b, diffuse_r, diffuse_g, diffuse_b, specular_r, specular_g, specular_b) "
			"VALUES (1, 'directional', 2, 0.0, -1.0, 0.0, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1)", error));
	}
	SceneDefinition loaded;
	std::string error;
	CHECK(LoadFrom(path, loaded, error));
	const ValidationResult result = SceneValidator::Validate(loaded, 15);
	CHECK(!result.IsValid());
	CHECK(!result.errors.empty() && Contains(result.errors[0], "directional"));
}

TEST(LightingRigUsesTheScenesLights)
{
	LightDefinition only;
	only.kind = LightKind::Point;
	only.position = glm::vec3(1.0f, 2.0f, 3.0f);
	only.diffuse = glm::vec3(0.4f);

	RecordingUniformSink sink;
	LightingRig::Apply({ only }, sink);
	CHECK_EQ(sink.ints["pointLights[0].bActive"], 1);
	CHECK(sink.vec3s["pointLights[0].position"] == glm::vec3(1.0f, 2.0f, 3.0f));
	// no directional light in this scene, so it is switched off
	CHECK_EQ(sink.ints["directionalLight.bActive"], 0);
	for (int i = 1; i < LightingRig::kTotalPointLights; ++i)
	{
		CHECK_EQ(sink.ints["pointLights[" + std::to_string(i) + "].bActive"], 0);
	}
}
