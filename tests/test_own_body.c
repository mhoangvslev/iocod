// Your own body is drawn and animated by cgame only when seen from outside.
// With ray tracing it is also listed in first person, unseen, for its shadow.
#include "../code/cgame/cg_ownbody.h"
#include "test.h"

int main(void) {
	CHECK(CG_BodyShown(3, 0, qfalse));
	CHECK(CG_BodyShown(3, 0, qtrue));
	CHECK(!CG_BodyShown(0, 0, qfalse));
	CHECK(CG_BodyShown(0, 0, qtrue));

	CHECK(CG_BodyShadowOnly(0, 0, qfalse, qtrue));
	CHECK(!CG_BodyShadowOnly(0, 0, qfalse, qfalse));
	CHECK(!CG_BodyShadowOnly(0, 0, qtrue, qtrue));		// seen: drawn as anyone's
	CHECK(!CG_BodyShadowOnly(3, 0, qfalse, qtrue));
	return TEST_RESULT();
}
