---
layout: default
title: "Enhancement One: Software Design and Engineering"
subtitle: "Splitting a 957-line class into a tested, data-driven design"
permalink: /enhancement-one/
prev:
  title: "Original Artifact"
  url: /original-artifact/
next:
  title: "Enhancement Two"
  url: /enhancement-two/
---

<div class="buttons">
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/enhanced">Browse the enhanced code</a>
<a class="btn" href="{{ site.repo_url }}/tree/HEAD/artifacts/original">Browse the original code</a>
<a class="btn secondary" href="{{ '/documents/Hem_CS499_Milestone2_Narrative.docx' | relative_url }}">Narrative (Word)</a>
<a class="btn secondary" href="{{ '/downloads/Hem_CS499_Milestone2_Code.zip' | relative_url }}">Code at this milestone (zip)</a>
</div>

## At a glance

| Before | After |
|---|---|
| One 957-line `SceneManager` did every job | Small classes with one job each, and `SceneManager` is 181 lines |
| Textures never freed, image memory leaked | `TextureManager` frees everything in its destructor (RAII) |
| Fixed 16-slot texture array could overflow | `TextureRegistry` uses a hash map and enforces the limit |
| Unfinished materials made the scene look flat | `MaterialLibrary` finishes the material system |
| Every value hard-coded in five Render functions | Scene supplied as data through `ISceneSource`, checked by `SceneValidator` |
| Visual Studio project only, no tests | CMake build for Windows and Linux, 34 unit tests |

**Key files:** <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/TextureManager.cpp">TextureManager.cpp</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/ISceneSource.h">ISceneSource.h</a> <a class="btn secondary" href="{{ site.repo_url }}/blob/HEAD/artifacts/enhanced/src/SceneValidator.cpp">SceneValidator.cpp</a> <a class="btn secondary" href="{{ site.repo_url }}/tree/HEAD/artifacts/enhanced/tests">Unit tests</a>

## Narrative

### Artifact Description

The artifact for this enhancement is my final project from CS 330 Computational Graphics and Visualization, which I completed in 2026. It is a C++ program that uses OpenGL, GLFW, GLEW, GLM, and stb_image to recreate a photo of mushroom desk decorations sitting on a tatami mat. The scene has five objects placed on the points of a pentagram: a red spotted mushroom night light, a white mushroom lamp on a wooden base, a small green mushroom figurine, a green dice tower, and a driftwood mushroom cluster. The user can fly around the scene with the keyboard and mouse and switch between perspective and orthographic views. SNHU provided the framework code, including ShaderManager, ShapeMeshes, the camera, and the core SceneManager methods. My own work was the scene itself, which included the five object functions, the lighting, the textures, and the layout.

### Justification for Inclusion

I selected this artifact because it is the largest and most complex program I wrote in the Computer Science program, and because it had real design problems that I could fix in a meaningful way. In my Milestone One code review, I found that the SceneManager class had grown to 957 lines and handled every job in the program. It loaded textures, stored materials, set up lights, built transforms, and contained five long functions that hard-coded every size, color, and position. The review also found two memory leaks, a buffer overflow risk in the fixed array of 16 texture slots, an unfinished material system, and a shutdown order that made OpenGL calls after the context was already destroyed. Because the program worked on screen, these problems were easy to miss, which made it a good test of my ability to look past "it runs" and judge the quality of the code.

For the enhancement, I split SceneManager into smaller classes that each have one job. A TextureManager now owns every OpenGL texture and frees it in its destructor, which is the RAII pattern. It fixes the leak where the cleanup method called glGenTextures instead of glDeleteTextures, and it frees image memory on every return path. A TextureRegistry stores texture tags in a hash map and refuses to go past the texture limit, which removes the overflow. File paths are checked so that only image files inside the textures folder can be opened, and a missing texture now shows a magenta checkerboard instead of failing silently. A MaterialLibrary finishes the material system. This was the most visible fix, because the shader's diffuse color had been left at zero, so only ambient light ever reached the objects and the whole scene looked flat.

I also moved the scene into data. Instead of five hard-coded functions, the scene is now described as objects made of parts, and the renderer draws every part with one loop. The data comes through an interface called ISceneSource. For now, a HardcodedSceneSource rebuilds the original scene exactly, and in the database enhancement a SQLite version will plug into the same interface without changing the renderer. A SceneValidator checks every value before it is used, such as making sure scales are above zero, colors are between zero and one, and every texture and material actually exists. I fixed the shutdown order in main so all resources are released before glfwTerminate, and every startup step is now checked. Finally, I replaced the Visual Studio project with a CMake build that works on Windows and Linux, and I added 34 unit tests. The components that best show my skills are the TextureManager, because it shows careful resource management, the ISceneSource interface, because it shows planning for future change, and the unit tests, because they prove the code works instead of just showing that it looks right.

### Course Outcomes

In Module One, I planned for this enhancement to mainly support three outcomes, and I believe I met all three. For Outcome 3, I evaluated design trade-offs and restructured the program using standard practices. One example is choosing a hash map for texture lookups instead of a linear search, and accepting a small amount of extra memory to get faster and simpler lookups. For Outcome 4, I used well-founded tools and techniques, including CMake, automated unit testing, interfaces, and RAII. For Outcome 5, I removed a buffer overflow and two memory leaks, added path checks for every file the program opens, and added a validator that treats scene data as untrusted input, which will matter once that data comes from a database file.

I also planned to support Outcome 2 through a class diagram and README, and Outcome 1 through code review and sharing the project. I completed the README with a class diagram, build steps, and a table that connects each new class to the problem it fixes, so Outcome 2 is on track. Outcome 1 is the one I need to update. It will be covered more fully when the finished project is published on GitHub with clear build instructions, so that my instructor and others can download it, run the tests, and review the code. I will also address it in my professional self-assessment.

### Reflection on the Enhancement Process

The biggest thing I learned is that a program can look correct and still be wrong underneath. The flat lighting is a good example. I had assumed the lighting values were simply not bright enough, but when I traced the math in the fragment shader, I found that the diffuse and specular terms were multiplied by a material color that was never set. A one-line test during the code review proved it, and finishing the material system fixed it for real. That taught me to follow the data from the C++ code into the shader instead of guessing.

The hardest challenge was splitting the class without changing what the scene looks like. Every object had to keep the exact same sizes, rotations, and positions after being turned into data. To make sure of this, I wrote tests that compare the new values to the original ones, including a test that rebuilds the original SetTransformations formula and checks that the new Transform class produces the same matrix. These tests caught something I did not expect. The positions of the white dots on the red mushroom had been typed in by hand, and when I calculated them from the cap's radius and angle, the test showed that the original numbers were rounded and slightly off. The difference was too small to see, but it showed me why calculating values is better than typing them in.

Another challenge was testing graphics code, since OpenGL needs a window and a graphics card. I solved this by keeping the logic separate from the OpenGL calls and by adding a small interface for writing shader values. In the real program, that interface sends values to OpenGL. In the tests, it records them so I can check exactly what would have been sent. I also ran into practical problems with the build. The GLEW and GLFW libraries that came with the course are 32-bit, so the CMake build has to target Win32, and I added a clear error message so nobody else gets stuck on it. Overall, this enhancement made me more confident in reading code critically, planning a design before writing it, and proving my work with tests.
