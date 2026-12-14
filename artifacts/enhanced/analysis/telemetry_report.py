"""
telemetry_report.py

Summarizes a telemetry database recorded by MushroomScene or by
scene_benchmark --telemetry, using the named queries in
telemetry_queries.sql.

    python telemetry_report.py telemetry.db
    python telemetry_report.py benchmark_telemetry.db --out report

It prints each query's result as a table, saves each one as a CSV file,
and, if matplotlib is installed, draws a chart of CPU time per frame
against scene size with culling on and off.

The database is opened read-only (mode=ro), so the report can never
change the data it is reporting on.

Only the Python standard library is required. matplotlib is optional
(pip install matplotlib).

CS 499 Computer Science Capstone, Milestone Four
Author: Mardi Hem
"""

import argparse
import csv
import pathlib
import re
import sqlite3
import sys

QUERY_FILE = pathlib.Path(__file__).with_name("telemetry_queries.sql")


def load_queries(path):
    """Splits the SQL file into {name: sql} using its '-- name:' lines."""
    text = path.read_text(encoding="utf-8")
    queries = {}
    for block in re.split(r"^-- name:\s*", text, flags=re.MULTILINE)[1:]:
        name, _, sql = block.partition("\n")
        queries[name.strip()] = sql.strip()
    return queries


def open_read_only(path):
    """Opens the database without any way to write to it."""
    if not path.is_file():
        sys.exit(f"{path} does not exist")
    # mode=ro opens the file read-only, and the application id check
    # refuses any database that is not a telemetry file
    uri = path.resolve().as_uri() + "?mode=ro"
    connection = sqlite3.connect(uri, uri=True)
    app_id = connection.execute("PRAGMA application_id").fetchone()[0]
    if app_id != 0x4D534854:
        sys.exit(f"{path} is not a telemetry database")
    return connection


def run(connection, sql):
    """Runs one query and returns its column names and all of its rows."""
    cursor = connection.execute(sql)
    columns = [d[0] for d in cursor.description]
    return columns, cursor.fetchall()


def print_table(title, columns, rows):
    """Prints rows as a simple right-aligned text table."""
    print(f"\n{title}")
    if not rows:
        print("  (no rows)")
        return
    # each column is as wide as its longest value or its heading
    text_rows = [["" if v is None else str(v) for v in row] for row in rows]
    widths = [max(len(c), *(len(r[i]) for r in text_rows)) for i, c in enumerate(columns)]
    print("  " + "  ".join(c.rjust(w) for c, w in zip(columns, widths)))
    for r in text_rows:
        print("  " + "  ".join(v.rjust(w) for v, w in zip(r, widths)))


def save_csv(path, columns, rows):
    """Saves rows to a CSV file that Excel or Power BI can open."""
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(columns)
        writer.writerows(rows)


def draw_chart(columns, rows, path):
    """CPU ms per frame (median and 95th percentile) against scene size."""
    # matplotlib is optional, so it is only imported here, where it is used
    try:
        import matplotlib
        matplotlib.use("Agg")  # draw to a file, no window needed
        import matplotlib.pyplot as plt
    except ImportError:
        print("\nmatplotlib is not installed, so no chart was drawn.")
        return False

    # look up columns by name so the chart still works if the query's
    # column order changes
    index = {c: i for i, c in enumerate(columns)}
    fig, ax = plt.subplots(figsize=(7.5, 4.5), dpi=150)
    styles = {0: ("Culling off", "#B4572E"), 1: ("Culling on", "#2E6FB4")}
    for culling, (label, color) in styles.items():
        points = sorted((r[index["parts_total"]], r[index["p50_cpu_ms"]], r[index["p95_cpu_ms"]])
                        for r in rows if r[index["culling_on"]] == culling)
        if not points:
            continue
        parts = [p[0] for p in points]
        ax.plot(parts, [p[1] for p in points], marker="o", color=color, label=f"{label}, median")
        ax.plot(parts, [p[2] for p in points], linestyle="--", color=color, alpha=0.6,
                label=f"{label}, 95th percentile")

    # log scales, because the scene sizes and times both span
    # several powers of ten
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_xlabel("Parts in the scene")
    ax.set_ylabel("CPU time per frame (ms)")
    ax.set_title("Frustum culling and scene size (from telemetry)")
    ax.grid(True, which="major", alpha=0.3)
    ax.legend(frameon=False, fontsize=8)
    fig.tight_layout()
    fig.savefig(path)
    plt.close(fig)
    return True


def main():
    """Runs every named query, prints and saves each result, then draws the chart."""
    parser = argparse.ArgumentParser(description="Summarize a mushroom scene telemetry database.")
    parser.add_argument("database", type=pathlib.Path)
    parser.add_argument("--out", type=pathlib.Path, default=pathlib.Path("telemetry_report"),
                        help="folder for the CSV files and the chart")
    args = parser.parse_args()

    queries = load_queries(QUERY_FILE)
    connection = open_read_only(args.database)
    args.out.mkdir(parents=True, exist_ok=True)

    summary = None
    for name, sql in queries.items():
        columns, rows = run(connection, sql)
        print_table(name, columns, rows)
        save_csv(args.out / f"{name}.csv", columns, rows)
        if name == "summary":
            summary = (columns, rows)
    connection.close()

    if summary and summary[1]:
        chart = args.out / "culling_by_scene_size.png"
        if draw_chart(*summary, chart):
            print(f"\nChart saved to {chart}")
    print(f"CSV files saved to {args.out}")


if __name__ == "__main__":
    main()
