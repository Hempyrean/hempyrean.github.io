///////////////////////////////////////////////////////////////////////////////
// SqliteHandle.h
//
// A small C++ wrapper around the SQLite C API. It does three jobs:
//
//   1) RAII. SqliteConnection closes its database and SqliteStatement
//      finalizes its statement in their destructors, so an early return
//      or an error can never leak a handle (the same idea TextureManager
//      uses for OpenGL textures in Milestone Two).
//   2) Prepared statements only. There is no function that runs a SQL
//      string built from data. Values are always sent with Bind(), so
//      text such as  x' OR '1'='1  is compared as plain text and can
//      never change the meaning of a query (SQL injection).
//   3) Strict reading. Column getters check the stored type, so a NULL or
//      a piece of text where a number belongs is reported as an error
//      instead of quietly turning into 0.
//
// ExecScript() runs a whole SQL file, which is only used by the build
// tool and the tests to create a database from schema.sql and a seed
// script. The program itself never calls it.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>
#include <string>

struct sqlite3;
struct sqlite3_stmt;

class SqliteStatement;

class SqliteConnection
{
public:
	enum class Mode
	{
		ReadOnly,         // the file must already exist and is never changed
		ReadWrite,        // the file must already exist
		ReadWriteCreate   // the file is created if it does not exist
	};

	SqliteConnection() = default;
	~SqliteConnection();

	SqliteConnection(const SqliteConnection&) = delete;
	SqliteConnection& operator=(const SqliteConnection&) = delete;
	SqliteConnection(SqliteConnection&& other) noexcept;
	SqliteConnection& operator=(SqliteConnection&& other) noexcept;

	// Opens a database file with the safest settings for the mode:
	// foreign keys on, extension loading off, defensive mode on, the
	// schema's triggers and views treated as untrusted, symbolic links
	// refused, and size limits on text and SQL. A read-only connection
	// is also put in query_only mode, so even a bug in this program
	// cannot write to the scene file.
	bool Open(const std::string& path, Mode mode, std::string& outError);
	void Close();

	bool IsOpen() const { return m_db != nullptr; }
	sqlite3* Raw() const { return m_db; }

	// Prepares one statement. Returns false and sets outError on failure.
	bool Prepare(const std::string& sql, SqliteStatement& outStatement, std::string& outError) const;

	// Runs a statement that returns no rows, such as "BEGIN" or a PRAGMA
	// with a constant value. It takes a fixed string, never data.
	bool Exec(const char* constantSql, std::string& outError) const;

	// Runs every statement in a SQL script (schema.sql or a seed file).
	bool ExecScript(const std::string& script, std::string& outError) const;

	// the most recent error message from SQLite
	std::string LastError() const;

private:
	sqlite3* m_db = nullptr;
};

class SqliteStatement
{
public:
	enum class StepResult
	{
		Row,
		Done,
		Error
	};

	SqliteStatement() = default;
	~SqliteStatement();

	SqliteStatement(const SqliteStatement&) = delete;
	SqliteStatement& operator=(const SqliteStatement&) = delete;
	SqliteStatement(SqliteStatement&& other) noexcept;
	SqliteStatement& operator=(SqliteStatement&& other) noexcept;

	bool IsPrepared() const { return m_stmt != nullptr; }

	// Parameters are numbered from 1, like ?1, ?2 in the SQL.
	bool BindInt(int index, std::int64_t value);
	bool BindDouble(int index, double value);
	bool BindText(int index, const std::string& value);
	bool BindNull(int index);

	StepResult Step();

	// Clears the bindings and rewinds, so the statement can be reused.
	// Reusing one prepared INSERT for many rows is much faster than
	// preparing it again for every row.
	void Reset();

	int ColumnCount() const;
	bool ColumnIsNull(int column) const;

	// Strict getters. Each returns false if the column holds the wrong
	// type (for example text where a number should be).
	bool GetInt(int column, std::int64_t& outValue) const;
	bool GetDouble(int column, double& outValue) const;
	bool GetText(int column, std::string& outValue, std::size_t maxLength) const;

private:
	friend class SqliteConnection;
	sqlite3_stmt* m_stmt = nullptr;
};

// Begins a transaction and rolls it back in the destructor unless
// Commit() was called. Writing many rows inside one transaction is also
// much faster, because SQLite only syncs the file to disk once.
class SqliteTransaction
{
public:
	explicit SqliteTransaction(const SqliteConnection& connection);
	~SqliteTransaction();

	SqliteTransaction(const SqliteTransaction&) = delete;
	SqliteTransaction& operator=(const SqliteTransaction&) = delete;

	bool Begun() const { return m_begun; }
	bool Commit(std::string& outError);

private:
	const SqliteConnection& m_connection;
	bool m_begun = false;
	bool m_done = false;
};

// Reads a whole text file, refusing anything larger than maxBytes.
bool ReadTextFile(const std::string& path, std::string& outText, std::size_t maxBytes, std::string& outError);
