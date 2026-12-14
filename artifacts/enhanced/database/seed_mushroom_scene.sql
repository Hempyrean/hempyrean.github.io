-------------------------------------------------------------------------------
-- seed_mushroom_scene.sql
--
-- The CS 330 mushroom desk scene as data. Run after schema.sql:
--     scene_db_tool create mushroom_scene.db schema.sql seed_mushroom_scene.sql
-- The build does this automatically and puts mushroom_scene.db next to the
-- program.
--
-- Every value matches HardcodedSceneSource exactly. The unit test
-- SeedDatabaseMatchesBuiltInScene loads this file and compares every
-- object, part, texture, material, and light with the built-in scene.
-- The pentagram positions are written to 9 significant digits, which is
-- enough to give back the exact same 32-bit float the C++ code computes.
--
-- Rows refer to each other by tag and name instead of by id number, so a
-- part can be moved, added, or recolored by editing one line, without
-- recompiling the program. The schema's constraints refuse a bad edit
-- (for example a negative scale or a texture path with "..") when the
-- database is built.
--
-- CS 499 Computer Science Capstone, Milestone Four
-- Author: Mardi Hem
-------------------------------------------------------------------------------

INSERT INTO scene (scene_id, name, description) VALUES
    (1, 'Mushroom Desk Scene', 'Five mushroom desk decorations on the points of a pentagram, on a tatami mat (CS 330 final project)');

-- textures, in slot order (the files are in the textures folder)
INSERT INTO texture (scene_id, tag, file) VALUES
    (1, 'tatami_mat', 'tatami_mat.jpg'),
    (1, 'wood_base', 'wood_base.jpg'),
    (1, 'plastic_smooth', 'plastic_smooth.jpg'),
    (1, 'plastic_bumpy', 'plastic_bumpy.jpg'),
    (1, 'metal_dark', 'metal_dark.jpg'),
    (1, 'green_patina', 'green_patina.jpg'),
    (1, 'green_verdigris', 'green_verdigris.jpg'),
    (1, 'driftwood', 'driftwood.jpg');

-- materials: matte surfaces have low specular and shininess, glossy ones high
INSERT INTO material (scene_id, tag, diffuse_r, diffuse_g, diffuse_b,
                      specular_r, specular_g, specular_b, shininess) VALUES
    (1, 'tatami',          0.9, 0.9, 0.9, 0.1, 0.1, 0.1, 8.0),
    (1, 'wood',            0.85, 0.85, 0.85, 0.2, 0.2, 0.2, 16.0),
    (1, 'driftwood',       0.85, 0.85, 0.85, 0.05, 0.05, 0.05, 4.0),
    (1, 'plastic',         1.0, 1.0, 1.0, 0.6, 0.6, 0.6, 64.0),
    (1, 'glazed_ceramic',  1.0, 1.0, 1.0, 0.5, 0.5, 0.5, 48.0),
    (1, 'metal',           0.8, 0.8, 0.8, 0.9, 0.9, 0.9, 96.0),
    (1, 'patina',          0.9, 0.9, 0.9, 0.35, 0.35, 0.35, 32.0),
    (1, 'stone',           0.8, 0.8, 0.8, 0.1, 0.1, 0.1, 4.0),
    (1, 'moss',            0.9, 0.9, 0.9, 0.05, 0.05, 0.05, 2.0),
    (1, 'resin',           0.95, 0.95, 0.95, 0.45, 0.45, 0.45, 40.0);

-- lights: an overhead key light and a soft fill light near the camera
INSERT INTO light (scene_id, kind, sort_order, direction_x, direction_y, direction_z,
                   position_x, position_y, position_z, ambient_r, ambient_g, ambient_b,
                   diffuse_r, diffuse_g, diffuse_b, specular_r, specular_g, specular_b) VALUES
    (1, 'directional', 0,
        -0.33686078, -0.84215194, -0.42107597, 0.0, 0.0, 0.0, 0.25, 0.25, 0.25, 0.8, 0.8, 0.8, 1.0, 1.0, 1.0),
    (1, 'point', 1,
        0.0, -1.0, 0.0, 0.0, 8.0, 10.0, 0.15, 0.15, 0.15, 0.5, 0.5, 0.5, 0.3, 0.3, 0.3);

-- objects: the root nodes of the scene graph. position is the object's
-- base position. The five objects stand on the points of a pentagram with
-- a radius of 4, and the draw order matches the original RenderScene().
-- (every column is written out, so the file also works with SQLite 3.37,
-- which mishandled DEFAULT values in STRICT tables in multi-row inserts)
INSERT INTO node (scene_id, parent_id, name, sort_order, position_x, position_y, position_z,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  uv_scale_u, uv_scale_v, color_r, color_g, color_b, color_a) VALUES
    (1, NULL, 'tatami_floor',                0, 0.0, 0.0, 0.0,
        1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0),
    (1, NULL, 'red_spotted_mushroom',        1, -2.3511407, 0.0, 3.236068,
        1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0),
    (1, NULL, 'mushroom_lamp',               2, -3.8042262, 0.0, -1.2360679,
        1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0),
    (1, NULL, 'green_mushroom_figurine',     3, -1.7484555e-07, 0.0, -4.0,
        1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0),
    (1, NULL, 'dice_tower',                  4, 3.8042262, 0.0, -1.236068,
        1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0),
    (1, NULL, 'driftwood_mushroom_cluster',  5, 2.3511412, 0.0, 3.236068,
        1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0);

-- parts of tatami_floor (positions are relative to the object's base)
WITH p (name, sort_order, mesh, sx, sy, sz, rx, ry, rz, px, py, pz, tex, u, v, r, g, b, a, mat) AS (VALUES
        ('mat', 0, 'Plane',
            20.0, 1.0, 10.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            'tatami_mat', 4.0, 2.0, 1.0, 1.0, 1.0, 1.0, 'tatami')
)
INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v,
                  color_r, color_g, color_b, color_a, material_id)
SELECT 1, parent.node_id, p.name, p.sort_order, mesh.mesh_type_id,
       p.sx, p.sy, p.sz, p.rx, p.ry, p.rz, p.px, p.py, p.pz,
       tex.texture_id, p.u, p.v, p.r, p.g, p.b, p.a, mat.material_id
  FROM p
  JOIN node AS parent ON parent.scene_id = 1 AND parent.parent_id IS NULL AND parent.name = 'tatami_floor'
  JOIN mesh_type AS mesh ON mesh.name = p.mesh
  JOIN material AS mat ON mat.scene_id = 1 AND mat.tag = p.mat
  LEFT JOIN texture AS tex ON tex.scene_id = 1 AND tex.tag = p.tex;

-- parts of red_spotted_mushroom (positions are relative to the object's base)
WITH p (name, sort_order, mesh, sx, sy, sz, rx, ry, rz, px, py, pz, tex, u, v, r, g, b, a, mat) AS (VALUES
        ('stem', 0, 'TaperedCylinder',
            1.3, 2.0, 1.3, 180.0, 0.0, 0.0, 0.0, 2.0, 0.0,
            NULL, 1.0, 1.0, 0.97, 0.95, 0.92, 1.0, 'glazed_ceramic'),
        ('cap', 1, 'HalfSphere',
            1.8, 1.8, 1.8, 0.0, 0.0, 0.0, 0.0, 2.0, 0.0,
            NULL, 1.0, 1.0, 0.91, 0.24, 0.2, 1.0, 'glazed_ceramic'),
        ('dot_0', 2, 'Sphere',
            0.32, 0.32, 0.32, 0.0, 0.0, 0.0, 0.0, 3.8, 0.0,
            NULL, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'glazed_ceramic'),
        ('dot_1', 3, 'Sphere',
            0.32, 0.32, 0.32, 0.0, 0.0, 0.0, 1.4744737, 3.0324376, 0.0,
            NULL, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'glazed_ceramic'),
        ('dot_2', 4, 'Sphere',
            0.32, 0.32, 0.32, 0.0, 0.0, 0.0, -6.445129e-08, 3.0324376, 1.4744737,
            NULL, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'glazed_ceramic'),
        ('dot_3', 5, 'Sphere',
            0.32, 0.32, 0.32, 0.0, 0.0, 0.0, -1.4744737, 3.0324376, -1.2890258e-07,
            NULL, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'glazed_ceramic'),
        ('dot_4', 6, 'Sphere',
            0.32, 0.32, 0.32, 0.0, 0.0, 0.0, 1.7582924e-08, 3.0324376, -1.4744737,
            NULL, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'glazed_ceramic')
)
INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v,
                  color_r, color_g, color_b, color_a, material_id)
SELECT 1, parent.node_id, p.name, p.sort_order, mesh.mesh_type_id,
       p.sx, p.sy, p.sz, p.rx, p.ry, p.rz, p.px, p.py, p.pz,
       tex.texture_id, p.u, p.v, p.r, p.g, p.b, p.a, mat.material_id
  FROM p
  JOIN node AS parent ON parent.scene_id = 1 AND parent.parent_id IS NULL AND parent.name = 'red_spotted_mushroom'
  JOIN mesh_type AS mesh ON mesh.name = p.mesh
  JOIN material AS mat ON mat.scene_id = 1 AND mat.tag = p.mat
  LEFT JOIN texture AS tex ON tex.scene_id = 1 AND tex.tag = p.tex;

-- parts of mushroom_lamp (positions are relative to the object's base)
WITH p (name, sort_order, mesh, sx, sy, sz, rx, ry, rz, px, py, pz, tex, u, v, r, g, b, a, mat) AS (VALUES
        ('wood_base', 0, 'Cylinder',
            1.3, 0.4, 1.3, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            'wood_base', 2.0, 4.0, 1.0, 1.0, 1.0, 1.0, 'wood'),
        ('stem', 1, 'Cylinder',
            0.25, 2.0, 0.25, 0.0, 0.0, 0.0, 0.0, 0.4, 0.0,
            'plastic_smooth', 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'plastic'),
        ('cap', 2, 'HalfSphere',
            1.6, 0.9, 1.6, 0.0, 0.0, 0.0, 0.0, 2.4, 0.0,
            'plastic_bumpy', 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'plastic')
)
INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v,
                  color_r, color_g, color_b, color_a, material_id)
SELECT 1, parent.node_id, p.name, p.sort_order, mesh.mesh_type_id,
       p.sx, p.sy, p.sz, p.rx, p.ry, p.rz, p.px, p.py, p.pz,
       tex.texture_id, p.u, p.v, p.r, p.g, p.b, p.a, mat.material_id
  FROM p
  JOIN node AS parent ON parent.scene_id = 1 AND parent.parent_id IS NULL AND parent.name = 'mushroom_lamp'
  JOIN mesh_type AS mesh ON mesh.name = p.mesh
  JOIN material AS mat ON mat.scene_id = 1 AND mat.tag = p.mat
  LEFT JOIN texture AS tex ON tex.scene_id = 1 AND tex.tag = p.tex;

-- parts of green_mushroom_figurine (positions are relative to the object's base)
WITH p (name, sort_order, mesh, sx, sy, sz, rx, ry, rz, px, py, pz, tex, u, v, r, g, b, a, mat) AS (VALUES
        ('stem', 0, 'Cylinder',
            0.09, 0.4, 0.09, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            'metal_dark', 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'metal'),
        ('cap', 1, 'HalfSphere',
            0.22, 0.15, 0.22, 0.0, 0.0, 0.0, 0.0, 0.4, 0.0,
            'green_patina', 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'patina')
)
INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v,
                  color_r, color_g, color_b, color_a, material_id)
SELECT 1, parent.node_id, p.name, p.sort_order, mesh.mesh_type_id,
       p.sx, p.sy, p.sz, p.rx, p.ry, p.rz, p.px, p.py, p.pz,
       tex.texture_id, p.u, p.v, p.r, p.g, p.b, p.a, mat.material_id
  FROM p
  JOIN node AS parent ON parent.scene_id = 1 AND parent.parent_id IS NULL AND parent.name = 'green_mushroom_figurine'
  JOIN mesh_type AS mesh ON mesh.name = p.mesh
  JOIN material AS mat ON mat.scene_id = 1 AND mat.tag = p.mat
  LEFT JOIN texture AS tex ON tex.scene_id = 1 AND tex.tag = p.tex;

-- parts of dice_tower (positions are relative to the object's base)
WITH p (name, sort_order, mesh, sx, sy, sz, rx, ry, rz, px, py, pz, tex, u, v, r, g, b, a, mat) AS (VALUES
        ('footing', 0, 'Box',
            1.1, 0.25, 1.1, 0.0, 20.0, 0.0, 0.0, 0.0, 0.0,
            NULL, 1.0, 1.0, 0.22, 0.2, 0.19, 1.0, 'stone'),
        ('grass_base', 1, 'Cylinder',
            1.25, 0.35, 1.25, 0.0, 0.0, 0.0, 0.0, 0.1, 0.0,
            NULL, 1.0, 1.0, 0.24, 0.42, 0.18, 1.0, 'moss'),
        ('trunk', 2, 'Cylinder',
            0.55, 2.6, 0.55, 0.0, 0.0, 0.0, 0.0, 0.45, 0.0,
            'green_verdigris', 1.0, 2.0, 1.0, 1.0, 1.0, 1.0, 'patina'),
        ('lattice_ring', 3, 'Torus',
            0.85, 0.85, 0.85, 0.0, 0.0, 0.0, 0.0, 2.05, 0.0,
            'green_verdigris', 2.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'patina'),
        ('cap', 4, 'Cone',
            2.0, 2.2, 2.0, 0.0, 0.0, 0.0, 0.0, 3.05, 0.0,
            'green_verdigris', 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 'patina')
)
INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v,
                  color_r, color_g, color_b, color_a, material_id)
SELECT 1, parent.node_id, p.name, p.sort_order, mesh.mesh_type_id,
       p.sx, p.sy, p.sz, p.rx, p.ry, p.rz, p.px, p.py, p.pz,
       tex.texture_id, p.u, p.v, p.r, p.g, p.b, p.a, mat.material_id
  FROM p
  JOIN node AS parent ON parent.scene_id = 1 AND parent.parent_id IS NULL AND parent.name = 'dice_tower'
  JOIN mesh_type AS mesh ON mesh.name = p.mesh
  JOIN material AS mat ON mat.scene_id = 1 AND mat.tag = p.mat
  LEFT JOIN texture AS tex ON tex.scene_id = 1 AND tex.tag = p.tex;

-- parts of driftwood_mushroom_cluster (positions are relative to the object's base)
WITH p (name, sort_order, mesh, sx, sy, sz, rx, ry, rz, px, py, pz, tex, u, v, r, g, b, a, mat) AS (VALUES
        ('log', 0, 'Prism',
            0.5, 1.8, 0.5, 0.0, 15.0, 80.0, 0.0, 0.28, 0.0,
            'driftwood', 1.0, 2.5, 1.0, 1.0, 1.0, 1.0, 'driftwood'),
        ('pebble', 1, 'Pyramid4',
            0.3, 0.22, 0.3, 0.0, 15.0, 0.0, -0.55, 0.0, 0.35,
            NULL, 1.0, 1.0, 0.3, 0.29, 0.27, 1.0, 'stone'),
        ('mushroom_0_stem', 2, 'TaperedCylinder',
            0.08, 0.65, 0.08, 180.0, 0.0, 0.0, -0.35, 0.65, 0.15,
            NULL, 1.0, 1.0, 0.88, 0.82, 0.68, 1.0, 'resin'),
        ('mushroom_0_cap', 3, 'Cone',
            0.42, 0.336, 0.42, 0.0, 0.0, 0.0, -0.35, 0.65, 0.15,
            NULL, 1.0, 1.0, 0.93, 0.89, 0.78, 1.0, 'resin'),
        ('mushroom_1_stem', 4, 'TaperedCylinder',
            0.08, 0.5, 0.08, 180.0, 0.0, 0.0, 0.05, 0.5, -0.25,
            NULL, 1.0, 1.0, 0.88, 0.82, 0.68, 1.0, 'resin'),
        ('mushroom_1_cap', 5, 'Cone',
            0.36, 0.28800002, 0.36, 0.0, 0.0, 0.0, 0.05, 0.5, -0.25,
            NULL, 1.0, 1.0, 0.93, 0.89, 0.78, 1.0, 'resin'),
        ('mushroom_2_stem', 6, 'TaperedCylinder',
            0.08, 0.32, 0.08, 180.0, 0.0, 0.0, 0.35, 0.32, 0.05,
            NULL, 1.0, 1.0, 0.88, 0.82, 0.68, 1.0, 'resin'),
        ('mushroom_2_cap', 7, 'Cone',
            0.26, 0.20799999, 0.26, 0.0, 0.0, 0.0, 0.35, 0.32, 0.05,
            NULL, 1.0, 1.0, 0.93, 0.89, 0.78, 1.0, 'resin')
)
INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id,
                  scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z,
                  position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v,
                  color_r, color_g, color_b, color_a, material_id)
SELECT 1, parent.node_id, p.name, p.sort_order, mesh.mesh_type_id,
       p.sx, p.sy, p.sz, p.rx, p.ry, p.rz, p.px, p.py, p.pz,
       tex.texture_id, p.u, p.v, p.r, p.g, p.b, p.a, mat.material_id
  FROM p
  JOIN node AS parent ON parent.scene_id = 1 AND parent.parent_id IS NULL AND parent.name = 'driftwood_mushroom_cluster'
  JOIN mesh_type AS mesh ON mesh.name = p.mesh
  JOIN material AS mat ON mat.scene_id = 1 AND mat.tag = p.mat
  LEFT JOIN texture AS tex ON tex.scene_id = 1 AND tex.tag = p.tex;

