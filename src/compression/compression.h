/**
 * @file compression.h
 * @brief Response body compression (gzip).
 */

#ifndef HTTP_SERVER_COMPRESSION_H
#define HTTP_SERVER_COMPRESSION_H

#include "../types.h"
#include <stdbool.h>

/**
 * Compresses body content in-place using gzip (deflate with gzip wrapper).
 * Replaces body->content with the compressed buffer and updates content_length.
 *
 * @param body Response body to compress (content will be freed and replaced).
 * @return true on success, false on init/alloc/deflate error.
 */
bool compression_gzip(response_body_t *body);

#endif /* HTTP_SERVER_COMPRESSION_H */
