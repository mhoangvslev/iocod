// Retail installs name their folders "Main" and "uo"; Linux tells "Main" from "main"
#include "q_shared.h"
#include "fs_gamedir.h"
#include "test.h"

static const char *Match(const char *a, const char *b, const char *dir) {
	char *entries[] = { ".", "..", (char *)a, (char *)b };
	return FS_MatchGameDir(entries, 4, dir);
}

int main(void) {
	// the only spelling there is, is used
	CHECK(!strcmp(Match("Main", "Docs", "main"), "Main"));
	CHECK(!strcmp(Match("main", "UO", "uo"), "UO"));
	// the exact name wins over another spelling, in either order
	CHECK(!strcmp(Match("Main", "main", "main"), "main"));
	CHECK(!strcmp(Match("main", "Main", "main"), "main"));
	// no such folder: the name asked for
	CHECK(!strcmp(Match("Docs", "Miles", "main"), "main"));
	CHECK(!strcmp(FS_MatchGameDir(NULL, 0, "main"), "main"));
	return TEST_RESULT();
}
