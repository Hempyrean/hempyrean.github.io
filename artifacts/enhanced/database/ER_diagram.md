# Scene database: entity relationship diagram

GitHub draws the diagram below automatically. The scene tables are in `mushroom_scene.db` (from `schema.sql`), and the telemetry tables are in a separate file, `telemetry.db`, that the program writes to on its own connection.

```mermaid
erDiagram
    scene ||--o{ texture  : "has"
    scene ||--o{ material : "has"
    scene ||--o{ light    : "has"
    scene ||--o{ node     : "has"
    node  |o--o{ node     : "parent of"
    mesh_type ||--o{ node : "shape of"
    texture  |o--o{ node  : "covers"
    material ||--o{ node  : "surface of"

    scene {
        INTEGER scene_id PK
        TEXT name UK "1 to 128 characters"
        TEXT description
    }
    texture {
        INTEGER texture_id PK
        INTEGER scene_id FK
        TEXT tag "unique within the scene"
        TEXT file "relative path, no .., image extension"
    }
    material {
        INTEGER material_id PK
        INTEGER scene_id FK
        TEXT tag "unique within the scene"
        REAL diffuse_rgb "0 to 1"
        REAL specular_rgb "0 to 1"
        REAL shininess "1 to 256"
    }
    light {
        INTEGER light_id PK
        INTEGER scene_id FK
        TEXT kind "directional or point"
        INTEGER sort_order
        REAL direction_xyz
        REAL position_xyz
        REAL ambient_diffuse_specular "0 to 1"
    }
    mesh_type {
        INTEGER mesh_type_id PK
        TEXT name UK "Box, Cylinder, Torus, ..."
    }
    node {
        INTEGER node_id PK
        INTEGER scene_id FK
        INTEGER parent_id FK "NULL for an object"
        TEXT name
        INTEGER sort_order "draw order"
        INTEGER mesh_type_id FK "parts only"
        REAL scale_xyz "above 0"
        REAL rotation_xyz "degrees"
        REAL position_xyz "within 1000"
        INTEGER texture_id FK "NULL for a solid color"
        REAL uv_scale_uv
        REAL color_rgba "0 to 1"
        INTEGER material_id FK "parts only"
    }
```

```mermaid
erDiagram
    run_session ||--o{ frame_sample : "records"
    run_session {
        INTEGER session_id PK
        TEXT started_utc
        TEXT scene_name
        TEXT source "sqlite, builtin, or benchmark"
    }
    frame_sample {
        INTEGER session_id PK, FK
        INTEGER frame_index PK
        REAL frame_ms
        REAL cpu_ms
        INTEGER parts_total
        INTEGER parts_drawn
        INTEGER parts_culled
        INTEGER matrices_rebuilt
        INTEGER shader_writes
        INTEGER shader_writes_skipped
        INTEGER culling_on "0 or 1"
    }
```

## Design notes

**The tree is one table that points to itself.** The scene graph from Milestone Three is a tree. A relational table stores a tree by giving every row a `parent_id` that refers to another row in the same table. Objects are the roots, with `parent_id` set to NULL, and parts are their children. `SQLiteSceneSource` reads the whole tree with one `WITH RECURSIVE` query.

**Normalized tables.** A texture or material is stored once, and parts refer to it by id. Changing the `patina` material changes all four parts that use it: three on the dice tower and the cap of the green figurine. The mesh names are in their own lookup table, so a misspelled shape name is refused by a foreign key instead of reaching the renderer.

**Keys that include the scene.** `node` refers to `texture`, `material`, and its parent through two-column keys such as `(scene_id, texture_id)`. A single-column key would only check that texture 7 exists somewhere. The two-column key also checks that texture 7 belongs to the same scene, so one scene can never borrow another scene's rows.

**Constraints in the database and checks in the program.** The `CHECK` constraints stop bad values when the database is built or edited. The program still runs `SceneValidator` after every load, because a database file can be changed with any SQLite tool, including one that turns foreign keys off. The validator also checks things the database cannot know, such as the shader's limit of one directional light.

**Separate telemetry file.** The scene file is opened read-only. Performance data goes to a different file on a different connection, so the program never needs write access to the scene. `frame_sample` is a `WITHOUT ROWID` table keyed on `(session_id, frame_index)`, which stores each row in key order and saves space for a table that can grow to millions of rows.
