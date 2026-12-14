# CS 499 Enhancements: Software Design and Engineering, Algorithms and Data Structures, Databases

**Artifact:** CS 330 Computational Graphics and Visualization final project, the OpenGL mushroom desk scene (C++, 2026)
**Enhancement author:** Mardi Hem

This folder holds the enhanced version of the program. The original CS 330 project sits one folder up, in `Projects/7-1_FinalProjectMilestones`, and has not been changed. The SNHU framework code (ShaderManager, ShapeMeshes, ViewManager, camera) and the third-party libraries (GLFW, GLEW, GLM, stb_image) are reused from the original project. ViewManager was copied here with an added `#pragma once` include guard, and in Milestone Three it also keeps the camera matrix for culling. ShapeMeshes was copied here in Milestone Three to fix its GPU memory leak. Milestone Four adds SQLite, which is not included and must be downloaded once (see Building).

## Milestone Two: what changed

The original `SceneManager` class was 957 lines long and did every job in the program. It is now split into small classes that each have one responsibility.

| Class | Job | Problem from the code review it fixes |
|---|---|---|
| `TextureManager` | Owns every OpenGL texture and frees it in its destructor (RAII). | `DestroyGLTextures()` called `glGenTextures()` instead of `glDeleteTextures()`, so textures were never freed. Image memory leaked when a file had an unsupported channel count. A missing texture sent slot -1 to the shader with no warning. |
| `TextureRegistry` | Maps texture tags to slots with a hash map and enforces the texture-unit limit. | A 17th texture would write past the end of the fixed 16-slot array (buffer overflow). Lookups were an O(n) search copied into two methods. |
| `TexturePathPolicy` | Allows only safe relative image paths inside the textures folder. | File paths were never checked before opening. |
| `MaterialLibrary` | Stores materials and sends one to the shader before each mesh is drawn. | The material system was declared but never finished, so `material.diffuseColor` stayed at zero and only ambient light reached the scene. This is why the original looked flat. |
| `LightingRig` | Sets up the two scene lights. | Lighting setup was mixed into the scene class. |
| `Transform` | Turns scale, rotation, and position into a model matrix. | The same five variables and long argument list were repeated 26 times. |
| `ISceneSource` / `HardcodedSceneSource` | Supplies the scene as data. | Every value was hard-coded inside five Render functions. A SQLite source will plug into this same interface in Category Three. |
| `SceneValidator` | Checks every value before the renderer uses it. | Nothing checked scene data. This matters once data comes from a database. |
| `SceneManager` | Connects the classes and draws every part in one loop (181 lines). | |

`MainCode.cpp` now checks every startup step (window, GLEW, shader load and link, scene preparation) and destroys the scene, shader program, and managers before `glfwTerminate()`. In the original, the SceneManager was a global that was destroyed after the OpenGL context was already gone. `glClearColor()` also moved out of the render loop.

The scene itself looks the same, apart from the lighting fix. The pentagram points and the red mushroom's dots are now calculated from a radius and angle instead of typed in by hand. The unit tests confirm they match the original values. While writing those tests, I found that the original hand-typed dot positions were rounded and sat up to 0.0003 units away from the exact positions, which is far too small to see.

## Milestone Three: algorithms and data structures

Milestone Two drew every part on every frame, in the order the scene listed them, and rebuilt every model matrix each time. Milestone Three adds a scene graph, frustum culling, and a sorted render queue. All of the new code is in `scene_core`, which has no OpenGL calls, so it is unit tested and timed by the benchmark.

| Class | Data structure or algorithm | Cost | Why |
|---|---|---|---|
| `SceneGraph` | Tree stored in one `std::vector`, nodes linked by index. A parent is always added before its children, so the vector is already in topological order. | Update: O(n) checks, matrix work only for changed nodes. Name lookup: O(1) average with a hash map. | Contiguous memory, no dangling pointers, no recursion, and cycles are impossible. Limits on depth (32) and size (about one million nodes) reject bad outside data. |
| Dirty flags | A changed node is marked dirty, and the update pass rebuilds a node only if it or an ancestor changed. | A still scene rebuilds 0 matrices per frame. Moving one object rebuilds only its subtree. | Milestone Two rebuilt all 26 matrices every frame even though nothing moves. |
| `Bounds` | A local box per mesh type, taken from the ShapeMeshes vertex data, and a sphere around it. Both are moved to world space and cached with the world matrix. | O(1) per part, only when the part moves. | Uses Arvo's method for the box, so no corners need to be transformed one by one. |
| `Frustum` | Six planes pulled from projection times view (Gribb and Hartmann). Two-stage test: the sphere first, then the box only when the sphere crosses a plane. | O(n) per frame, six dot products per part. | Works for both the perspective and orthographic view. If the matrix is broken it marks itself invalid and draws everything (fail open). |
| `RenderQueue` | One 64-bit sort key per part: material, texture, mesh, and the part index. Transparent parts go last, farthest first. | O(n log n) per frame with `std::sort`. The queue keeps its memory between frames. | Groups parts that share shader values. Values that would overflow their part of the key are refused. |
| `UniformStateCache` | Remembers the values the shader already holds and skips writes that would not change anything. | O(1) per part. | Together with the sorted queue, the scene needs 84 shader writes per frame instead of 166. |
| `RenderPlanner` | Builds the graph once and turns texture and material names into small integers. | No string hashing during a frame. | Milestone Two did two hash map lookups by name for every part on every frame. |

The sort order was chosen by measuring, not guessing. The common rule is to put the mesh first, but the SNHU `ShapeMeshes` class binds and unbinds its vertex array on every draw, so grouping by mesh saves nothing here while a material change costs three shader writes. With the mesh first, the scene needed 119 writes per frame, which is worse than the 95 needed in plain scene order. With the material first, it needs 84.

Press **C** while the program runs to turn culling on and off. Every two seconds the console shows how many parts were drawn and culled, how many matrices were rebuilt, and how many shader writes were skipped.

### Benchmark

`scene_benchmark` copies the five mushroom objects into a grid and times one frame of CPU work, with the camera flying low over one corner. Results from a Release build on Windows with Visual Studio 2022 (Win32). Numbers will differ by machine:

| Parts | Milestone Two (ms) | M3, no culling (ms) | M3, still (ms) | M3, 5% moving (ms) | Parts drawn (M3) | Shader writes, M2 to M3 |
|---:|---:|---:|---:|---:|---:|---|
| 26 | 0.0055 | 0.0016 | 0.0073 | 0.0029 | 26 | 166 to 84 |
| 401 | 0.0797 | 0.0092 | 0.0135 | 0.0173 | 401 | 2,551 to 459 |
| 2,501 | 0.5085 | 0.0564 | 0.0696 | 0.0931 | 1,753 | 15,907 to 1,811 |
| 10,001 | 2.0067 | 0.4659 | 0.1863 | 0.2733 | 1,879 | 63,607 to 1,937 |
| 40,001 | 8.0495 | 2.1673 | 0.5921 | 0.9801 | 1,879 | 254,407 to 1,937 |
| 99,226 | 20.1995 | 6.2562 | 1.6895 | 2.6653 | 1,879 | 631,078 to 1,937 |

Two trade-offs show up in the numbers. When everything is in view, as in the 26-part and 401-part rows, culling is extra work and runs slower than leaving it off. At 26 parts the times are only a few microseconds, so fixed setup costs and timing noise matter more than the algorithms. At the largest size, sorting is O(n log n) and becomes the biggest cost when culling is off. Only CPU time is measured, so the real savings are larger: every culled part is also a draw call the GPU never receives. The results are also saved to `benchmark_results.csv`.

## Milestone Four: databases

Until now, every value in the scene was still written in C++, so changing a color meant recompiling. Milestone Four moves the whole scene into a SQLite database and adds a second database that records how fast every frame runs.

| File | What it does |
|---|---|
| `database/schema.sql` | Normalized schema: `scene`, `texture`, `material`, `light`, `mesh_type`, and `node`. The scene graph is stored in `node`, a table that points to itself through `parent_id`. Foreign keys, `UNIQUE`, and `CHECK` constraints refuse bad rows, and STRICT tables refuse text in number columns. |
| `database/seed_mushroom_scene.sql` | The CS 330 scene as data. Rows refer to each other by name, so a part can be changed by editing one line. |
| `database/ER_diagram.md` | Entity relationship diagram (drawn by GitHub) and design notes. |
| `SqliteHandle` | Small RAII wrapper around the SQLite C API. Prepared statements only, strict type checks when reading, and a transaction class that rolls back unless committed. |
| `SQLiteSceneSource` | Implements `ISceneSource` from Milestone Two, so the renderer did not change. Loads the whole scene graph with one `WITH RECURSIVE` query. |
| `SceneDatabase` | File id and version checks, building a database from the scripts, and saving a scene with prepared `INSERT` statements. |
| `TelemetryRecorder` | Saves one row per frame to `telemetry.db`, written in batches of 240 rows per transaction on its own connection. |
| `tools/SceneDbTool.cpp` | `scene_db_tool`, which builds, exports, and checks scene databases. The build runs it to create `mushroom_scene.db` next to the program. |
| `analysis/` | SQL queries with window functions and a Python report that charts the telemetry. |

The lights also moved into data. `LightingRig` now applies whatever lights the scene lists, and `SceneValidator` checks them against the shader's limits.

### How the scene is loaded

`SQLiteSceneSource` opens the file read-only, checks that it really is a scene database, finds the scene by name, and reads the tree in one query:

```sql
WITH RECURSIVE tree (node_id, depth) AS (
    SELECT node_id, 0 FROM node
     WHERE scene_id = ?1 AND parent_id IS NULL          -- the objects
    UNION ALL
    SELECT child.node_id, tree.depth + 1 FROM node AS child
      JOIN tree ON child.parent_id = tree.node_id       -- their children
     WHERE child.scene_id = ?1 AND tree.depth < ?2      -- depth limit (32)
)
SELECT ... FROM tree JOIN node ... ORDER BY tree.depth, n.sort_order LIMIT ?3
```

Ordering by depth means every parent is read before its children, which is the same order `SceneGraph` stores its nodes in. After the query, the number of nodes read is compared with the number of nodes in the scene. A node that was not reached is in a parent cycle or points to a missing parent, and the load is refused. `SceneManager` then runs `SceneValidator` on the result, the same as for the built-in scene.

### Security

| Threat | What stops it |
|---|---|
| SQL injection through the scene name or any other value | Every value is sent with `sqlite3_bind_*`. There is no code that builds SQL from data, and `Prepare()` refuses a string with more than one statement in it. A test loads the scene names `x' OR '1'='1` and `'; DROP TABLE node; --` and checks that nothing matches and nothing is deleted. |
| The renderer changing or damaging the scene | The scene file is opened `SQLITE_OPEN_READONLY` with `PRAGMA query_only` on (least privilege). Only the build tool writes scene files. |
| A planted trigger, view, or extension in a database file | Extension loading is off (and compiled out), triggers are off for the reader, and `TRUSTED_SCHEMA` is off. |
| A swapped or wrong file | Symbolic links are refused. The file must have application id `0x4D534831` ("MSH1") and schema version 1, and must pass `PRAGMA quick_check`. A missing file is reported, never created. |
| Rows edited by another tool with foreign keys off | `PRAGMA foreign_key_check` runs on every load and refuses the file if any reference is broken. |
| Parent cycles or very deep trees | The recursive query stops at 32 levels, and unreached nodes are counted and refused. |
| Huge or malformed values | `LIMIT` on every query, `sqlite3_limit` on text and statement size, length checks on every string, type checks on every column, and `SceneValidator` on the whole scene. |
| Unsafe texture paths | A `CHECK` constraint in the schema and `TexturePathPolicy` in the program both refuse `..`, absolute paths, drive letters, and non-image files. |
| Telemetry writing into the wrong file | The recorder only writes to a new empty file or a file with the telemetry id `0x4D534854`, so it can never add tables to the scene database. |

### Telemetry and analysis

The program records every frame to `telemetry.db`: frame time, CPU time, parts drawn and culled, matrices rebuilt, shader writes, and whether culling was on. Writing one row per transaction would sync the file to disk 60 times a second and slow down the very thing being measured, so rows are kept in memory and written 240 at a time in one transaction with one reused prepared statement.

`analysis/telemetry_queries.sql` has five named queries. They use window functions (`ROW_NUMBER`, `COUNT OVER`, `AVG OVER` with a 60-frame window, and `LAG`) for percentiles, hitches, and each stretch between presses of the C key. `analysis/telemetry_report.py` runs them on a read-only connection, prints the tables, saves CSV files, and draws a chart if matplotlib is installed.

The benchmark can record too: `scene_benchmark --telemetry benchmark_telemetry.db`. `analysis/sample_output/` holds the report from one such run. **Those numbers come from a Linux test machine, not the Windows machine used for the Milestone Three table, so the times differ.** The pattern is the same: culling costs a little when everything is on screen and saves about four times the CPU work at 10,000 parts and above.

![CPU time per frame with culling on and off](analysis/sample_output/culling_by_scene_size.png)

The `hitches` query also found something the averages hid. Several of the biggest hitches (frames 4000, 8000, 8400, and 8800, up to 26 times slower than the frames before them) are the first frame after a new, larger scene is built. That frame rebuilds every matrix because every node starts out dirty. The rest of the list is made of tiny spikes under 0.02 ms in the 26-part scene, which look like the operating system briefly pausing the program. Neither showed up in the Milestone Three averages, because those kept one number per run instead of every frame.

## Class structure

```
main()
  |-- ViewManager            (SNHU framework: window, camera, input)
  |-- ShaderManager          (SNHU framework)
  '-- SceneManager
        |-- ISceneSource  <---- HardcodedSceneSource   (--builtin)
        |                 <---- SQLiteSceneSource      (Milestone Four, default)
        |                          '-- SqliteHandle, SceneDatabase --> mushroom_scene.db (read-only)
        |-- SceneValidator
        |-- TextureManager ---- TextureRegistry, TexturePathPolicy
        |-- RenderPlanner        (Milestone Three)
        |     |-- SceneGraph ---- Bounds
        |     |-- Frustum
        |     '-- RenderQueue
        |-- UniformStateCache --.   (Milestone Three)
        |-- LightingRig --------+--> IUniformSink <---- ShaderUniformSink (OpenGL)
        |                       '                  <---- RecordingUniformSink (tests)
        '-- ShapeMeshes          (SNHU framework, leak fixed in Milestone Three)

  TelemetryRecorder (Milestone Four) --> telemetry.db (own connection, batched writes)
```

`IUniformSink` is a small interface for writing shader uniforms. The materials and lights write through it, so the tests can check exactly what would be sent to the shader without opening a window.

## Building

The Visual Studio-only `.vcxproj` is replaced by a CMake build that works on Windows and Linux.

**First, add SQLite (Milestone Four).** Download the SQLite amalgamation zip and copy `sqlite3.c` and `sqlite3.h` into `third_party/sqlite`. The steps are in `third_party/sqlite/README.md`. On Linux, the system `libsqlite3-dev` package works too.

**Windows, Visual Studio 2022.** Open a Developer Command Prompt in this folder and run:

```
cmake -S . -B build -A Win32
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
build\Debug\MushroomScene.exe
```

To run the benchmark, build it in Release so the timings mean something:

```
cmake --build build --config Release --target scene_benchmark
build\Release\scene_benchmark.exe
```

The `-A Win32` part is required because the GLEW and GLFW libraries bundled with the CS 330 project are 32-bit. You can also open `build\MushroomScene.sln` in Visual Studio and press F5.

**Linux.** Install `libglfw3-dev`, `libglew-dev`, and the OpenGL development package, then run:

```
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/MushroomScene
./build/scene_benchmark
```

The build copies `shaders/` and `textures/` next to the program and creates `mushroom_scene.db` there from the SQL scripts. The program must be started from that folder.

**Command-line options (Milestone Four).** All are optional.

| Option | Effect |
|---|---|
| `--db FILE` | Load the scene from another database file (default `mushroom_scene.db`). |
| `--scene NAME` | Load another scene from the database (default `Mushroom Desk Scene`). |
| `--builtin` | Use the scene built into the code instead of the database. |
| `--telemetry FILE` | Record frames to another file (default `telemetry.db`). |
| `--no-telemetry` | Do not record frames. |

**Working with the database.** To change the scene, edit `database/seed_mushroom_scene.sql` and rebuild, or edit `mushroom_scene.db` directly in a tool such as DB Browser for SQLite. Then run `scene_db_tool check mushroom_scene.db` to see whether the program will accept it. `scene_db_tool export-builtin out.db database/schema.sql` saves the scene from `HardcodedSceneSource` into a new database.

**Analysis.** After running the program or the benchmark with telemetry:

```
python analysis/telemetry_report.py telemetry.db --out telemetry_report
```

Python 3 is all that is needed. If matplotlib is installed (`pip install matplotlib`), the report also draws a chart.

## Unit tests

There are 98 tests in `tests/`, using a small built-in test framework so nothing extra has to be downloaded. All 98 pass.

The 34 from Milestone Two cover the transform math (including a check against the exact formula from the original `SetTransformations()`), the texture limit that fixes the overflow, duplicate and invalid tags, safe and unsafe file paths, materials and the default fallback, the lighting setup, scene parity with the original (6 objects, 26 meshes, same draw order, same positions), and every validation rule.

The 39 from Milestone Three cover the scene graph (every part gets exactly the matrix Milestone Two used, a still scene rebuilds nothing, moving the lamp rebuilds only its 4 nodes, and bad names, parents, ids, and too-deep trees are refused), the bounds and frustum (normalized planes, inside, outside, and crossing cases in both projections, the two-stage test, and a broken camera matrix that fails open), culling on the real scene (all 26 parts visible from the starting camera, all 26 culled when looking away), and the render queue and state cache (sort order, transparent parts last and farthest first, bad depth values, overflow checks, fewer shader writes, and the shader still holding the correct values for every part).

The 25 from Milestone Four each use their own database in a temporary folder. They cover parity (the seed script and the export both give back the built-in scene exactly, value for value), the scene name being bound and not injected, the read-only connection refusing every kind of write, `Prepare()` refusing two statements, missing, wrong, fake, and wrong-version files, every kind of `CHECK` constraint, seven unsafe texture paths, foreign keys including the cross-scene case, broken references written with foreign keys off, a parent cycle, a part nested too deep, a failed save leaving nothing behind, editing the database to change the scene without recompiling, the validator catching a second directional light the schema allows, lights from data, and the telemetry recorder (batches, flush on exit, one session per run, cleaning bad values, and refusing to write into the scene database).

## Controls

The controls are unchanged from CS 330. W, A, S, D, Q, and E move the camera, the mouse looks around, the scroll wheel changes speed, and P and O switch between perspective and orthographic views.

## Fixed in Milestone Three

The Milestone Two README noted that the SNHU `ShapeMeshes` class never deleted its vertex buffers. ShapeMeshes is now copied into `src/` with three changes: a destructor that deletes every vertex array and buffer, mesh handles that start at zero (the original read uninitialized handles in its `vao == 0` checks), and copying turned off so two copies cannot delete the same buffers. While checking the Linux build, I also found that `ShapeMeshes.cpp` included `"shapemeshes.h"` in lowercase, which only works on Windows, so the Linux build could not have compiled it. That include is fixed too.

## Known limitations

The benchmark measures CPU time only. The program has not been profiled on a GPU, and the frame rate it shows depends on the machine. The scene graph is ready for objects that move, but the mushroom scene is still, so the dirty flags only show their full value in the benchmark and in the tests.

The database can store a tree of any depth, and the recursive query reads one, but `SceneDefinition` still has only objects and parts, so a part inside a part is refused with a clear message. Allowing deeper trees would mean changing `SceneDefinition` and `RenderPlanner`, not the database. The telemetry file grows with every run and is never trimmed automatically, though each session stops recording after about nine hours of frames.
