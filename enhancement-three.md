---
layout: default
title: "Enhancement Three: Databases"
subtitle: "A normalized SQLite scene store, recursive SQL, and frame telemetry analyzed with SQL and Python"
permalink: /enhancement-three/
prev:
  title: "Enhancement Two"
  url: /enhancement-two/
---

<div class="buttons">
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/enhanced">Browse the enhanced code</a>
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/original">Browse the original code</a>
<a class="btn secondary" href="{{ '/documents/Hem_CS499_Milestone4_Narrative.docx' | relative_url }}">Narrative (Word)</a>
<a class="btn secondary" href="{{ '/downloads/Hem_CS499_Milestone4_Code.zip' | relative_url }}">Code at this milestone (zip)</a>
</div>

## At a glance

| Piece | What it does |
|---|---|
| `database/schema.sql` | Normalized STRICT tables with scene-scoped foreign keys and check constraints. The scene graph is a self-referencing `node` table. |
| `SQLiteSceneSource` | Loads the whole tree with one `WITH RECURSIVE` query through the same `ISceneSource` interface |
| `SqliteHandle` | RAII wrapper that only allows prepared statements |
| `TelemetryRecorder` | Writes one row per frame to a separate database in batches of 240 |
| `analysis/` | SQL window-function queries and a Python report that draws the chart below |

**Security:** prepared statements only, a read-only connection with query-only mode, file id, version, integrity, and foreign key checks on every load, and tests that prove SQL injection strings are stored as plain text. The test count grew to 98.

<figure>
  <img src="{{ '/assets/img/culling_by_scene_size.png' | relative_url }}" alt="Chart of frame time with culling on and off as scene size grows">
  <figcaption>Output of the Python telemetry report. Culling costs a little when everything is on screen and pays off as the scene grows.</figcaption>
</figure>

**Key files:** <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/database/schema.sql">schema.sql</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/database/ER_diagram.md">ER diagram</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/SQLiteSceneSource.cpp">SQLiteSceneSource.cpp</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/analysis/telemetry_queries.sql">telemetry_queries.sql</a>

## Narrative

### Artifact Description

The artifact for this enhancement is the same one I used in Milestones Two and Three, my final project from CS 330 Computational Graphics and Visualization, which I completed in 2026. It is a C++ program that uses OpenGL to recreate a photo of mushroom desk decorations on a tatami mat. Five objects stand on the points of a pentagram: a red spotted mushroom night light, a mushroom lamp, a small green mushroom figurine, a dice tower, and a driftwood mushroom cluster. Together with the floor, they are built from 26 basic shapes. The user can fly around the scene with the keyboard and mouse.

For this enhancement, I started from the code I finished in Milestone Three. By that point the program had a clean class structure, a scene graph, frustum culling, and a sorted render queue, but every value in the scene was still typed into the C++ source. Changing the color of one mushroom cap meant editing code and recompiling, and the program produced no data that could be saved or studied later.

### Justification for Inclusion

I chose this artifact for the databases category because it gave me a real reason to use a database instead of an exercise built around one. In Milestone Two, I moved the scene out of five hard-coded Render functions and into plain data behind an interface called ISceneSource, and I planned from the start that a SQLite source would plug into that interface. In Milestone Three, I built a scene graph, which is a tree. Storing a tree in a relational database and reading it back safely is a well-known problem, so the artifact let me show database skills that connect to the work I had already done.

The enhancement has three parts. The first is a normalized SQLite schema with tables for scenes, textures, materials, lights, mesh types, and nodes. The node table points to itself through a parent_id column, which is how a relational database stores a tree. Objects are the root nodes and their parts are the children. The schema protects itself with foreign keys, unique constraints, and check constraints on every number, and I used STRICT tables so a number column refuses text. One detail I am proud of is that the foreign keys from a part to its texture, material, and parent include the scene id. A plain key would only check that texture 7 exists somewhere, while this one also checks that it belongs to the same scene. A seed script rebuilds the original scene, and the build creates the database from it automatically.

The second part is a SQLiteSceneSource class that loads the scene. It reads the whole tree with one recursive common table expression ordered by depth, so every parent is read before its children, with a depth limit of 32 and a row limit. I wrote a small C++ wrapper around the SQLite C API that closes every handle automatically and only allows prepared statements, so no value from the database or the user is ever pasted into SQL. Because the renderer only knows about ISceneSource, it did not need to change at all. I also moved the two lights into the database, so the scene is now completely data.

The third part connects the project to my data analytics concentration. A TelemetryRecorder class saves one row per frame to a separate telemetry database, including frame time, CPU time, parts drawn and culled, and shader writes. I wrote SQL queries that use window functions to find the median and 95th percentile frame times, compare culling on and off, find frames that took more than twice as long as the frames before them, and split a run into stretches each time the user pressed the culling key. A Python script runs those queries, saves CSV files, and draws a chart. The benchmark from Milestone Three can now record its frames too, which gave me real data to analyze. In a test run, culling cost slightly more than it saved when every part was on screen, came close to breaking even at about 2,500 parts, and cut CPU time by between three and five times at 10,000 parts and above.

The improvement is easy to see. The scene can now be changed by editing one line of the seed script or the database itself, with no recompiling. Bad data is refused before it reaches the graphics card, and the program measures itself in a way that can be queried later. I added 25 unit tests, for a total of 98, and all of them pass. The most important new test loads the scene from a database built from the seed script and compares every object, part, texture, material, and light with the scene built in code. The values have to match exactly, not just closely.

### Course Outcomes

In Module One, I planned for this enhancement to mainly support Outcome 4, and I believe I met it. I used well-founded tools and techniques to build a complete data pipeline: a normalized relational schema, recursive SQL, the SQLite C API wrapped in RAII classes, a command-line tool that builds and checks databases as part of the CMake build, and analysis with SQL window functions and Python. These are the same tools used in industry for embedded data and performance analysis.

I also planned to make strong progress on Outcome 5, and this enhancement is where my security work went the furthest. Every value goes through prepared statements, and a test loads two classic SQL injection strings as the scene name to prove they are treated as plain text. The program opens the scene file read-only with query-only mode on, so the renderer has no way to change it. That follows the principle of least privilege, and the only program that writes scene files is the build tool. Telemetry goes to a different file on a different connection, and the recorder refuses to write into any file that is not a telemetry file. Extension loading is turned off and compiled out, triggers are off for the reader, and symbolic links are refused. Before trusting a file, the program checks its file id, schema version, integrity, and foreign keys. The foreign key check matters because another tool could edit the file with foreign keys turned off. I kept the SceneValidator from Milestone Two running on every load as well. The database cannot know some rules, such as the shader allowing only one directional light, and a test proves the validator catches a second one that the schema allows.

I planned to support Outcome 3 through the schema trade-offs and Outcome 2 through the ER diagram and my findings, and I covered both. For Outcome 3, I weighed SQLite against a server database, a self-referencing table against other ways of storing a tree, and per-frame writes against batched writes. For Outcome 2, I added an ER diagram that GitHub draws automatically, design notes, and a README section with the security measures in a table and the analysis chart.

I made two small updates to my plan. I planned a Python notebook for the analysis, but I wrote a plain Python script instead, because it runs from the command line, needs only the standard library, and can be rerun on any telemetry file. I also added lights to the database, which my plan listed but which needed a small change to the LightingRig class from Milestone Two. Outcome 1 is still planned for when the finished project is published on GitHub and in my professional self-assessment.

### Reflection on the Enhancement Process

The most useful thing I learned is that a database and a program should check data in layers, and that each layer catches different problems. At first I thought the check constraints made the C++ validator unnecessary. Then I realized a database file is just a file, and anyone can open it in another tool, turn off foreign keys, and change it. That is why the program now runs the foreign key check on every load and still validates the scene after loading. Writing tests for each layer showed me which mistakes each one catches and which ones it misses.

The recursive query taught me something I did not expect. I added the depth limit of 32 to stop a parent cycle from looping forever. When I wrote a test that made two parts point to each other, I realized the query could never reach them in the first place, because it only starts from objects that have no parent. The cycle was not an infinite loop. It was data that silently disappeared. So I added a check that compares the number of nodes read with the number of nodes in the scene and refuses the file if any are missing. The depth limit is still useful, but the count is what actually catches a cycle.

I also ran into a real bug in an older version of SQLite. When I first built the database from my seed script, it failed with an error saying it could not store a REAL value in a REAL column. After narrowing it down, I found that SQLite 3.37 mishandled default values in STRICT tables when several rows were inserted at once. I changed the seed script to write out every column, which works on every version, and I left a comment explaining why. Another challenge was getting the scene back exactly. The pentagram positions are calculated with sine and cosine, and I wanted the database to give back the very same 32-bit numbers. I learned that nine significant digits are enough to store any 32-bit float without losing anything, so the parity test can compare values exactly.

Finally, the telemetry changed how I think about measuring performance. Saving each frame in its own transaction would have made the program sync the file to disk about 60 times a second, which would slow down the very thing I was measuring. Writing 240 rows per transaction with one reused statement solved that. Keeping every frame instead of one average also showed things the Milestone Three benchmark could not. The hitch query found that the first frame after a new scene is built can be over 20 times slower than the frames around it, because every matrix starts out needing to be rebuilt. This enhancement made me more comfortable designing schemas, writing SQL beyond simple selects, and treating every piece of outside data as something to check before trusting it.
