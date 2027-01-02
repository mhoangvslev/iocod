// Stand-ins for the engine functions the code under test calls
#include <stdarg.h>
#include <stdlib.h>
#include <math.h>
#include "q_shared.h"
#include "qcommon.h"
#include "test.h"

static const char *filePath;
static const char *fileContents;
static const char *otherPath;
static const char *otherContents;
static const char *openContents;	/* of the file last opened */

cvar_t *cl_shownet;

void Stub_SetFile(const char *path, const char *contents) {
	filePath = path;
	fileContents = contents;
}

// a second file beside the one of Stub_SetFile; NULL contents take it away
void Stub_SetOtherFile(const char *path, const char *contents) {
	otherPath = path;
	otherContents = contents;
}

static const char *Stub_Contents(const char *qpath) {
	if (fileContents && !strcmp(qpath, filePath))
		return fileContents;
	if (otherContents && !strcmp(qpath, otherPath))
		return otherContents;
	return NULL;
}

void QDECL Com_Printf(const char *fmt, ...) {
	va_list args;

	va_start(args, fmt);
	vprintf(fmt, args);
	va_end(args);
}

void QDECL Com_Error(int code, const char *fmt, ...) {
	va_list args;

	va_start(args, fmt);
	vprintf(fmt, args);
	va_end(args);
	printf("\nCom_Error %d\n", code);
	exit(1);
}

void QDECL G_Printf(const char *fmt, ...) {
	va_list args;

	va_start(args, fmt);
	vprintf(fmt, args);
	va_end(args);
}

static struct {
	const char	*path;
	const char	*data;
	int			len;
} extras[4];
static int numExtras;

void Stub_AddData(const char *path, const void *data, int len) {
	extras[numExtras].path = path;
	extras[numExtras].data = data;
	extras[numExtras++].len = len;
}

int trap_FS_FOpenFile(const char *qpath, fileHandle_t *f, fsMode_t mode) {
	int i;

	(void)mode;
	for (i = 0; i < numExtras; i++) {
		if (!strcmp(qpath, extras[i].path)) {
			*f = 2 + i;
			return extras[i].len;
		}
	}
	openContents = Stub_Contents(qpath);
	if (!openContents) {
		*f = 0;
		return -1;
	}
	*f = 1;
	return (int)strlen(openContents);
}

void trap_FS_Read(void *buffer, int len, fileHandle_t f) {
	memcpy(buffer, f >= 2 ? extras[f - 2].data : openContents, len);
}

long FS_ReadFile(const char *qpath, void **buffer) {
	if (!Stub_Contents(qpath)) {
		return -1;
	}
	if (buffer) {
		*buffer = (void *)Stub_Contents(qpath);	// FS_FreeFile is the test's
	}
	return (long)strlen(Stub_Contents(qpath));
}

void trap_FS_FCloseFile(fileHandle_t f) {
	(void)f;
}

void trap_SnapVector(float *v) {
	v[0] = (float)rint(v[0]);
	v[1] = (float)rint(v[1]);
	v[2] = (float)rint(v[2]);
}

void trap_Cvar_VariableStringBuffer(const char *name, char *buffer, int size) {
	(void)name;
	if (size)
		buffer[0] = 0;
}
