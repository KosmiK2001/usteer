/*
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License.
 */

#ifndef __USTEER_REMOTE_STREAM_H
#define __USTEER_REMOTE_STREAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <libubox/blobmsg.h>

/*
 * How an update that does not fit one datagram is handled.
 *
 * CHUNKING_BLOB splits the raw blob on station boundaries. Every piece is a
 * complete message of the legacy format, so peers without any support for
 * this option still understand it, but the host and node metadata are
 * repeated in every piece and the wire volume grows.
 *
 * CHUNKING_OFF sends the update as one datagram, as usteer did before the
 * message splitter existed: it may be IP-fragmented, and losing a single
 * fragment loses the whole update.
 *
 * CHUNKING_BLOB is the default, because it keeps updates within the MTU.
 */
enum remote_chunking {
	CHUNKING_BLOB = 0,
	CHUNKING_OFF,
	__CHUNKING_MAX
};

const char *usteer_chunking_name(enum remote_chunking mode);

void config_set_remote_chunking(struct blob_attr *data);
void config_get_remote_chunking(struct blob_buf *buf);

#endif
