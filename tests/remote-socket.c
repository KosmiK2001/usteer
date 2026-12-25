/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

static int mock_ioctl(int fd, unsigned long request, ...);
static ssize_t mock_sendmsg(int fd, const struct msghdr *msg, int flags);
static ssize_t mock_sendto(int fd, const void *data, size_t len, int flags,
			   const struct sockaddr *addr, socklen_t addrlen);
#define ioctl mock_ioctl
#define sendmsg mock_sendmsg
#define sendto mock_sendto
#include "../remote.c"
#undef ioctl
#undef sendmsg
#undef sendto

struct usteer_config config;
static unsigned int mtu_queries, sends, errors;
static bool fail_mtu, fail_send;

void debug_msg(int level, const char *func, int line, const char *format, ...)
{
	assert(level == MSG_FATAL);
	errors++;
}

static int mock_ioctl(int fd, unsigned long request, ...)
{
	struct ifreq *ifr;
	va_list ap;

	assert(fd == 0 && request == SIOCGIFMTU);
	mtu_queries++;
	if (fail_mtu) {
		errno = ENODEV;
		return -1;
	}
	va_start(ap, request);
	ifr = va_arg(ap, struct ifreq *);
	ifr->ifr_mtu = 1500;
	va_end(ap);
	return 0;
}

static ssize_t mock_sendmsg(int fd, const struct msghdr *msg, int flags)
{
	assert(fd == 0 && msg->msg_iovlen == 1);
	sends++;
	if (fail_send) {
		errno = ENETUNREACH;
		return -1;
	}
	return msg->msg_iov[0].iov_len;
}

static ssize_t mock_sendto(int fd, const void *data, size_t len, int flags,
			   const struct sockaddr *addr, socklen_t addrlen)
{
	assert(0);
	return -1;
}

static void make_partial_update(unsigned int oversized)
{
	void *nodes, *node;
	unsigned int i;

	blob_buf_init(&buf, 0);
	blob_put_int32(&buf, APMSG_ID, 1);
	blob_put_int32(&buf, APMSG_SEQ, 3);
	nodes = blob_nest_start(&buf, APMSG_NODES);
	for (i = 0; i < oversized; i++) {
		node = blob_nest_start(&buf, 0);
		blob_put(&buf, APMSG_NODE_NODE_INFO, (char[1400]){}, 1400);
		blob_put(&buf, APMSG_NODE_STATIONS, NULL, 0);
		blob_nest_end(&buf, node);
	}
	node = blob_nest_start(&buf, 0);
	blob_put_string(&buf, APMSG_NODE_NAME, "test");
	blob_put_string(&buf, APMSG_NODE_SSID, "test");
	blob_put(&buf, APMSG_NODE_BSSID, "123456", 6);
	blob_put_int32(&buf, APMSG_NODE_FREQ, 2412);
	blob_put_int32(&buf, APMSG_NODE_N_ASSOC, 0);
	blob_put(&buf, APMSG_NODE_STATIONS, NULL, 0);
	blob_nest_end(&buf, node);
	blob_nest_end(&buf, nodes);
}

static void test_skip_warnings(void)
{
	struct interface a = {}, b = {};

	a.node.avl.key = "test0";
	b.node.avl.key = "test1";
	remote_fd.fd = 0;
	fail_mtu = false;
	sends = errors = 0;
	make_partial_update(1);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 1);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 1 && sends == 2);
	interface_send_msg(&b, buf.head, true);
	assert(errors == 2);

	/* A station update or a failed MTU query cannot establish recovery. */
	make_partial_update(0);
	interface_send_msg(&a, buf.head, false);
	fail_mtu = true;
	interface_send_msg(&a, buf.head, true);
	fail_mtu = false;
	assert(errors == 3);
	make_partial_update(1);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 3);

	make_partial_update(2);
	interface_send_msg(&a, buf.head, true);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 4);
	make_partial_update(0);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 4);
	make_partial_update(2);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 5 && sends == 9);
	make_partial_update(1);
	interface_send_msg(&a, buf.head, true);
	interface_send_msg(&b, buf.head, true);
	assert(errors == 6 && sends == 11);

	/* Send failures remain visible and do not clear a previous warning. */
	make_partial_update(0);
	fail_send = true;
	interface_send_msg(&a, buf.head, true);
	interface_send_msg(&a, buf.head, true);
	fail_send = false;
	assert(errors == 8);
	make_partial_update(1);
	interface_send_msg(&a, buf.head, true);
	assert(errors == 8 && sends == 14);
}

int main(void)
{
	struct interface iface = {};

	iface.node.avl.key = "test0";
	blob_buf_init(&buf, 0);
	blob_put_int32(&buf, APMSG_ID, 1);
	blob_put_int32(&buf, APMSG_SEQ, 1);
	blob_put(&buf, APMSG_NODES, NULL, 0);
	assert(remote_fd.fd == -1 && !remote_fd.registered);
	interface_send_msg(&iface, buf.head, true);
	assert(!mtu_queries && !sends && !errors);
	/* Descriptor zero remains usable after a receive error removes the watch. */
	remote_fd.fd = 0;
	remote_fd.registered = true;
	interface_send_msg(&iface, buf.head, true);
	assert(mtu_queries == 1 && sends == 1 && !errors);
	remote_fd.registered = false;
	interface_send_msg(&iface, buf.head, true);
	assert(mtu_queries == 2 && sends == 2 && !errors);
	fail_mtu = true;
	interface_send_msg(&iface, buf.head, true);
	assert(mtu_queries == 3 && sends == 2 && errors == 1);
	remote_fd.fd = -1;
	interface_send_msg(&iface, buf.head, true);
	assert(mtu_queries == 3 && sends == 2 && errors == 1);
	test_skip_warnings();
	blob_buf_free(&buf);
	puts("remote-socket: all tests passed");
	return 0;
}
