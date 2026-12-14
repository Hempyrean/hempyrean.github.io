///////////////////////////////////////////////////////////////////////////////
// TestMain.cpp
//
// Runs every registered unit test and returns a non-zero exit code if any
// check failed, so CTest and build scripts can detect failures.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"

int main()
{
	int failedTests = 0;
	for (const test::TestCase& testCase : test::Registry())
	{
		const int before = test::FailureCount();
		testCase.body();
		const bool passed = test::FailureCount() == before;
		std::cout << (passed ? "[PASS] " : "[FAIL] ") << testCase.name << '\n';
		if (!passed)
		{
			++failedTests;
		}
	}

	std::cout << '\n' << (test::Registry().size() - failedTests) << " of "
		<< test::Registry().size() << " tests passed\n";
	return failedTests == 0 ? 0 : 1;
}
