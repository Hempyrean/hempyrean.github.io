///////////////////////////////////////////////////////////////////////////////
// TelemetryRecorder.h
//
// Saves performance data to its own SQLite file (telemetry.db) so it can
// be analyzed later with SQL and Python. This ties the project to my data
// analytics concentration: the Milestone Three benchmark printed numbers
// once, while this keeps every frame of every run.
//
// Design:
//   * A separate file and a separate read-write connection. The scene
//     database stays read-only, so the program can write performance
//     data without ever having write access to the scene (least
//     privilege).
//   * Each run of the program adds one row to run_session. Each frame
//     adds one row to frame_sample.
//   * Samples are kept in memory and written in batches, one transaction
//     per batch with one reused prepared INSERT. Writing one row per
//     transaction would sync the file to disk 60 times a second and slow
//     the program down, which would ruin the very numbers being measured.
//   * A cap on samples per session keeps the file from growing forever
//     if the program is left running.
//   * Telemetry is never allowed to stop the program. If a write fails,
//     the recorder reports it once and switches itself off.
//
// The table definitions are in kTelemetrySchema in the .cpp file and in
// database/telemetry_schema.sql (the same text, kept for reading).
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "SqliteHandle.h"

#include <cstdint>
#include <string>
#include <vector>

struct FrameSample
{
	double frameMs = 0.0;          // time since the previous frame
	double cpuMs = 0.0;            // time spent planning and drawing on the CPU
	std::uint32_t partsTotal = 0;
	std::uint32_t partsDrawn = 0;
	std::uint32_t partsCulled = 0;
	std::uint32_t matricesRebuilt = 0;
	std::uint32_t shaderWrites = 0;
	std::uint32_t shaderWritesSkipped = 0;
	bool cullingOn = true;
};

class TelemetryRecorder
{
public:
	static constexpr std::size_t kDefaultBatchSize = 240;          // about 4 seconds at 60 fps
	static constexpr std::size_t kMaxSamplesPerSession = 2000000;  // about 9 hours at 60 fps
	static constexpr std::int64_t kTelemetryApplicationId = 0x4D534854;   // "MSHT"
	static constexpr std::int64_t kTelemetryVersion = 1;

	explicit TelemetryRecorder(std::size_t batchSize = kDefaultBatchSize);
	~TelemetryRecorder();   // writes any samples still waiting

	TelemetryRecorder(const TelemetryRecorder&) = delete;
	TelemetryRecorder& operator=(const TelemetryRecorder&) = delete;

	// Opens (or creates) the telemetry file and starts a new session.
	// source says where the scene came from, such as "sqlite" or
	// "benchmark". Returns false if the file cannot be used.
	bool Start(const std::string& path, const std::string& sceneName,
		const std::string& source, std::string& outError);

	// Adds one frame. Cheap: it only appends to a vector until the batch
	// is full, then writes the whole batch at once.
	void Record(const FrameSample& sample);

	// Writes the waiting samples now.
	bool Flush(std::string& outError);

	bool Active() const { return m_active; }
	std::int64_t SessionId() const { return m_sessionId; }
	std::size_t SamplesWritten() const { return m_written; }
	std::size_t BatchesWritten() const { return m_batches; }
	std::size_t Pending() const { return m_pending.size(); }

private:
	void Disable(const std::string& reason);

	SqliteConnection m_db;
	SqliteStatement m_insert;
	std::vector<FrameSample> m_pending;
	std::size_t m_batchSize;
	std::int64_t m_sessionId = 0;
	std::int64_t m_nextFrame = 0;
	std::size_t m_written = 0;
	std::size_t m_batches = 0;
	bool m_active = false;
};
