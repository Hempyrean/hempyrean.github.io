-------------------------------------------------------------------------------
-- telemetry_queries.sql
--
-- Queries for analyzing telemetry.db (or benchmark_telemetry.db). Each
-- query starts with a "-- name:" line so telemetry_report.py can run it
-- by name. They also work as-is in the sqlite3 shell or DB Browser for
-- SQLite.
--
-- SQLite has no PERCENTILE function, so the percentiles are found with
-- window functions: ROW_NUMBER() numbers the frames from fastest to
-- slowest inside each group, COUNT(*) OVER gives the group's size, and
-- the frame whose number is closest to 95% of the size is the 95th
-- percentile.
--
-- CS 499 Computer Science Capstone, Milestone Four
-- Author: Mardi Hem
-------------------------------------------------------------------------------

-- name: sessions
-- One line per run: where the scene came from, how many frames were
-- recorded, and how long the run lasted.
SELECT s.session_id,
       s.started_utc,
       s.source,
       s.scene_name,
       count(f.frame_index)                AS frames,
       round(sum(f.frame_ms) / 1000.0, 1)  AS seconds
  FROM run_session AS s
  LEFT JOIN frame_sample AS f ON f.session_id = s.session_id
 GROUP BY s.session_id
 ORDER BY s.session_id;

-- name: summary
-- CPU time per frame for each session, scene size, and culling setting,
-- with the median (p50), 95th, and 99th percentiles. The percentiles
-- matter more than the average: a few slow frames are what a user sees
-- as stutter, and an average hides them.
WITH ranked AS (
    SELECT session_id, parts_total, culling_on, cpu_ms, frame_ms,
           parts_drawn, shader_writes,
           ROW_NUMBER() OVER (PARTITION BY session_id, parts_total, culling_on
                              ORDER BY cpu_ms) AS position,
           COUNT(*)     OVER (PARTITION BY session_id, parts_total, culling_on) AS frames
      FROM frame_sample
)
SELECT session_id,
       parts_total,
       culling_on,
       frames,
       round(avg(cpu_ms), 4)                                                   AS avg_cpu_ms,
       round(max(CASE WHEN position = max(1, CAST(round(frames * 0.50) AS INTEGER)) THEN cpu_ms END), 4) AS p50_cpu_ms,
       round(max(CASE WHEN position = max(1, CAST(round(frames * 0.95) AS INTEGER)) THEN cpu_ms END), 4) AS p95_cpu_ms,
       round(max(CASE WHEN position = max(1, CAST(round(frames * 0.99) AS INTEGER)) THEN cpu_ms END), 4) AS p99_cpu_ms,
       round(avg(parts_drawn), 1)                                              AS avg_parts_drawn,
       round(avg(shader_writes), 1)                                            AS avg_shader_writes
  FROM ranked
 GROUP BY session_id, parts_total, culling_on
 ORDER BY session_id, parts_total, culling_on;

-- name: culling_effect
-- Puts culling off and culling on side by side for each scene size and
-- shows how many times faster culling made the CPU work. A value below 1
-- means culling cost more than it saved (when every part is on screen).
WITH by_setting AS (
    SELECT session_id, parts_total,
           avg(CASE WHEN culling_on = 0 THEN cpu_ms END) AS off_ms,
           avg(CASE WHEN culling_on = 1 THEN cpu_ms END) AS on_ms,
           avg(CASE WHEN culling_on = 1 THEN parts_drawn END) AS drawn_on
      FROM frame_sample
     GROUP BY session_id, parts_total
)
SELECT session_id,
       parts_total,
       round(off_ms, 4)            AS culling_off_ms,
       round(on_ms, 4)             AS culling_on_ms,
       round(off_ms / on_ms, 2)    AS speedup,
       round(100.0 * (parts_total - drawn_on) / parts_total, 1) AS percent_culled
  FROM by_setting
 WHERE off_ms IS NOT NULL AND on_ms IS NOT NULL
 ORDER BY session_id, parts_total;

-- name: hitches
-- Frames that took more than twice as long as the frames around them.
-- The moving average covers the 60 frames before each one (about one
-- second at 60 fps), so a hitch is judged against what was normal at
-- that moment, not against the whole run.
WITH smoothed AS (
    SELECT session_id, frame_index, frame_ms, culling_on,
           avg(frame_ms) OVER (PARTITION BY session_id
                               ORDER BY frame_index
                               ROWS BETWEEN 60 PRECEDING AND 1 PRECEDING) AS recent_avg_ms
      FROM frame_sample
)
SELECT session_id, frame_index, culling_on,
       round(frame_ms, 3)       AS frame_ms,
       round(recent_avg_ms, 3)  AS recent_avg_ms,
       round(frame_ms / recent_avg_ms, 1) AS times_slower
  FROM smoothed
 WHERE frame_index >= 60 AND frame_ms > 2.0 * recent_avg_ms
 ORDER BY times_slower DESC
 LIMIT 20;

-- name: culling_toggles
-- Each time the user pressed C, with the average frame time for the
-- stretch of frames before the next press. LAG() compares every frame
-- with the one before it to find where the setting changed.
WITH marked AS (
    SELECT session_id, frame_index, frame_ms, cpu_ms, culling_on, parts_drawn,
           CASE WHEN culling_on <> LAG(culling_on, 1, culling_on)
                     OVER (PARTITION BY session_id ORDER BY frame_index)
                THEN 1 ELSE 0 END AS changed
      FROM frame_sample
),
stretches AS (
    SELECT *, SUM(changed) OVER (PARTITION BY session_id ORDER BY frame_index) AS stretch
      FROM marked
)
SELECT session_id, stretch, culling_on,
       min(frame_index)          AS first_frame,
       count(*)                  AS frames,
       round(avg(frame_ms), 3)   AS avg_frame_ms,
       round(avg(cpu_ms), 4)     AS avg_cpu_ms,
       round(avg(parts_drawn), 1) AS avg_parts_drawn
  FROM stretches
 GROUP BY session_id, stretch
 ORDER BY session_id, stretch;
