---
layout: default
title: "Code Review"
subtitle: "A walkthrough of the original code and my plan for all three enhancements"
permalink: /code-review/
prev:
  title: "Self-Assessment"
  url: /
next:
  title: "Original Artifact"
  url: /original-artifact/
---

<div class="video"><iframe src="{{ site.code_review_embed }}" title="CS 499 code review video" allowfullscreen></iframe></div>

<div class="buttons"><a class="btn" href="{{ site.code_review_url }}">Watch on YouTube</a></div>

Before making any changes, I recorded an informal code review of my CS 330 final project. The audience is a team of peers or a manager, so the video focuses on how the program works and why each enhancement is worth doing.

## What the review covers

### Existing functionality
A walkthrough of the original program: how the scene is set up, how the five mushroom objects are built from basic shapes, and how textures, lighting, and the camera work.

### Code analysis
The review looked at structure, logic, efficiency, security, testing, and documentation. Its main findings were:

| Area | Finding |
|---|---|
| Structure | One `SceneManager` class had grown to 957 lines and handled every job in the program. |
| Security | A fixed array of 16 texture slots could be written past its end. File paths were never checked. |
| Memory | Textures were never freed because cleanup called `glGenTextures` instead of `glDeleteTextures`. Image memory also leaked on one error path. |
| Logic | The material system was never finished, so diffuse light stayed at zero and the scene looked flat. Shutdown called OpenGL after its context was destroyed. |
| Efficiency | Every part was redrawn and every matrix rebuilt on every frame, with name lookups for each part. |
| Testing and documentation | No tests, no README, and a build that only worked in one Visual Studio setup. |

### Planned enhancements
The plan covered all three categories with one artifact, and connected each one to the five course outcomes.

| Category | Plan |
|---|---|
| Software design and engineering | Split `SceneManager` into focused classes, fix the leaks and the overflow, move the scene into data, add CMake and unit tests. |
| Algorithms and data structures | Add a scene graph, frustum culling, and a sorted render queue, then measure them with a benchmark. |
| Databases | Store the scene in a normalized SQLite schema, load it with a recursive query, and record performance data for analysis with SQL and Python. |
