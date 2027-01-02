// Your own body is drawn and animated by cgame only when seen from outside
#include "../code/cgame/cg_ownbody.h"
#include "test.h"

int main(void) {
	CHECK(CG_BodyShown(3, 0, qfalse));
	CHECK(CG_BodyShown(3, 0, qtrue));
	CHECK(!CG_BodyShown(0, 0, qfalse));
	CHECK(CG_BodyShown(0, 0, qtrue));
	return TEST_RESULT();
}
