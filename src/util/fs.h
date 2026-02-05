/**
 * @file fs.h
 * @brief Filesystem utilities.
 */

#ifndef HTTP_SERVER_UTIL_FS_H
#define HTTP_SERVER_UTIL_FS_H

#include <sys/stat.h>

/**
 * Creates a directory and any missing parent directories (equivalent to mkdir -p).
 *
 * @param path Directory path to create.
 * @param mode Permission mode (e.g. 0755).
 */
void fs_mkdir_p(const char *path, mode_t mode);

#endif /* HTTP_SERVER_UTIL_FS_H */
