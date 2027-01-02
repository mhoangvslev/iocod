// A failed CHECK prints where it happened and the test program exits non-zero
#include <stdio.h>
#include <string.h>

static int testFailures;

#define CHECK(cond) do { \
		if (!(cond)) { \
			printf("%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
			testFailures++; \
		} \
	} while (0)

#define TEST_RESULT() (testFailures ? 1 : 0)

// The one file the code under test can open. NULL contents: no file exists.
void Stub_SetFile(const char *path, const char *contents);

// further files, binary ones too; data must outlive the test
void Stub_AddData(const char *path, const void *data, int len);

void Stub_SetOtherFile(const char *path, const char *contents);
