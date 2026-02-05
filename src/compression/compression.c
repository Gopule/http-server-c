/**
 * @file compression.c
 * @brief Gzip compression implementation.
 */

#include "compression/compression.h"
#include <stdlib.h>
#include <zlib.h>

bool compression_gzip(response_body_t *body)
{
	z_stream zs = {0};
	if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 | 16, 8, Z_DEFAULT_STRATEGY) != Z_OK)
		return false;

	uLong body_len = (uLong)body->content_length;
	size_t compressed_max = (size_t)deflateBound(&zs, body_len);
	Bytef *compressed_body = (Bytef *)malloc(compressed_max);
	if (!compressed_body)
	{
		deflateEnd(&zs);
		return false;
	}

	zs.next_in = (Bytef *)body->content;
	zs.avail_in = (uInt)body_len;
	zs.next_out = compressed_body;
	zs.avail_out = (uInt)compressed_max;

	if (deflate(&zs, Z_FINISH) != Z_STREAM_END)
	{
		free(compressed_body);
		deflateEnd(&zs);
		return false;
	}
	deflateEnd(&zs);

	free(body->content);
	body->content = (char *)compressed_body;
	body->content_length = (size_t)zs.total_out;
	return true;
}
