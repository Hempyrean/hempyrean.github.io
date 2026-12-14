-------------------------------------------------------------------------------
-- schema.sql
--
-- SQLite schema for the mushroom desk scene (CS 499 Milestone Four).
--
-- Every value that used to be typed into the C++ source is stored here:
-- textures, materials, lights, objects, and the parts of each object.
-- The scene graph from Milestone Three is a tree, and a relational
-- database stores a tree as a table that points to itself: every node
-- has a parent_id that refers to another row in the same table. Objects
-- are the roots (parent_id is NULL) and their parts are the children.
-- SQLiteSceneSource loads the whole tree with one recursive query.
--
-- The tables are normalized. A texture or material is stored once and
-- parts refer to it by id, so changing the "patina" material changes
-- every part that uses it.
--
-- The database protects itself from bad data with:
--   * FOREIGN KEY constraints, so a part cannot use a texture, material,
--     mesh, or parent that does not exist. The keys include scene_id, so
--     a part also cannot borrow a texture that belongs to another scene.
--   * UNIQUE constraints on tags and names within a scene.
--   * CHECK constraints on every number (scale above zero, colors from
--     0 to 1, shininess from 1 to 256, positions inside the world) and
--     on texture paths (relative, no "..", image extension only).
--   * STRICT tables, so a REAL column refuses text such as 'abc'.
-- The C++ SceneValidator checks the same rules again after loading,
-- because a database file can be edited by any tool.
--
-- Version: PRAGMA user_version = 1. PRAGMA application_id marks the file
-- as a mushroom scene database (0x4D534831, "MSH1"). The program refuses
-- any file with a different id or version.
--
-- Needs SQLite 3.37 or newer (STRICT tables).
--
-- CS 499 Computer Science Capstone, Milestone Four
-- Author: Mardi Hem
-------------------------------------------------------------------------------

PRAGMA foreign_keys = ON;

-- One row per scene. A database can hold several scenes.
CREATE TABLE scene (
    scene_id    INTEGER PRIMARY KEY,
    name        TEXT NOT NULL UNIQUE CHECK (length(name) BETWEEN 1 AND 128),
    description TEXT CHECK (description IS NULL OR length(description) <= 1000)
) STRICT;

-- Lookup table of the shapes the program can draw. The names must match
-- MeshTypeName() in SceneTypes.h. The C++ code maps each name to its
-- MeshType and refuses any name it does not know.
CREATE TABLE mesh_type (
    mesh_type_id INTEGER PRIMARY KEY,
    name         TEXT NOT NULL UNIQUE CHECK (length(name) BETWEEN 1 AND 32)
) STRICT;

CREATE TABLE texture (
    texture_id INTEGER PRIMARY KEY,
    scene_id   INTEGER NOT NULL REFERENCES scene (scene_id) ON DELETE CASCADE,
    tag        TEXT NOT NULL CHECK (length(tag) BETWEEN 1 AND 64),
    -- file is relative to the textures folder
    file       TEXT NOT NULL CHECK (
                   length(file) BETWEEN 5 AND 260
                   AND substr(file, 1, 1) NOT IN ('/', '\')
                   AND instr(file, ':') = 0
                   AND instr(file, '..') = 0
                   AND (lower(file) LIKE '%.jpg' OR lower(file) LIKE '%.jpeg'
                        OR lower(file) LIKE '%.png' OR lower(file) LIKE '%.bmp')),
    UNIQUE (scene_id, tag),
    UNIQUE (scene_id, texture_id)   -- target of the composite key in node
) STRICT;

CREATE TABLE material (
    material_id INTEGER PRIMARY KEY,
    scene_id    INTEGER NOT NULL REFERENCES scene (scene_id) ON DELETE CASCADE,
    tag         TEXT NOT NULL CHECK (length(tag) BETWEEN 1 AND 64),
    diffuse_r   REAL NOT NULL CHECK (diffuse_r  BETWEEN 0.0 AND 1.0),
    diffuse_g   REAL NOT NULL CHECK (diffuse_g  BETWEEN 0.0 AND 1.0),
    diffuse_b   REAL NOT NULL CHECK (diffuse_b  BETWEEN 0.0 AND 1.0),
    specular_r  REAL NOT NULL CHECK (specular_r BETWEEN 0.0 AND 1.0),
    specular_g  REAL NOT NULL CHECK (specular_g BETWEEN 0.0 AND 1.0),
    specular_b  REAL NOT NULL CHECK (specular_b BETWEEN 0.0 AND 1.0),
    shininess   REAL NOT NULL CHECK (shininess  BETWEEN 1.0 AND 256.0),
    UNIQUE (scene_id, tag),
    UNIQUE (scene_id, material_id)
) STRICT;

-- The shader has one directional light and five point lights.
-- Directional lights use the direction columns, point lights use the
-- position columns. The limits per kind are checked by SceneValidator.
CREATE TABLE light (
    light_id    INTEGER PRIMARY KEY,
    scene_id    INTEGER NOT NULL REFERENCES scene (scene_id) ON DELETE CASCADE,
    kind        TEXT NOT NULL CHECK (kind IN ('directional', 'point')),
    sort_order  INTEGER NOT NULL CHECK (sort_order >= 0),
    direction_x REAL NOT NULL DEFAULT 0.0,
    direction_y REAL NOT NULL DEFAULT -1.0,
    direction_z REAL NOT NULL DEFAULT 0.0,
    position_x  REAL NOT NULL DEFAULT 0.0 CHECK (abs(position_x) <= 1000.0),
    position_y  REAL NOT NULL DEFAULT 0.0 CHECK (abs(position_y) <= 1000.0),
    position_z  REAL NOT NULL DEFAULT 0.0 CHECK (abs(position_z) <= 1000.0),
    ambient_r   REAL NOT NULL CHECK (ambient_r  BETWEEN 0.0 AND 1.0),
    ambient_g   REAL NOT NULL CHECK (ambient_g  BETWEEN 0.0 AND 1.0),
    ambient_b   REAL NOT NULL CHECK (ambient_b  BETWEEN 0.0 AND 1.0),
    diffuse_r   REAL NOT NULL CHECK (diffuse_r  BETWEEN 0.0 AND 1.0),
    diffuse_g   REAL NOT NULL CHECK (diffuse_g  BETWEEN 0.0 AND 1.0),
    diffuse_b   REAL NOT NULL CHECK (diffuse_b  BETWEEN 0.0 AND 1.0),
    specular_r  REAL NOT NULL CHECK (specular_r BETWEEN 0.0 AND 1.0),
    specular_g  REAL NOT NULL CHECK (specular_g BETWEEN 0.0 AND 1.0),
    specular_b  REAL NOT NULL CHECK (specular_b BETWEEN 0.0 AND 1.0),
    -- a directional light needs a direction that is not zero
    CHECK (kind <> 'directional'
           OR direction_x <> 0.0 OR direction_y <> 0.0 OR direction_z <> 0.0),
    UNIQUE (scene_id, sort_order)
) STRICT;

-- The scene graph. A root node (parent_id NULL) is an object such as the
-- mushroom lamp, and its position is the object's base position. A child
-- node is a part such as the lamp's stem, with a mesh, a transform
-- relative to the object, an appearance, and a material.
CREATE TABLE node (
    node_id      INTEGER PRIMARY KEY,
    scene_id     INTEGER NOT NULL REFERENCES scene (scene_id) ON DELETE CASCADE,
    parent_id    INTEGER,
    name         TEXT NOT NULL CHECK (length(name) BETWEEN 1 AND 64),
    sort_order   INTEGER NOT NULL CHECK (sort_order >= 0),   -- draw order among siblings

    mesh_type_id INTEGER REFERENCES mesh_type (mesh_type_id),

    scale_x      REAL NOT NULL DEFAULT 1.0 CHECK (scale_x > 0.0 AND scale_x <= 1000.0),
    scale_y      REAL NOT NULL DEFAULT 1.0 CHECK (scale_y > 0.0 AND scale_y <= 1000.0),
    scale_z      REAL NOT NULL DEFAULT 1.0 CHECK (scale_z > 0.0 AND scale_z <= 1000.0),
    rotation_x   REAL NOT NULL DEFAULT 0.0 CHECK (abs(rotation_x) <= 360.0),
    rotation_y   REAL NOT NULL DEFAULT 0.0 CHECK (abs(rotation_y) <= 360.0),
    rotation_z   REAL NOT NULL DEFAULT 0.0 CHECK (abs(rotation_z) <= 360.0),
    position_x   REAL NOT NULL DEFAULT 0.0 CHECK (abs(position_x) <= 1000.0),
    position_y   REAL NOT NULL DEFAULT 0.0 CHECK (abs(position_y) <= 1000.0),
    position_z   REAL NOT NULL DEFAULT 0.0 CHECK (abs(position_z) <= 1000.0),

    -- appearance: a texture (with tiling) or a solid color
    texture_id   INTEGER,
    uv_scale_u   REAL NOT NULL DEFAULT 1.0 CHECK (uv_scale_u > 0.0 AND uv_scale_u <= 1000.0),
    uv_scale_v   REAL NOT NULL DEFAULT 1.0 CHECK (uv_scale_v > 0.0 AND uv_scale_v <= 1000.0),
    color_r      REAL NOT NULL DEFAULT 1.0 CHECK (color_r BETWEEN 0.0 AND 1.0),
    color_g      REAL NOT NULL DEFAULT 1.0 CHECK (color_g BETWEEN 0.0 AND 1.0),
    color_b      REAL NOT NULL DEFAULT 1.0 CHECK (color_b BETWEEN 0.0 AND 1.0),
    color_a      REAL NOT NULL DEFAULT 1.0 CHECK (color_a BETWEEN 0.0 AND 1.0),

    material_id  INTEGER,

    -- a node can never be its own parent
    CHECK (parent_id IS NULL OR parent_id <> node_id),
    -- objects have no mesh, texture, or material; parts must have a mesh
    -- and a material
    CHECK ((parent_id IS NULL AND mesh_type_id IS NULL AND texture_id IS NULL AND material_id IS NULL)
        OR (parent_id IS NOT NULL AND mesh_type_id IS NOT NULL AND material_id IS NOT NULL)),

    UNIQUE (scene_id, node_id),
    -- the parent, texture, and material must belong to the same scene
    FOREIGN KEY (scene_id, parent_id)   REFERENCES node (scene_id, node_id) ON DELETE CASCADE,
    FOREIGN KEY (scene_id, texture_id)  REFERENCES texture (scene_id, texture_id),
    FOREIGN KEY (scene_id, material_id) REFERENCES material (scene_id, material_id)
) STRICT;

-- part names are unique within their object, object names within a scene
CREATE UNIQUE INDEX node_part_name   ON node (parent_id, name) WHERE parent_id IS NOT NULL;
CREATE UNIQUE INDEX node_object_name ON node (scene_id, name)  WHERE parent_id IS NULL;
-- the recursive query walks from parent to children, so index parent_id
CREATE INDEX node_children ON node (parent_id, sort_order);
CREATE INDEX node_roots    ON node (scene_id, sort_order) WHERE parent_id IS NULL;
-- foreign key columns are indexed so deleting a texture or material
-- does not scan the whole node table
CREATE INDEX node_texture  ON node (texture_id)  WHERE texture_id IS NOT NULL;
CREATE INDEX node_material ON node (material_id);

-- the shapes ShapeMeshes can draw (names match MeshTypeName())
INSERT INTO mesh_type (mesh_type_id, name) VALUES
    (1, 'Box'), (2, 'Plane'), (3, 'Cylinder'), (4, 'Cone'), (5, 'Prism'),
    (6, 'Pyramid4'), (7, 'Sphere'), (8, 'HalfSphere'), (9, 'TaperedCylinder'),
    (10, 'Torus');

PRAGMA application_id = 1297303601;   -- 0x4D534831, "MSH1"
PRAGMA user_version = 1;
