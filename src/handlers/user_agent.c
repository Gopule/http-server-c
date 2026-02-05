/**
 * @file user_agent.c
 * @brief GET /user-agent handler.
 */

#include "../config.h"
#include "../http/request.h"
#include "../http/response.h"
#include "../types.h"
#include "handlers.h"
#include <stdlib.h>
#include <string.h>

bool handler_user_agent(const char *request, const char *path, size_t path_len, int fd)
{
	if (!request_path_matches(path, path_len, USER_AGENT_PATH_PREFIX, (size_t)USER_AGENT_PREFIX_LEN))
		return false;

	char *user_agent = request_extract_header_field(request, "User-Agent");
	if (!user_agent)
		return false;

	response_body_t body = {
		.content_length = strlen(user_agent),
		.content_type = "text/plain",
		.content = user_agent,
	};

	return response_send_200_with_body(request, body, fd);
}
