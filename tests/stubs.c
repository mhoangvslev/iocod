// Stand-ins for the engine functions the code under test calls
#include <stdarg.h>
#include <stdlib.h>
#include <math.h>
#include "q_shared.h"
#include "qcommon.h"
#include "test.h"

static const char *filePath;
static const char *fileContents;

cvar_t *cl_shownet;

void Stub_SetFile(const char *path, const char *contents) {
	filePath = path;
	fileContents = contents;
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

int trap_FS_FOpenFile(const char *qpath, fileHandle_t *f, fsMode_t mode) {
	(void)mode;
	if (!fileContents || strcmp(qpath, filePath)) {
		*f = 0;
		return -1;
	}
	*f = 1;
	return (int)strlen(fileContents);
}

void trap_FS_Read(void *buffer, int len, fileHandle_t f) {
	(void)f;
	memcpy(buffer, fileContents, len);
}

long FS_ReadFile(const char *qpath, void **buffer) {
	(void)buffer;
	if (!fileContents || strcmp(qpath, filePath)) {
		return -1;
	}
	return (long)strlen(fileContents);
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
