// Some stock maps write a model's path with a backslash
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

static const char *Fixed(const char *key, const char *value) {
	static char out[64];

	Q_strncpyz(out, value, sizeof(out));
	BG_FixSpawnValue(key, out);
	return out;
}

int main(void) {
	CHECK(!strcmp(Fixed("model", "xmodel\\mg42_bipod"), "xmodel/mg42_bipod"));
	CHECK(!strcmp(Fixed("Model", "xmodel\\nail\\crate"), "xmodel/nail/crate"));
	CHECK(!strcmp(Fixed("model", "xmodel/mg42_bipod"), "xmodel/mg42_bipod"));
	// a message keeps its \n
	CHECK(!strcmp(Fixed("message", "one\\ntwo"), "one\\ntwo"));
	return TEST_RESULT();
}
