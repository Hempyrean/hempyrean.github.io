# SQLite goes here

The scene database code uses the SQLite C library. It is not included in this repository, so it has to be added once before building.

1. Go to https://www.sqlite.org/download.html.
2. Under **Source Code**, download the zip named `sqlite-amalgamation-XXXXXXX.zip` (version 3.37 or newer, since the schema uses STRICT tables).
3. From inside that zip, copy **`sqlite3.c`** and **`sqlite3.h`** into this folder, next to this README.
4. Run CMake again (`cmake -S . -B build -A Win32` on Windows).

CMake builds SQLite as a small static library with these safety options:

| Option | Why |
|---|---|
| `SQLITE_OMIT_LOAD_EXTENSION` | No way to load outside code into the database at run time. |
| `SQLITE_DQS=0` | A word in double quotes must be a column name. A typo can't silently become a text value. |
| `SQLITE_DEFAULT_FOREIGN_KEYS=1` | Foreign keys are checked on every connection, even if a program forgets to turn them on. |

On Linux, if these two files are not here, CMake uses the system library instead (`sudo apt install libsqlite3-dev`).

SQLite is in the public domain, so it can be included in a public GitHub repository with no license conditions.
