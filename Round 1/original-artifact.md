---
layout: default
title: "Original Artifact"
subtitle: "CS 330 Computational Graphics and Visualization final project, before enhancement"
permalink: /original-artifact/
prev:
  title: "Code Review"
  url: /code-review/
next:
  title: "Enhancement One"
  url: /enhancement-one/
---

<div class="buttons">
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/original">Browse the original code</a>
<a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/original/Projects/7-1_FinalProjectMilestones/Source/SceneManager.cpp">Open the original SceneManager.cpp</a>
</div>

My CS 330 final project is a C++ program that uses OpenGL, GLFW, GLEW, GLM, and stb_image to recreate a photo of mushroom desk decorations sitting on a tatami mat. Five objects stand on the points of a pentagram: a red spotted mushroom night light, a white mushroom lamp on a wooden base, a small green mushroom figurine, a green dice tower, and a driftwood mushroom cluster. Together with the floor, they are built from 26 basic shapes. The user can fly around the scene with the keyboard and mouse and switch between perspective and orthographic views.

SNHU provided the framework code, including `ShaderManager`, `ShapeMeshes`, the camera, and the core `SceneManager` methods. My own work was the scene itself, which included the five object functions, the lighting, the textures, and the layout.

## Why I chose it

It was the largest and most complex program I wrote in the program, and it looked finished on screen while hiding real problems underneath. That made it a good test of my ability to look past "it runs" and judge the quality of the code. Using one artifact for all three categories also let me show how each layer of improvement builds on the last.

## Where to find the files

| Folder | What it holds |
|---|---|
| [`Projects/7-1_FinalProjectMilestones/Source`]({{ site.repo_url }}/tree/HEAD/artifacts/original/Projects/7-1_FinalProjectMilestones/Source) | My `SceneManager`, `ViewManager`, and `MainCode` files |
| [`Projects/7-1_FinalProjectMilestones/shaders`]({{ site.repo_url }}/tree/HEAD/artifacts/original/Projects/7-1_FinalProjectMilestones/shaders) | Vertex and fragment shaders |
| [`3DShapes`]({{ site.repo_url }}/tree/HEAD/artifacts/original/3DShapes) and [`Utilities`]({{ site.repo_url }}/tree/HEAD/artifacts/original/Utilities) | SNHU framework code |

The original code has not been changed. Every enhancement was made in a separate copy so the two can be compared side by side.
