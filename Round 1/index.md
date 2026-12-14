---
layout: default
title: "Professional Self-Assessment"
subtitle: "Mardi Hem, B.S. Computer Science (Data Analytics), Southern New Hampshire University"
next:
  title: "Code Review"
  url: /code-review/
---
<div class="callout">Welcome to my capstone ePortfolio. It shows one project, my CS 330 OpenGL mushroom desk scene, enhanced in three areas of computer science: software design and engineering, algorithms and data structures, and databases. My professional self-assessment comes first, followed by the code review, the original artifact, and each enhancement.</div>

<div class="cards">
  <a class="card" href="{{ '/code-review/' | relative_url }}"><strong>Code Review</strong><span>Video walkthrough of the original code and my enhancement plan</span></a>
  <a class="card" href="{{ '/original-artifact/' | relative_url }}"><strong>Original Artifact</strong><span>The CS 330 final project before any changes</span></a>
  <a class="card" href="{{ '/enhancement-one/' | relative_url }}"><strong>Enhancement One</strong><span>Software design and engineering</span></a>
  <a class="card" href="{{ '/enhancement-two/' | relative_url }}"><strong>Enhancement Two</strong><span>Algorithms and data structures</span></a>
  <a class="card" href="{{ '/enhancement-three/' | relative_url }}"><strong>Enhancement Three</strong><span>Databases</span></a>
  <a class="card" href="{{ '/documents/Hem_CS499_Professional_Self_Assessment.docx' | relative_url }}"><strong>Download</strong><span>Self-assessment as a Word document</span></a>
  <a class="card" href="{{ '/downloads/Hem_CS499_Final_Code.zip' | relative_url }}"><strong>Final Code</strong><span>Original and fully enhanced code in one zip</span></a>
</div>

## Professional Self-Assessment


### Introduction

I started the Computer Science program at Southern New Hampshire University while working full time as an Accounting Tech in a municipal tax office in Texas. My concentration is data analytics, and my goal after graduation is a data role in the energy sector. When I began, most of my technical work happened in Excel and Access, and I thought of programming as a way to automate spreadsheets. The program changed that. It taught me to think about how software is designed, how its cost grows with its input, how data should be stored and protected, and how to prove that code works instead of assuming it does. Building this ePortfolio was the first time I had to bring all of those skills together on one project and explain them to someone else, and it showed me which of them I am strongest in and where I want to keep growing.

For the capstone, I chose to enhance one artifact in all three categories: my CS 330 Computational Graphics and Visualization final project, a C++ and OpenGL program that recreates a photo of mushroom desk decorations on a tatami mat. I picked it because it was the largest program I had written and because it worked on screen while hiding real problems underneath. Taking one project through software design, algorithms, and databases let me show how each layer of work builds on the one before it, which is closer to how software grows in a real job than three unrelated exercises would be.

### Collaborating in a Team Environment

Collaboration in software depends on making work easy for someone else to pick up, review, and trust. My code review video was written for peers or a manager, so I focused on what the program did, where it was weak, and why each planned change was worth the time. In the enhancements, I wrote code with a future teammate in mind. I replaced a Visual Studio project that only worked on one machine with a CMake build that works on Windows and Linux, wrote a README that explains how to build and test the project, and added 98 unit tests that act as a shared agreement about how the code should behave. If another developer changes a class, the tests tell them right away whether they broke something. My instructor's feedback also pushed me to make my in-code comments easier for others to follow, so I went back through the enhanced code and added a short explanation at the top of each file and above each function that says what it does and why. Someone new to the project can now read a file from top to bottom and understand its job without asking me. In CS 320, I learned this habit by writing JUnit tests for contact, task, and appointment services, and the capstone showed me why it matters on a larger codebase. At work, I also collaborate across five office locations and help with hiring, which has taught me that clear documentation and shared standards save more time than any single clever solution.

### Communicating with Stakeholders

Much of my professional value comes from turning technical findings into something a decision maker can act on. At my job, I led a data-driven staffing justification that used call center volume data from five office locations to respond to a Budget Department decision. The final product was a Word document written for non-technical readers, so I had to choose which numbers mattered most and explain them in plain language. I used the same approach in this ePortfolio. Each enhancement narrative explains what changed, why it matters, and what I learned, without assuming the reader knows OpenGL. The README uses tables that link each new class or algorithm to the problem it solves, and the database enhancement includes an ER diagram that GitHub draws automatically. I adapted the level of detail to the audience, keeping the code review conversational and the README more technical for developers who want to build the project themselves.

### Data Structures and Algorithms

My algorithms enhancement showed me that the right data structure can make code both faster and safer. I added a scene graph stored in one vector with nodes linked by index, which made cycles impossible and removed the need for recursion. I added dirty flags so a still scene rebuilds zero matrices per frame instead of 26, frustum culling with a two-stage sphere and box test, and a render queue sorted by a packed 64-bit key. To prove the design worked at scale, I wrote a benchmark that copies the scene into a grid of about 99,000 parts. On my computer, the CPU time per frame dropped from about 20.2 milliseconds to about 1.7 milliseconds, and shader writes dropped from 631,078 to 1,937. The most valuable lesson was that measuring beats following a rule. The common advice to sort by mesh first made my program worse, and a failing test showed me why. That experience is what I want to bring to data work, where the right answer usually comes from testing assumptions against real numbers.

### Software Engineering and Databases

In the software design enhancement, I split a 957-line class that did every job in the program into small classes with one responsibility each. I used RAII to fix a texture memory leak, replaced a fixed array that could overflow with a hash map, finished a material system that had left the scene looking flat, and fixed a shutdown order that called OpenGL after its context was destroyed. I also moved the scene into data behind an interface called ISceneSource, planning ahead for the database work. That planning paid off in the database enhancement, where a SQLite source plugged into the same interface without any change to the renderer. I designed a normalized schema that stores the scene graph as a table that points to itself, loaded the whole tree with one recursive query, and added a telemetry database that records every frame. I then analyzed that data with SQL window functions and a Python report, which connects the project directly to my data analytics concentration. Earlier courses prepared me for this work. In CS 340, I built a CRUD module and a Dash dashboard on MongoDB, and in my data analytics courses I used MySQL, Python, and Jupyter to test hypotheses and present results. The capstone let me go further by designing a schema from scratch and writing SQL beyond simple queries.

### Security

CS 305 Software Security gave me my first real security mindset through a vulnerability assessment, dependency checks, and static testing for a fictional financial client. In the capstone, I applied that mindset to my own code. The code review found a buffer overflow risk and two memory leaks that had gone unnoticed because the program looked fine on screen. I fixed them, added path checks so the program only opens image files inside its own textures folder, and added a validator that treats all scene data as untrusted input. In the database enhancement, every value goes through prepared statements, and a unit test proves that classic SQL injection strings are stored as plain text. The renderer opens the scene file read-only, following the principle of least privilege, and the program checks the file id, schema version, integrity, and foreign keys before trusting it. I learned that security works best in layers, because each layer catches problems the others miss.

### How the Artifacts Fit Together

The three enhancements tell one story. The software design work made the program changeable by giving each class one job and moving the scene into data. The algorithms work made it efficient by choosing data structures that scale and measuring the results. The database work made it data-driven and measurable by storing the scene in a protected relational schema and recording performance data that can be queried and analyzed. Together, they show the full range of skills I developed in the program, from design and testing to algorithms, databases, security, and communication. This ePortfolio begins with this self-assessment, followed by my code review video, the original CS 330 code, and each enhancement with its narrative and enhanced code. I hope it shows that I can take an existing system, find what is wrong with it, improve it with care, and explain my decisions clearly, which is exactly what I want to do as a data professional.
