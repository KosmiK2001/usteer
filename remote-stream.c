/*
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License.
 */

#include <string.h>

#include <libubox/blobmsg.h>

#include "usteer.h"
#include "remote-stream.h"

static const char *chunking_names[__CHUNKING_MAX] = {
	[CHUNKING_BLOB] = "blob",
	[CHUNKING_OFF] = "off",
};

const char *usteer_chunking_name(enum remote_chunking mode)
{
	if (mode >= __CHUNKING_MAX)
		return "unknown";

	return chunking_names[mode];
}

void config_set_remote_chunking(struct blob_attr *data)
{
	const char *name;
	enum remote_chunking mode;

	/* Absent option: keep the default set by usteer_init_defaults(). */
	if (!data)
		return;

	name = blobmsg_get_string(data);

	if (!strcmp(name, "blob"))
		mode = CHUNKING_BLOB;
	else if (!strcmp(name, "off"))
		mode = CHUNKING_OFF;
	else {
		MSG(FATAL, "remote_chunking: unknown value '%s' "
		    "(expected off|blob)\n", name);
		return;
	}

	config.remote_chunking = mode;
	MSG(INFO, "remote_chunking: %s\n", usteer_chunking_name(mode));
}

void config_get_remote_chunking(struct blob_buf *buf)
{
	blobmsg_add_string(buf, "remote_chunking",
			   usteer_chunking_name(config.remote_chunking));
}
