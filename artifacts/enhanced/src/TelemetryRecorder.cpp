///////////////////////////////////////////////////////////////////////////////
// TelemetryRecorder.cpp
//
// What this file does:
// Records how long each frame took, along with counts such as how many parts
// were drawn and culled, into a separate SQLite telemetry database. The SQL in
// analysis/telemetry_queries.sql and the Python report in
// analysis/telemetry_report.py then analyze those rows.
//
// Rows are saved in batches, one transaction per batch, instead of one
// transaction per frame. Saving every frame on its own would make SQLite sync
// the file to disk about 60 times a second, which would slow down the very
// thing being measured.
//
// The recorder uses its own file and connection, separate from the scene
// database, and refuses to write into a file that is not a telemetry file.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TelemetryRecorder.h"

#include <sqlite3.h>

#include <cmath>
#include <iostream>

namespace
{
	// same text as database/telemetry_schema.sql
	constexpr const char* kTelemetrySchema = R"SQL(
CREATE TABLE IF NOT EXISTS run_session (
    session_id   INTEGER PRIMARY KEY,
    started_utc  TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now')),
    scene_name   TEXT NOT NULL CHECK (length(scene_name) BETWEEN 1 AND 128),
    source       TEXT NOT NULL CHECK (length(source) BETWEEN 1 AND 32)
) STRICT;

CREATE TABLE IF NOT EXISTS frame_sample (
    session_id      INTEGER NOT NULL REFERENCES run_session (session_id) ON DELETE CASCADE,
    frame_index     INTEGER NOT NULL CHECK (frame_index >= 0),
    frame_ms        REAL    NOT NULL CHECK (frame_ms >= 0.0),
    cpu_ms          REAL    NOT NULL CHECK (cpu_ms >= 0.0),
    parts_total     INTEGER NOT NULL CHECK (parts_total >= 0),
    parts_drawn     INTEGER NOT NULL CHECK (parts_drawn BETWEEN 0 AND parts_total),
    parts_culled    INTEGER NOT NULL CHECK (parts_culled BETWEEN 0 AND parts_total),
    matrices_rebuilt INTEGER NOT NULL CHECK (matrices_rebuilt >= 0),
    shader_writes   INTEGER NOT NULL CHECK (shader_writes >= 0),
    shader_writes_skipped INTEGER NOT NULL CHECK (shader_writes_skipped >= 0),
    culling_on      INTEGER NOT NULL CHECK (culling_on IN (0, 1)),
    PRIMARY KEY (session_id, frame_index)
) STRICT, WITHOUT ROWID;

PRAGMA application_id = 1297303636;
PRAGMA user_version = 1;
)SQL";

	// Runs a query that returns one number. Used for PRAGMA checks and a count.
	bool ReadPragma(const SqliteConnection& db, const char* sql, std::int64_t& outValue)
	{
		SqliteStatement statement;
		std::string error;
		return db.Prepare(sql, statement, error) &&
			statement.Step() == SqliteStatement::StepResult::Row &&
			statement.GetInt(0, outValue);
	}

	// a time that is not a number (or negative) is stored as 0
	double CleanMs(double value)
	{
		return std::isfinite(value) && value > 0.0 ? value : 0.0;
	}
}

// batchSize is how many frames are held in memory before they are saved.
TelemetryRecorder::TelemetryRecorder(std::size_t batchSize)
	: m_batchSize(batchSize == 0 ? 1 : batchSize)
{
	m_pending.reserve(m_batchSize);
}

// Saves any frames still waiting so the end of a run is not lost.
TelemetryRecorder::~TelemetryRecorder()
{
	std::string error;
	if (m_active && !Flush(error))
	{
		std::cerr << "Telemetry: last batch was not saved: " << error << '\n';
	}
}

// Opens (or creates) the telemetry file and starts a new session row for this
// run. Returns false and leaves recording off if the file cannot be used.
bool TelemetryRecorder::Start(const std::string& path, const std::string& sceneName,
	const std::string& source, std::string& outError)
{
	m_active = false;
	m_pending.clear();
	m_nextFrame = 0;

	if (!m_db.Open(path, SqliteConnection::Mode::ReadWriteCreate, outError))
	{
		return false;
	}

	// A new, empty file has id 0 and version 0. Any other file must
	// already be a telemetry file, so a mistyped path can never write
	// telemetry tables into the scene database or some other database.
	std::int64_t applicationId = -1;
	std::int64_t version = -1;
	if (!ReadPragma(m_db, "PRAGMA application_id", applicationId) ||
		!ReadPragma(m_db, "PRAGMA user_version", version))
	{
		outError = "could not read '" + path + "': " + m_db.LastError();
		return false;
	}
	if (applicationId == 0 && version == 0)
	{
		std::int64_t tables = 0;
		if (!ReadPragma(m_db, "SELECT count(*) FROM sqlite_schema", tables) || tables != 0)
		{
			outError = "'" + path + "' is another kind of database, not a telemetry file";
			return false;
		}
		SqliteTransaction transaction(m_db);
		if (!m_db.ExecScript(kTelemetrySchema, outError) || !transaction.Commit(outError))
		{
			return false;
		}
	}
	else if (applicationId != kTelemetryApplicationId || version != kTelemetryVersion)
	{
		outError = "'" + path + "' is not a telemetry file for this version of the program";
		return false;
	}

	// Every run of the program is one session, so several runs can be
	// compared in the same file.
	// new session
	SqliteStatement insertSession;
	if (!m_db.Prepare("INSERT INTO run_session (scene_name, source) VALUES (?1, ?2)", insertSession, outError))
	{
		return false;
	}
	insertSession.BindText(1, sceneName.substr(0, 128));
	insertSession.BindText(2, source.substr(0, 32));
	if (insertSession.Step() != SqliteStatement::StepResult::Done)
	{
		outError = "could not start a telemetry session: " + m_db.LastError();
		return false;
	}
	m_sessionId = sqlite3_last_insert_rowid(m_db.Raw());

	// prepared once and reused for every row of every batch
	if (!m_db.Prepare(
		"INSERT INTO frame_sample (session_id, frame_index, frame_ms, cpu_ms, parts_total, "
		"parts_drawn, parts_culled, matrices_rebuilt, shader_writes, shader_writes_skipped, culling_on) "
		"VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)", m_insert, outError))
	{
		return false;
	}

	m_active = true;
	return true;
}

// Adds one frame to the current batch, and saves the batch when it is full.
// Telemetry is optional, so if saving fails the recorder turns itself off
// instead of stopping the program.
void TelemetryRecorder::Record(const FrameSample& sample)
{
	if (!m_active)
	{
		return;
	}
	if (static_cast<std::size_t>(m_nextFrame) >= kMaxSamplesPerSession)
	{
		std::string error;
		Flush(error);
		Disable("session reached " + std::to_string(kMaxSamplesPerSession) + " samples");
		return;
	}

	m_pending.push_back(sample);
	if (m_pending.size() >= m_batchSize)
	{
		std::string error;
		if (!Flush(error))
		{
			Disable(error);
		}
	}
}

// Saves all waiting frames in one transaction, reusing one prepared insert
// statement for every row. If any row fails, the whole batch is rolled back so
// the file never holds half a batch.
bool TelemetryRecorder::Flush(std::string& outError)
{
	if (!m_active)
	{
		outError = "telemetry is not active";
		return false;
	}
	if (m_pending.empty())
	{
		return true;
	}

	// one transaction for the whole batch
	SqliteTransaction transaction(m_db);
	if (!transaction.Begun())
	{
		outError = "could not start a transaction: " + m_db.LastError();
		return false;
	}

	std::int64_t frame = m_nextFrame;
	for (const FrameSample& sample : m_pending)
	{
		// clamp counts so a bad value can never break a CHECK constraint
		const std::uint32_t drawn = sample.partsDrawn <= sample.partsTotal ? sample.partsDrawn : sample.partsTotal;
		const std::uint32_t culled = sample.partsCulled <= sample.partsTotal ? sample.partsCulled : sample.partsTotal;

		m_insert.BindInt(1, m_sessionId);
		m_insert.BindInt(2, frame);
		m_insert.BindDouble(3, CleanMs(sample.frameMs));
		m_insert.BindDouble(4, CleanMs(sample.cpuMs));
		m_insert.BindInt(5, sample.partsTotal);
		m_insert.BindInt(6, drawn);
		m_insert.BindInt(7, culled);
		m_insert.BindInt(8, sample.matricesRebuilt);
		m_insert.BindInt(9, sample.shaderWrites);
		m_insert.BindInt(10, sample.shaderWritesSkipped);
		m_insert.BindInt(11, sample.cullingOn ? 1 : 0);
		if (m_insert.Step() != SqliteStatement::StepResult::Done)
		{
			outError = "could not save frame " + std::to_string(frame) + ": " + m_db.LastError();
			m_insert.Reset();
			return false;   // the transaction rolls back
		}
		m_insert.Reset();
		++frame;
	}

	if (!transaction.Commit(outError))
	{
		return false;
	}
	m_written += m_pending.size();
	m_nextFrame = frame;
	++m_batches;
	m_pending.clear();
	return true;
}

// Stops recording for the rest of the run and says why on the console.
void TelemetryRecorder::Disable(const std::string& reason)
{
	if (m_active)
	{
		std::cerr << "Telemetry turned off: " << reason << '\n';
	}
	m_active = false;
	m_pending.clear();
}
