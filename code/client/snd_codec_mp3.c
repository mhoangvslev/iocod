/*
===========================================================================
snd_codec_mp3.c -- MP3 sounds, decoded by libmpg123 (LGPL 2.1)

The whole compressed file is handed to the decoder at once. Output is always
16 bit, at the file's rate and channel count.
===========================================================================
*/
#ifdef USE_CODEC_MP3

#include <stdlib.h>
#include <mpg123.h>
#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "snd_codec.h"

// A sound played as a whole is decoded into temporary memory, and running out of
// that is fatal: refuse what is longer than this, or than a third of what is left.
// 8 MB is 47 seconds of 44.1 kHz stereo.
#define MP3_MAX_LOAD	( 8 * 1024 * 1024 )

snd_codec_t mp3_codec = { "mp3", S_MP3_CodecLoad, S_MP3_CodecOpenStream,
	S_MP3_CodecReadStream, S_MP3_CodecCloseStream, NULL };

// A decoder that has the whole of the stream's file and knows its format
static mpg123_handle *S_MP3_Decoder( snd_stream_t *stream ) {
	mpg123_handle	*mh;
	const long		*rates;
	size_t			numRates, i, done;
	unsigned char	*data;
	long			rate;
	int				channels, encoding, error = MPG123_OK;

	mpg123_init();	// does nothing from libmpg123 1.27 on
	mh = mpg123_new( NULL, NULL );
	if ( !mh ) {
		return NULL;
	}
	mpg123_param( mh, MPG123_ADD_FLAGS, MPG123_QUIET, 0 );
	mpg123_format_none( mh );
	mpg123_rates( &rates, &numRates );
	for ( i = 0; i < numRates; i++ ) {
		mpg123_format( mh, rates[i], MPG123_MONO | MPG123_STEREO, MPG123_ENC_SIGNED_16 );
	}

	data = malloc( stream->length > 0 ? stream->length : 1 );
	if ( !data || mpg123_open_feed( mh ) != MPG123_OK
			|| FS_Read( data, stream->length, stream->file ) != stream->length
			|| mpg123_feed( mh, data, stream->length ) != MPG123_OK ) {
		error = MPG123_ERR;
	}
	free( data );	// the decoder keeps its own copy

	// reading nothing stops at the first frame header
	if ( error == MPG123_OK ) {
		error = mpg123_read( mh, NULL, 0, &done );
	}
	if ( error != MPG123_NEW_FORMAT
			|| mpg123_getformat( mh, &rate, &channels, &encoding ) != MPG123_OK ) {
		mpg123_delete( mh );
		return NULL;
	}

	stream->info.rate = rate;
	stream->info.channels = channels;
	stream->info.width = 2;
	stream->info.dataofs = 0;
	stream->ptr = mh;
	return mh;
}

int S_MP3_CodecReadStream( snd_stream_t *stream, int bytes, void *buffer ) {
	size_t	done;
	int		total = 0, result;

	while ( total < bytes ) {
		result = mpg123_read( stream->ptr, (unsigned char *)buffer + total, bytes - total, &done );
		total += done;
		// everything was fed in at the start, so needing more is the end
		if ( result != MPG123_OK && result != MPG123_NEW_FORMAT ) {
			break;
		}
	}
	return total;
}

snd_stream_t *S_MP3_CodecOpenStream( const char *filename ) {
	snd_stream_t *stream = S_CodecUtilOpen( filename, &mp3_codec );

	if ( stream && !S_MP3_Decoder( stream ) ) {
		S_CodecUtilClose( &stream );
	}
	return stream;
}

void S_MP3_CodecCloseStream( snd_stream_t *stream ) {
	if ( !stream ) {
		return;
	}
	mpg123_delete( stream->ptr );
	S_CodecUtilClose( &stream );
}

void *S_MP3_CodecLoad( const char *filename, snd_info_t *info ) {
	snd_stream_t	*stream;
	byte			*decoded = NULL, *grown, *result = NULL;
	int				size = 0, capacity = 0, n, limit;

	stream = S_MP3_CodecOpenStream( filename );
	if ( !stream ) {
		return NULL;
	}

	limit = MIN( MP3_MAX_LOAD, Hunk_MemoryRemaining() / 3 );

	// the length is only known once it is decoded
	do {
		if ( size == capacity ) {
			capacity = capacity ? capacity * 2 : 1 << 18;
			grown = realloc( decoded, capacity );
			if ( !grown ) {
				size = 0;
				break;
			}
			decoded = grown;
		}
		n = S_MP3_CodecReadStream( stream, capacity - size, decoded + size );
		size += n;
	} while ( n > 0 && size <= limit );

	if ( size > limit ) {
		Com_Printf( S_COLOR_YELLOW "WARNING: %s is too long to load, it can only be streamed\n", filename );
		size = 0;
	}

	if ( size > 0 ) {
		*info = stream->info;
		info->size = size;
		info->samples = size / info->width / info->channels;
		// freed by the caller
		result = Hunk_AllocateTempMemory( size );
		Com_Memcpy( result, decoded, size );
	}
	free( decoded );
	S_MP3_CodecCloseStream( stream );
	return result;
}

#endif // USE_CODEC_MP3
