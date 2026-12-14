///////////////////////////////////////////////////////////////////////////////
// SqliteHandle.cpp
//
// What this file does:
// A small, safe C++ wrapper around the SQLite C library. SQLite's C functions
// hand out raw handles that must be closed by hand, and forgetting to close
// one leaks memory or leaves the file locked. These three classes close their
// handles automatically in their destructors (the RAII pattern):
//   SqliteConnection   one open database file
//   SqliteStatement    one prepared SQL statement
//   SqliteTransaction  rolls back automatically unless Commit() is called
//
// The wrapper also turns on SQLite's security settings every time a file is
// opened, and only lets the program run prepared statements with bound values,
// so no value is ever pasted into SQL text.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "SqliteHandle.h"

#include <sqlite3.h>

#include <fstream>
#include <sstream>
#include <utility>

namespace
{
	// generous limits for a scene file, far smaller than SQLite's defaults
	constexpr int kMaxTextBytes = 1 << 20;        // 1 MB for any one value
	constexpr int kMaxSqlBytes = 1 << 20;         // 1 MB for one statement

	// Builds an error message from SQLite's own description of the last error.
	std::string ErrorFor(sqlite3* db, const std::string& what)
	{
		return what + ": " + (db != nullptr ? sqlite3_errmsg(db) : "out of memory");
	}
}

// ============================ SqliteConnection ============================

// Closing in the destructor means a connection can never be left open,
// even when a function returns early because of an error.
SqliteConnection::~SqliteConnection()
{
	Close();
}

// Moving a connection hands over the handle and leaves the old object empty,
// so the same handle is never closed twice. Copying is not allowed.
SqliteConnection::SqliteConnection(SqliteConnection&& other) noexcept
	: m_db(std::exchange(other.m_db, nullptr))
{
}

SqliteConnection& SqliteConnection::operator=(SqliteConnection&& other) noexcept
{
	if (this != &other)
	{
		Close();
		m_db = std::exchange(other.m_db, nullptr);
	}
	return *this;
}

void SqliteConnection::Close()
{
	if (m_db != nullptr)
	{
		// close_v2 is safe even if a statement was somehow left open
		sqlite3_close_v2(m_db);
		m_db = nullptr;
	}
}

// Opens a database file in the given mode and applies the security settings
// below. ReadOnly is used by the renderer, so the program cannot change its
// own scene file (the principle of least privilege). Only scene_db_tool and
// the telemetry recorder open files for writing.
bool SqliteConnection::Open(const std::string& path, Mode mode, std::string& outError)
{
	Close();

	if (path.empty())
	{
		outError = "no database path was given";
		return false;
	}

	int flags = 0;
	switch (mode)
	{
	case Mode::ReadOnly:        flags = SQLITE_OPEN_READONLY; break;
	case Mode::ReadWrite:       flags = SQLITE_OPEN_READWRITE; break;
	case Mode::ReadWriteCreate: flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE; break;
	}
	// No URI parsing, so a path such as "file:x?mode=rwc" cannot change
	// the open mode. Refuse symbolic links where SQLite supports it, so
	// the scene file cannot be swapped for a link to another file.
	flags |= SQLITE_OPEN_FULLMUTEX;
#ifdef SQLITE_OPEN_NOFOLLOW
	flags |= SQLITE_OPEN_NOFOLLOW;
#endif

	sqlite3* db = nullptr;
	const int rc = sqlite3_open_v2(path.c_str(), &db, flags, nullptr);
	if (rc != SQLITE_OK)
	{
		outError = ErrorFor(db, "could not open database '" + path + "'");
		sqlite3_close_v2(db);
		return false;
	}
	m_db = db;

	sqlite3_extended_result_codes(m_db, 1);

	// size limits: a hostile file cannot make the program read a
	// gigabyte string or run a gigabyte statement
	sqlite3_limit(m_db, SQLITE_LIMIT_LENGTH, kMaxTextBytes);
	sqlite3_limit(m_db, SQLITE_LIMIT_SQL_LENGTH, kMaxSqlBytes);

	// security settings
	sqlite3_db_config(m_db, SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION, 0, nullptr);
#ifdef SQLITE_DBCONFIG_DEFENSIVE
	sqlite3_db_config(m_db, SQLITE_DBCONFIG_DEFENSIVE, 1, nullptr);
#endif
#ifdef SQLITE_DBCONFIG_TRUSTED_SCHEMA
	// do not run SQL functions found in a file's triggers or views
	sqlite3_db_config(m_db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, nullptr);
#endif
#ifdef SQLITE_DBCONFIG_ENABLE_TRIGGER
	if (mode == Mode::ReadOnly)
	{
		// the reader never needs triggers, so a planted one cannot run
		sqlite3_db_config(m_db, SQLITE_DBCONFIG_ENABLE_TRIGGER, 0, nullptr);
	}
#endif

	std::string error;
	if (!Exec("PRAGMA foreign_keys = ON", error))
	{
		outError = error;
		Close();
		return false;
	}
	if (mode == Mode::ReadOnly && !Exec("PRAGMA query_only = ON", error))
	{
		outError = error;
		Close();
		return false;
	}

	outError.clear();
	return true;
}

// Compiles one SQL statement so values can be bound to its ?1, ?2, ...
// placeholders. Binding values instead of building SQL strings is what
// prevents SQL injection.
bool SqliteConnection::Prepare(const std::string& sql, SqliteStatement& outStatement, std::string& outError) const
{
	outStatement = SqliteStatement();
	if (m_db == nullptr)
	{
		outError = "database is not open";
		return false;
	}

	sqlite3_stmt* stmt = nullptr;
	const char* tail = nullptr;
	const int rc = sqlite3_prepare_v2(m_db, sql.c_str(), static_cast<int>(sql.size() + 1), &stmt, &tail);
	if (rc != SQLITE_OK || stmt == nullptr)
	{
		outError = ErrorFor(m_db, "could not prepare statement");
		sqlite3_finalize(stmt);
		return false;
	}
	// only one statement is allowed, so nothing can be appended after it
	for (; tail != nullptr && *tail != '\0'; ++tail)
	{
		if (*tail != ' ' && *tail != '\n' && *tail != '\r' && *tail != '\t' && *tail != ';')
		{
			sqlite3_finalize(stmt);
			outError = "only one SQL statement may be prepared at a time";
			return false;
		}
	}

	outStatement.m_stmt = stmt;
	return true;
}

// Runs a fixed SQL command with no values, such as "PRAGMA foreign_keys = ON".
// The parameter is a const char* on purpose, so it is meant for text written
// in the code, not text built from outside input.
bool SqliteConnection::Exec(const char* constantSql, std::string& outError) const
{
	SqliteStatement statement;
	if (!Prepare(constantSql, statement, outError))
	{
		return false;
	}
	SqliteStatement::StepResult result;
	do
	{
		result = statement.Step();
	} while (result == SqliteStatement::StepResult::Row);

	if (result == SqliteStatement::StepResult::Error)
	{
		outError = ErrorFor(m_db, std::string("could not run '") + constantSql + "'");
		return false;
	}
	return true;
}

// Runs a whole .sql script with several statements. Only used to build a new
// database from the schema and seed scripts, which are files in this project.
bool SqliteConnection::ExecScript(const std::string& script, std::string& outError) const
{
	if (m_db == nullptr)
	{
		outError = "database is not open";
		return false;
	}
	char* message = nullptr;
	const int rc = sqlite3_exec(m_db, script.c_str(), nullptr, nullptr, &message);
	if (rc != SQLITE_OK)
	{
		outError = std::string("script failed: ") + (message != nullptr ? message : sqlite3_errstr(rc));
		sqlite3_free(message);
		return false;
	}
	return true;
}

// SQLite's message for the most recent error on this connection.
std::string SqliteConnection::LastError() const
{
	return m_db != nullptr ? sqlite3_errmsg(m_db) : "database is not open";
}

// ============================= SqliteStatement =============================

// Finalizing frees the compiled statement. sqlite3_finalize is safe to
// call on a null handle, so no check is needed.
SqliteStatement::~SqliteStatement()
{
	sqlite3_finalize(m_stmt);
}

SqliteStatement::SqliteStatement(SqliteStatement&& other) noexcept
	: m_stmt(std::exchange(other.m_stmt, nullptr))
{
}

SqliteStatement& SqliteStatement::operator=(SqliteStatement&& other) noexcept
{
	if (this != &other)
	{
		sqlite3_finalize(m_stmt);
		m_stmt = std::exchange(other.m_stmt, nullptr);
	}
	return *this;
}

// The Bind functions set the value for one ? placeholder. Placeholders are
// numbered from 1. Each returns false if the statement is empty or the index
// is wrong.
bool SqliteStatement::BindInt(int index, std::int64_t value)
{
	return m_stmt != nullptr && sqlite3_bind_int64(m_stmt, index, value) == SQLITE_OK;
}

bool SqliteStatement::BindDouble(int index, double value)
{
	return m_stmt != nullptr && sqlite3_bind_double(m_stmt, index, value) == SQLITE_OK;
}

bool SqliteStatement::BindText(int index, const std::string& value)
{
	// SQLITE_TRANSIENT makes SQLite copy the text, so the string can go
	// out of scope before the statement runs
	return m_stmt != nullptr &&
		sqlite3_bind_text(m_stmt, index, value.data(), static_cast<int>(value.size()), SQLITE_TRANSIENT) == SQLITE_OK;
}

bool SqliteStatement::BindNull(int index)
{
	return m_stmt != nullptr && sqlite3_bind_null(m_stmt, index) == SQLITE_OK;
}

// Runs the statement one step. Row means a result row is ready to read,
// Done means there are no more rows (or an INSERT finished), and Error means
// something went wrong.
SqliteStatement::StepResult SqliteStatement::Step()
{
	if (m_stmt == nullptr)
	{
		return StepResult::Error;
	}
	const int rc = sqlite3_step(m_stmt);
	if (rc == SQLITE_ROW)
	{
		return StepResult::Row;
	}
	return rc == SQLITE_DONE ? StepResult::Done : StepResult::Error;
}

// Makes the statement ready to run again with new values. Used to insert
// many rows with one prepared statement, which is much faster than preparing
// a new statement each time.
void SqliteStatement::Reset()
{
	if (m_stmt != nullptr)
	{
		sqlite3_reset(m_stmt);
		sqlite3_clear_bindings(m_stmt);
	}
}

int SqliteStatement::ColumnCount() const
{
	return m_stmt != nullptr ? sqlite3_column_count(m_stmt) : 0;
}

bool SqliteStatement::ColumnIsNull(int column) const
{
	return m_stmt == nullptr || sqlite3_column_type(m_stmt, column) == SQLITE_NULL;
}

// The Get functions read one column of the current row. Each checks the
// column's real type first and returns false if it does not match, so a text
// value can never be silently read as a number.
bool SqliteStatement::GetInt(int column, std::int64_t& outValue) const
{
	if (m_stmt == nullptr || sqlite3_column_type(m_stmt, column) != SQLITE_INTEGER)
	{
		return false;
	}
	outValue = sqlite3_column_int64(m_stmt, column);
	return true;
}

bool SqliteStatement::GetDouble(int column, double& outValue) const
{
	if (m_stmt == nullptr)
	{
		return false;
	}
	// REAL columns can hold whole numbers stored as integers
	const int type = sqlite3_column_type(m_stmt, column);
	if (type != SQLITE_FLOAT && type != SQLITE_INTEGER)
	{
		return false;
	}
	outValue = sqlite3_column_double(m_stmt, column);
	return true;
}

bool SqliteStatement::GetText(int column, std::string& outValue, std::size_t maxLength) const
{
	if (m_stmt == nullptr || sqlite3_column_type(m_stmt, column) != SQLITE_TEXT)
	{
		return false;
	}
	const unsigned char* text = sqlite3_column_text(m_stmt, column);
	const int bytes = sqlite3_column_bytes(m_stmt, column);
	if (text == nullptr || bytes < 0 || static_cast<std::size_t>(bytes) > maxLength)
	{
		return false;
	}
	// the length comes from column_bytes, so an embedded zero byte
	// cannot cut the string short and hide the rest
	outValue.assign(reinterpret_cast<const char*>(text), static_cast<std::size_t>(bytes));
	return outValue.find('\0') == std::string::npos;
}

// ============================ SqliteTransaction ============================

// Starts a transaction. BEGIN IMMEDIATE takes the write lock right away, so
// no other program can change the file halfway through.
SqliteTransaction::SqliteTransaction(const SqliteConnection& connection)
	: m_connection(connection)
{
	std::string error;
	m_begun = m_connection.Exec("BEGIN IMMEDIATE", error);
}

// If Commit() was never reached (for example because of an early return
// after an error), every change made in this transaction is undone.
SqliteTransaction::~SqliteTransaction()
{
	if (m_begun && !m_done)
	{
		std::string ignored;
		m_connection.Exec("ROLLBACK", ignored);
	}
}

bool SqliteTransaction::Commit(std::string& outError)
{
	if (!m_begun || m_done)
	{
		outError = "no transaction is open";
		return false;
	}
	if (!m_connection.Exec("COMMIT", outError))
	{
		return false;   // the destructor rolls back
	}
	m_done = true;
	return true;
}

// ================================= helpers =================================

// Reads a whole text file (such as schema.sql) into a string, refusing files
// larger than maxBytes.
bool ReadTextFile(const std::string& path, std::string& outText, std::size_t maxBytes, std::string& outError)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		outError = "could not open '" + path + "'";
		return false;
	}
	file.seekg(0, std::ios::end);
	const std::streamoff size = file.tellg();
	if (size < 0 || static_cast<std::size_t>(size) > maxBytes)
	{
		outError = "'" + path + "' is missing or larger than " + std::to_string(maxBytes) + " bytes";
		return false;
	}
	file.seekg(0, std::ios::beg);
	std::ostringstream contents;
	contents << file.rdbuf();
	outText = contents.str();
	return true;
}
