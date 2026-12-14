///////////////////////////////////////////////////////////////////////////////
// TestFramework.h
//
// A very small unit test framework so the tests build with no extra
// downloads. Each TEST registers itself, and TestMain.cpp runs them all.
// CHECK records a failure and keeps going so one run reports every
// problem.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace test
{
	struct TestCase
	{
		std::string name;
		std::function<void()> body;
	};

	inline std::vector<TestCase>& Registry()
	{
		static std::vector<TestCase> tests;
		return tests;
	}

	inline int& FailureCount()
	{
		static int failures = 0;
		return failures;
	}

	struct Registrar
	{
		Registrar(const std::string& name, std::function<void()> body)
		{
			Registry().push_back({ name, std::move(body) });
		}
	};

	inline void ReportFailure(const char* file, int line, const std::string& message)
	{
		++FailureCount();
		std::cerr << "    FAILED " << file << ":" << line << "  " << message << '\n';
	}
}

#define TEST_CONCAT_INNER(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT_INNER(a, b)

#define TEST(name)                                                             \
	static void name();                                                        \
	static test::Registrar TEST_CONCAT(registrar_, name)(#name, &name);        \
	static void name()

#define CHECK(condition)                                                       \
	do {                                                                       \
		if (!(condition))                                                      \
			test::ReportFailure(__FILE__, __LINE__, "CHECK(" #condition ")");  \
	} while (0)

#define CHECK_EQ(actual, expected)                                             \
	do {                                                                       \
		if (!((actual) == (expected)))                                         \
			test::ReportFailure(__FILE__, __LINE__,                            \
				"CHECK_EQ(" #actual ", " #expected ")");                       \
	} while (0)

#define CHECK_NEAR(actual, expected, tolerance)                                \
	do {                                                                       \
		if (std::fabs((actual) - (expected)) > (tolerance))                    \
			test::ReportFailure(__FILE__, __LINE__,                            \
				"CHECK_NEAR(" #actual ", " #expected ") got " +                \
				std::to_string(actual));                                       \
	} while (0)
