///////////////////////////////////////////////////////////////////////////////
// TelemetryTests.cpp
//
// Tests for TelemetryRecorder (Milestone Four): samples are written in
// batches, every run gets its own session, bad values are cleaned
// before they reach the database, and the recorder refuses to write into
// a file that is not a telemetry file (such as the scene database).
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "TestDatabase.h"

#include "TelemetryRecorder.h"

#include <limits>

namespace
{
	FrameSample Sample(double frameMs)
	{
		FrameSample sample;
		sample.frameMs = frameMs;
		sample.cpuMs = frameMs / 4.0;
		sample.partsTotal = 26;
		sample.partsDrawn = 20;
		sample.partsCulled = 6;
		sample.matricesRebuilt = 0;
		sample.shaderWrites = 84;
		sample.shaderWritesSkipped = 82;
		sample.cullingOn = true;
		return sample;
	}

	std::int64_t Count(const std::string& path, const char* sql)
	{
		SqliteConnection db;
		std::string error;
		SqliteStatement statement;
		std::int64_t value = -1;
		if (db.Open(path, SqliteConnection::Mode::ReadOnly, error) &&
			db.Prepare(sql, statement, error) &&
			statement.Step() == SqliteStatement::StepResult::Row)
		{
			statement.GetInt(0, value);
		}
		return value;
	}
}

TEST(TelemetryWritesInBatches)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("telemetry.db");

	TelemetryRecorder recorder(10);
	std::string error;
	CHECK(recorder.Start(path, "Mushroom Desk Scene", "test", error));

	for (int i = 0; i < 25; ++i)
	{
		recorder.Record(Sample(16.0 + i));
	}
	// two full batches are on disk, five samples are still waiting
	CHECK_EQ(recorder.BatchesWritten(), static_cast<std::size_t>(2));
	CHECK_EQ(recorder.SamplesWritten(), static_cast<std::size_t>(20));
	CHECK_EQ(recorder.Pending(), static_cast<std::size_t>(5));
	CHECK_EQ(Count(path, "SELECT count(*) FROM frame_sample"), 20);

	CHECK(recorder.Flush(error));
	CHECK_EQ(Count(path, "SELECT count(*) FROM frame_sample"), 25);
	// frame numbers carry on across batches with no gaps
	CHECK_EQ(Count(path, "SELECT max(frame_index) FROM frame_sample"), 24);
}

TEST(TelemetryFlushesWhenDestroyed)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("telemetry.db");
	{
		TelemetryRecorder recorder(100);
		std::string error;
		CHECK(recorder.Start(path, "Mushroom Desk Scene", "test", error));
		for (int i = 0; i < 7; ++i)
		{
			recorder.Record(Sample(16.0));
		}
	}
	CHECK_EQ(Count(path, "SELECT count(*) FROM frame_sample"), 7);
}

TEST(TelemetryStartsNewSessionEachRun)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("telemetry.db");
	std::string error;
	{
		TelemetryRecorder first;
		CHECK(first.Start(path, "Mushroom Desk Scene", "sqlite", error));
		first.Record(Sample(16.0));
		CHECK_EQ(first.SessionId(), 1);
	}
	{
		TelemetryRecorder second;
		CHECK(second.Start(path, "Mushroom Desk Scene", "sqlite", error));
		second.Record(Sample(17.0));
		CHECK_EQ(second.SessionId(), 2);
	}
	CHECK_EQ(Count(path, "SELECT count(*) FROM run_session"), 2);
	CHECK_EQ(Count(path, "SELECT count(DISTINCT session_id) FROM frame_sample"), 2);
}

TEST(TelemetryCleansBadValues)
{
	testdb::TempFolder folder;
	const std::string path = folder.File("telemetry.db");
	TelemetryRecorder recorder(1);
	std::string error;
	CHECK(recorder.Start(path, "Mushroom Desk Scene", "test", error));

	FrameSample bad = Sample(16.0);
	bad.frameMs = std::numeric_limits<double>::quiet_NaN();
	bad.cpuMs = -5.0;
	bad.partsDrawn = 999;   // more than partsTotal
	recorder.Record(bad);

	// stored (cleaned), not refused, and the recorder is still on
	CHECK(recorder.Active());
	CHECK_EQ(Count(path, "SELECT count(*) FROM frame_sample WHERE frame_ms = 0 AND cpu_ms = 0"), 1);
	CHECK_EQ(Count(path, "SELECT parts_drawn FROM frame_sample"), 26);
}

TEST(TelemetryRefusesTheSceneDatabase)
{
	testdb::TempFolder folder;
	const std::string scenePath = folder.File("scene.db");
	CHECK(testdb::MakeSeedDatabase(scenePath));

	TelemetryRecorder recorder;
	std::string error;
	CHECK(!recorder.Start(scenePath, "Mushroom Desk Scene", "test", error));
	CHECK(!recorder.Active());
	// nothing was added to the scene file
	CHECK_EQ(Count(scenePath, "SELECT count(*) FROM sqlite_schema WHERE name = 'run_session'"), 0);
	recorder.Record(Sample(16.0));   // harmless when not active
}
