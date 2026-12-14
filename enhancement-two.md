---
layout: default
title: "Enhancement Two: Algorithms and Data Structures"
subtitle: "A scene graph, frustum culling, and a sorted render queue, measured with a benchmark"
permalink: /enhancement-two/
prev:
  title: "Enhancement One"
  url: /enhancement-one/
next:
  title: "Enhancement Three"
  url: /enhancement-three/
---

<div class="buttons">
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/enhanced">Browse the enhanced code</a>
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/original">Browse the original code</a>
<a class="btn secondary" href="{{ '/documents/Hem_CS499_Milestone3_Narrative.docx' | relative_url }}">Narrative (Word)</a>
<a class="btn secondary" href="{{ '/downloads/Hem_CS499_Milestone3_Code.zip' | relative_url }}">Code at this milestone (zip)</a>
</div>

## At a glance

| Piece | Data structure or algorithm | Cost |
|---|---|---|
| `SceneGraph` | Tree stored in one vector, nodes linked by index, dirty flags | O(n) checks, matrix work only for changed nodes |
| `Frustum` | Six planes from the camera matrix, sphere test then box test | O(n) per frame |
| `RenderQueue` | 64-bit sort keys grouping material, texture, and mesh | O(n log n) per frame |
| `UniformStateCache` | Skips shader writes that would not change anything | O(1) per part |

**Benchmark at about 99,000 parts:** CPU time per frame fell from 20.2 ms to 1.7 ms, and shader writes fell from 631,078 to 1,937. The test count grew to 73.

**Key files:** <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/SceneGraph.cpp">SceneGraph.cpp</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/Frustum.cpp">Frustum.cpp</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/RenderQueue.h">RenderQueue.h</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/benchmark/SceneBenchmark.cpp">SceneBenchmark.cpp</a>

## Narrative

### Artifact Description

The artifact for this enhancement is the same one I used in Milestone Two, my final project from CS 330 Computational Graphics and Visualization, which I completed in 2026. It is a C++ program that uses OpenGL to recreate a photo of mushroom desk decorations sitting on a tatami mat. The scene has five objects placed on the points of a pentagram: a red spotted mushroom night light, a mushroom lamp, a small green mushroom figurine, a dice tower, and a driftwood mushroom cluster. Together with the floor, they are built from 26 basic shapes such as cylinders, spheres, and cones. The user can fly around the scene with the keyboard and mouse and switch between perspective and orthographic views. For this enhancement, I started from the code I finished in Milestone Two, where I split the original 957-line SceneManager class into smaller classes and moved the scene into data.

### Justification for Inclusion

I chose this artifact for the algorithms and data structures category because a graphics program repeats the same work many times every second, so the choice of data structure has a real cost. After Milestone Two, the program still drew the scene in the simplest way possible. On every frame, it rebuilt the model matrix for all 26 parts, looked up each part's texture and material by name, sent every shader value for every part, and drew everything, even parts behind the camera. That is fine for 26 parts, but it does not scale, and it gave me a clear problem to solve with algorithmic thinking.

I added three main pieces. The first is a scene graph, which is a tree where each object is a parent node and its parts are its children. Each node's position is relative to its parent, so moving the lamp moves its base, stem, and cap together. I stored the tree in a single vector and linked the nodes by index instead of by pointer. Because a parent must exist before a child can be added, every parent always comes before its children in the vector. This lets one simple loop update the whole tree without recursion, and it makes a cycle in the tree impossible. Each node also has a dirty flag, so a matrix is only rebuilt when that node or one of its parents changes. A still scene now rebuilds zero matrices per frame instead of 26.

The second piece is frustum culling. I pull the six planes of the camera's view out of the camera matrix and test each part's bounds against them, so parts the camera cannot see are skipped. The test has two stages. A bounding sphere is checked first because it is cheap, and a tighter box is checked only when the sphere crosses one of the planes. The third piece is a sorted render queue. Each visible part gets a 64-bit sort key that groups parts with the same material and texture, and a small cache skips shader writes that would not change anything. I also turned texture and material names into small integer ids when the scene loads, so a frame no longer looks up any names.

The components that best show my skills are the scene graph, because it shows how choosing the right data structure can make an algorithm both simpler and safer, and the benchmark program I wrote to test the design at a larger scale. The benchmark copies the mushroom objects into a grid of about 99,000 parts. When I ran it on my own computer, the Milestone Two approach took about 20.2 milliseconds of processor time per frame at that size, while the new design took about 1.7 milliseconds and sent 1,937 shader writes instead of 631,078. I also added 39 new unit tests, for a total of 73, and all of them pass. One of them confirms that every part gets exactly the same matrix it had in Milestone Two, so the scene still looks the same.

### Course Outcomes

In Module One, I planned for this enhancement to mainly support Outcome 3, and I believe I met it. Outcome 3 is about designing and evaluating computing solutions with algorithmic principles while managing the trade-offs involved. I worked out the cost of each step. Updating the tree and culling are both O(n), sorting is O(n log n), and name lookups are O(1) on average. I also measured the trade-offs instead of only describing them. The benchmark showed that when every part is already on screen, culling is extra work and runs slower than leaving it off, and that sorting becomes the largest cost in a very large scene when culling is off. A sphere is faster to test than a box but fits loosely around long, flat shapes, which is why I combined the two.

I also planned to make progress on Outcomes 4 and 5. For Outcome 4, I used well-founded techniques such as the Gribb and Hartmann method for finding the frustum planes, Arvo's method for moving bounding boxes, and packed integer sort keys, along with automated tests and a benchmark target in the CMake build. For Outcome 5, I treated the scene data as untrusted input, since it will come from a database in the next milestone. The scene graph refuses trees that are too deep or too large, refuses unknown ids, and never uses recursion, so bad data cannot crash it with a stack overflow. The render queue refuses values that would overflow their part of the sort key, and the frustum fails open, which means a broken camera value can slow the program down but can never make the scene disappear. I also fixed the GPU memory leak in the framework's ShapeMeshes class, which I had listed as a known problem in Milestone Two.

My outcome plan does not need major changes. Outcome 2 is supported by the updated README, which now has a table of each algorithm and its cost, along with the benchmark results. Outcome 1 is still planned for when the finished project is published on GitHub, where others can build it, run the tests, and review the code, and in my professional self-assessment.

### Reflection on the Enhancement Process

The most important thing I learned is to measure before trusting a rule. A common rule in graphics programming is to sort by the most expensive state change first, which is usually the mesh, so that is what I did at first. A test I wrote to prove that sorting helped failed instead. Sorting by mesh first needed 119 shader writes per frame, which was worse than the 95 needed with no sorting at all. When I looked into why, I found that the framework's ShapeMeshes class binds and unbinds its mesh on every draw anyway, so grouping by mesh saved nothing, while every material change costs three shader writes. I tried several key orders, and putting the material first brought the count down to 84. This showed me that a best practice depends on the system it runs in, and that a test can catch a weak design decision, not only a bug.

Another challenge was the floor. When I pointed the test camera away from every object, 25 of the 26 parts were culled, but the floor was still drawn. The floor is a long, flat plane, so its bounding sphere had a radius of about 28 units and reached behind the camera. Shrinking the sphere could have hidden something that should be visible, so instead I added the second box test for spheres that cross a plane. That kept most of the speed of the sphere test while making it accurate for shapes like the floor. I also found a small bug while checking the build. ShapeMeshes.cpp included its own header in lowercase letters, which only works on Windows, so the Linux build from Milestone Two could never have compiled it. It was an easy fix, but it reminded me that saying something is supported is not the same as testing it.

The hardest part overall was keeping the scene correct while changing how it is drawn. My tests cannot see what the graphics card shows, so I relied on tests that compare the new matrices to the Milestone Two matrices and that check that the shader ends up with the right values for every part, even when the cache skips writes. Working this way made me more comfortable thinking about how the cost of code grows with its input, and more careful about proving that a faster version still gives the same answer.
