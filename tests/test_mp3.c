// The MP3 codec, on frames made here: a frame header followed by zeros is silence
#include <stdlib.h>
#include "q_shared.h"
#include "qcommon.h"
#include "../code/client/snd_codec.h"
#include "test.h"

// MPEG 1 layer III, 128 kbit/s, 44.1 kHz, mono: 417 bytes and 1152 samples a frame
#define FRAME	417
#define FRAMES	10

// about 100 seconds
#define LONG_FRAMES	4000

static byte file[FRAME * LONG_FRAMES];
static int hunkLeft = 64 * 1024 * 1024;
static int fileSize, filePos;

long FS_FOpenFileRead(const char *filename, fileHandle_t *f, qboolean unique) {
	*f = !strcmp(filename, "a.mp3") ? 1 : 0;
	filePos = 0;
	return *f ? fileSize : -1;
}
int FS_Read(void *buffer, int len, fileHandle_t f) {
	if (len > fileSize - filePos)
		len = fileSize - filePos;
	memcpy(buffer, file + filePos, len);
	filePos += len;
	return len;
}
void FS_FCloseFile(fileHandle_t f) {}
void *Hunk_AllocateTempMemory(int size) { return malloc(size); }
int Hunk_MemoryRemaining(void) { return hunkLeft; }
snd_stream_t *S_CodecUtilOpen(const char *filename, snd_codec_t *codec) {
	snd_stream_t *s;
	fileHandle_t f;
	long length = FS_FOpenFileRead(filename, &f, qtrue);

	if (!f)
		return NULL;
	s = calloc(1, sizeof(*s));
	s->codec = codec;
	s->file = f;
	s->length = length;
	return s;
}
void S_CodecUtilClose(snd_stream_t **stream) {
	free(*stream);
	*stream = NULL;
}

static void LoadsAWholeFile(void) {
	snd_info_t info;
	short *samples = S_MP3_CodecLoad("a.mp3", &info);

	CHECK(samples != NULL);
	if (!samples)
		return;
	CHECK(info.rate == 44100);
	CHECK(info.channels == 1);
	CHECK(info.width == 2);
	// a decoder may hold back the delay of the first frame
	CHECK(info.samples > 1152 * (FRAMES - 2) && info.samples <= 1152 * FRAMES);
	CHECK(info.size == info.samples * 2);
	CHECK(samples[0] == 0 && samples[info.samples - 1] == 0);
}

static void StreamsInPieces(void) {
	byte buffer[1000];
	int n, total = 0;
	snd_stream_t *stream = S_MP3_CodecOpenStream("a.mp3");

	CHECK(stream != NULL);
	if (!stream)
		return;
	CHECK(stream->info.rate == 44100 && stream->info.channels == 1 && stream->info.width == 2);
	while ((n = S_MP3_CodecReadStream(stream, sizeof(buffer), buffer)) > 0)
		total += n;
	CHECK(total > 2 * 1152 * (FRAMES - 2));
	S_MP3_CodecCloseStream(stream);
}

static void Fill(int frames) {
	int i;

	memset(file, 0, sizeof(file));
	for (i = 0; i < frames; i++) {
		file[i * FRAME] = 0xff;
		file[i * FRAME + 1] = 0xfb;
		file[i * FRAME + 2] = 0x90;
		file[i * FRAME + 3] = 0xc4;
	}
	fileSize = frames * FRAME;
}

// music would not fit in the temporary memory, and running out of it is fatal
static void RefusesWhatDoesNotFit(void) {
	snd_info_t info;
	snd_stream_t *stream;

	Fill(LONG_FRAMES);
	CHECK(!S_MP3_CodecLoad("a.mp3", &info));
	// it still streams
	stream = S_MP3_CodecOpenStream("a.mp3");
	CHECK(stream != NULL);
	if (stream)
		S_MP3_CodecCloseStream(stream);

	// little memory left lowers the limit
	Fill(FRAMES);
	hunkLeft = 30000;
	CHECK(!S_MP3_CodecLoad("a.mp3", &info));
	hunkLeft = 64 * 1024 * 1024;
}

static void RejectsWhatIsNotThere(void) {
	snd_info_t info;

	CHECK(!S_MP3_CodecLoad("no.mp3", &info));
	CHECK(!S_MP3_CodecOpenStream("no.mp3"));
	fileSize = 100;	// less than one frame
	memset(file, 0, sizeof(file));
	CHECK(!S_MP3_CodecLoad("a.mp3", &info));
}

int main(void) {
	Fill(FRAMES);
	LoadsAWholeFile();
	StreamsInPieces();
	RefusesWhatDoesNotFit();
	RejectsWhatIsNotThere();
	return TEST_RESULT();
}
