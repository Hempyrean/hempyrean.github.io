-------------------------------------------------------------------------------
-- telemetry_schema.sql
--
-- Tables for the performance data the program records (Milestone Four).
-- TelemetryRecorder creates these tables itself when telemetry.db does not
-- exist yet. The same SQL is in kTelemetrySchema in TelemetryRecorder.cpp.
-- This copy is here so the design can be read without opening C++ code.
--
-- One row in run_session per run of the program, and one row in
-- frame_sample per frame. analysis/telemetry_queries.sql has the queries
-- used to summarize the data.
--
-- CS 499 Computer Science Capstone, Milestone Four
-- Author: Mardi Hem
-------------------------------------------------------------------------------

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

PRAGMA application_id = 1297303636;   -- 0x4D534854, "MSHT"
PRAGMA user_version = 1;
