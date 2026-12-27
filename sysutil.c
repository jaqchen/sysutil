/*
 * Copyright 2022 Ye Jiaqiang <yejq.jiaqiang@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <errno.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>

#include <pthread.h>
#include <sys/prctl.h>
#include <sys/file.h>
#include <sys/inotify.h>
#include <sys/sendfile.h>
#include <termios.h>
#include <libgen.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <linux/netlink.h>

#include <sys/syscall.h>
#include <sys/resource.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/utsname.h>
#include <sys/mount.h>
#include <sys/vfs.h>
#include <sys/statvfs.h>
#include <endian.h>
#include <net/if.h>
#include <glob.h> /* request for glob function */

#include <lua.h>
#include <lauxlib.h>
#include "apputil.h"
#include "zsha256_util.h"
#include "openwrt_base64.h"

#ifndef IFNAMSIZ
  #define IFNAMSIZ 16
#endif
#define CMP_BUFSIZ 262144
#define SYSCON_ADD(__lua, __topn, __sc_val) \
	do { \
		lua_pushinteger(__lua, (lua_Integer) __sc_val); \
		lua_setfield(__lua, __topn, # __sc_val); \
	} while (0)

#if LUA_VERSION_NUM <= 501
static const char placeholder[] = "\x00";
#endif
extern int luaopen_sysutil(lua_State * L) __attribute__((visibility("default")));
static int sysutil_inotify_read(lua_State * L,
	int ifd, const int * pfds, int pfdnum) __attribute__((__noinline__));

static int sysutil_checkstack(lua_State * lua, int num)
{
	int ret;
	ret = lua_checkstack(lua, num);
	if (ret == 0) {
		fprintf(stderr, "Error, checkstack(%p, %d) has failed!\n",
			lua, num);
		fflush(stderr);
		return -1;
	}
	return 0;
}

static inline int empty_str(const char * p)
{
	return (p == NULL) || (*p == '\0');
}

static inline void sysutil_push_int(lua_State * L, int64_t v)
{
	if (sizeof(lua_Integer) == 8) {
		lua_pushinteger(L, (lua_Integer) v);
	} else if (v < -2147483648ll || v > 2147483647ll) {
		lua_pushnumber(L, (lua_Number) v);
	} else {
		lua_pushinteger(L, (lua_Integer) v);
	}
}

static inline void sysutil_push_uint(lua_State * L, uint64_t v)
{
	if (sizeof(lua_Integer) == 8 && v <= 0x7FFFFFFFFFFFFFFFull) {
		lua_pushinteger(L, (lua_Integer) v);
	} else if (v > 2147483647) {
		lua_pushnumber(L, (lua_Number) v);
	} else {
		lua_pushinteger(L, (lua_Integer) v);
	}
}

static const char * sysutil_isstring(lua_State * L,
	int topnum, int num, size_t * lenp)
{
	int dtype;
	size_t len;
	const char * p;

	p = (const char *) 0ul;
	if (topnum < num)
		return p;
	dtype = lua_type(L, num);
	if (dtype != LUA_TSTRING)
		return p;

	len = 0;
	p = lua_tolstring(L, num, &len);
	if (p && lenp)
		*lenp = len;
	return p;
}

static int sysutil_isinteger(lua_State * L,
	int topnum, int num, lua_Integer * intp)
{
	int dtype;
	lua_Integer int_l;

	if (topnum < num)
		return 0;
	dtype = lua_type(L, num);
	if (dtype != LUA_TNUMBER)
		return 0;

#if LUA_VERSION_NUM <= 501
	int_l = lua_tointeger(L, num);
	if (lua_tonumber(L, num) == (lua_Number) int_l) {
		if (intp != NULL)
			*intp = int_l;
		return 1;
	}
#else
	dtype = 0;
	int_l = lua_tointegerx(L, num, &dtype);
	if (dtype != 0) {
		if (intp != NULL)
			*intp = int_l;
		return 1;
	}
#endif
	return 0;
}

/* duplicate `dpath via `malloc/memcpy, instead of `strdup */
static char * sysutil_strdup(const char * s, size_t len)
{
	char * t;

	if (len == 0)
		len = strlen(s);
	t = (char *) malloc(len + 1);
	if (t == NULL)
		return t;
	if (len > 0)
		memcpy(t, s, len);
	t[len] = '\0';
	return t;
}

static void free_stra(char * * str_array, int array_num)
{
	int i;
	for (i = 0; i < array_num; ++i) {
		if (str_array[i] != NULL) {
			free(str_array[i]);
			str_array[i] = NULL;
		}
	}
}

static int sysutil_pushaddr(lua_State * L, char * addr, socklen_t sock_len, int numret)
{
	char str_a[96];
	lua_Integer port;
	sa_family_t family;

	if (sock_len < sizeof(sa_family_t))
		return numret;
	family = ((struct sockaddr *) addr)->sa_family;

	if (family == AF_INET && sock_len >= sizeof(struct sockaddr_in)) {
		struct sockaddr_in * p;

		p = (struct sockaddr_in *) addr;
		memset(str_a, 0, sizeof(str_a));
		inet_ntop(AF_INET, &p->sin_addr, str_a, sizeof(str_a) - 1);
		lua_pushstring(L, str_a);
		port = (lua_Integer) ntohs(p->sin_port);
		lua_pushinteger(L, port & 0xffff);
		return numret + 2;
	}

	if (family == AF_INET6 && sock_len >= sizeof(struct sockaddr_in6)) {
		struct sockaddr_in6 * p;

		p = (struct sockaddr_in6 *) addr;
		memset(str_a, 0, sizeof(str_a));
		inet_ntop(AF_INET6, &p->sin6_addr, str_a, sizeof(str_a) - 1);
		lua_pushstring(L, str_a);
		port = (lua_Integer) ntohs(p->sin6_port);
		lua_pushinteger(L, port & 0xffff);
		return numret + 2;
	}

	if (family == AF_UNIX) {
		struct sockaddr_un * p;
		char path[sizeof(p->sun_path) + 1];
		size_t path_length, offset;

		p = (struct sockaddr_un *) addr;
		offset = offsetof(struct sockaddr_un, sun_path);
		if (sock_len <= offset)
			return numret;
		path_length = (size_t) (sock_len - offset);
		if (path_length > sizeof(path) - 1)
			path_length = sizeof(path) - 1;
		memset(path, 0, sizeof(path));
		memcpy(path, p->sun_path, path_length);
		if (path[0] == '\0') {
			if (path_length <= 1)
				return numret;
			lua_pushstring(L, &path[1]);
		}
		else
			lua_pushstring(L, path);
		return numret + 1;
	}

	return numret;
}

static int sysutil_accept(lua_State * L)
{
	socklen_t slt;
	char addr[128];
	lua_Integer l_int;
	int fd, ret, newfd, Flags;

	fd = -1;
	newfd = -1;
	ret = lua_gettop(L);
	if (ret <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	l_int = -1;
	if (sysutil_isinteger(L, ret, 1, &l_int))
		fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	Flags = SOCK_CLOEXEC;
	if (sysutil_isinteger(L, ret, 2, &l_int))
		Flags = (int) l_int;

	slt = sizeof(addr);
	memset(addr, 0, sizeof(addr));
	newfd = accept4(fd, (struct sockaddr *) addr, &slt, Flags);
	if (newfd < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, newfd);
	return sysutil_pushaddr(L, addr, slt, 1);
}

static int sysutil_access(lua_State * L)
{
	lua_Integer l_int;
	const char * fpath;
	int mode, ntop, ret;

	mode = F_OK;
	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(fpath)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	l_int = 0;
	if (sysutil_isinteger(L, ntop, 2, &l_int))
		mode = (int) l_int;

	ret = access(fpath, mode);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_base64(lua_State * L)
{
	int ret, ntop;
	size_t rlen, dlen;
	const char * rawd;
	char * outd = NULL;

	rlen = dlen = 0;
	ntop = lua_gettop(L);
	rawd = sysutil_isstring(L, ntop, 1, &rlen);
	if (rawd == NULL || rlen == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	if (ntop >= 2 && lua_toboolean(L, 2)) {
		// base64 buffer decode
		dlen = B64_DECODE_LEN(rlen) + 4;
		outd = (char *) malloc(dlen);
		if (outd == NULL)
			goto oom;
		ret = b64_decode(rawd, outd, dlen - 1);
	} else {
		dlen = B64_ENCODE_LEN(rlen) + 4;
		outd = (char *) malloc(dlen);
		if (outd == NULL)
			goto oom;
		ret = b64_encode(rawd, rlen, outd, dlen - 1);
	}

	if (ret > 0) {
		lua_pushlstring(L, outd, (size_t) ret);
		free(outd);
		return 1;
	}

	free(outd);
	lua_pushnil(L);
	lua_pushinteger(L, EINVAL);
	return 2;

oom:
	lua_pushnil(L);
	lua_pushinteger(L, ENOMEM);
	return 2;
}

static int sysutil_basename(lua_State * L)
{
	int ntop;
	size_t len;
	const char * fpath;
	char * newpath, * r;

	len = 0;
	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, &len);
	if (fpath == NULL || len == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	newpath = (char *) malloc(len + 1);
	if (newpath == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	memcpy(newpath, fpath, len);
	newpath[len] = '\0';
	r = basename(newpath);
	if (r != NULL) {
		lua_pushstring(L, r);
		free(newpath);
		return 1;
	}

	free(newpath);
	lua_pushnil(L);
	lua_pushinteger(L, EINVAL);
	return 2;
}

static int sysutil_bind(lua_State * L)
{
	lua_Integer l_int;
	size_t addrlen;
	const char * paddr;
	int ret, fd, port, addr_f;

	port = 0;
	addr_f = 0;
	addrlen = 0;
	paddr = NULL;
	ret = lua_gettop(L);
	if (ret < 4) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	l_int = -1;
	/* get the socket file descriptor */
	if (sysutil_isinteger(L, ret, 1, &l_int) == 0)
		goto error;

	fd = (int) l_int;
	/* check for the socket file descriptor */
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	l_int = 0;
	/* get the address family type */
	if (sysutil_isinteger(L, ret, 2, &l_int) == 0)
		goto error;
	addr_f = (int) l_int;
	if (addr_f != AF_INET &&
		addr_f != AF_INET6 &&
		addr_f != AF_NETLINK &&
		addr_f != AF_UNIX) {
		lua_pushnil(L);
		lua_pushinteger(L, EAFNOSUPPORT);
		return 2;
	}

	/* get the address as string */
	paddr = sysutil_isstring(L, ret, 3, &addrlen);
	if (addrlen == 0 || empty_str(paddr))
		goto error;

	l_int = -1;
	/* fetch the port number */
	if (sysutil_isinteger(L, ret, 4, &l_int) == 0) {
error:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	port = (int) l_int;
	if ((addr_f != AF_NETLINK) && (port < 0 || port >= 65536)) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	if (addr_f == AF_INET) {
		struct sockaddr_in addr;
		memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		ret = inet_pton(AF_INET, paddr, &addr.sin_addr);
		addr.sin_port = htons((unsigned short) port);
		if (ret != 1) {
			lua_pushnil(L);
			lua_pushinteger(L, EAFNOSUPPORT);
			return 2;
		}
		ret = bind(fd, (const struct sockaddr *) &addr, sizeof(addr));
	} else if (addr_f == AF_INET6) {
		struct sockaddr_in6 addr;
		memset(&addr, 0, sizeof(addr));
		addr.sin6_family = AF_INET6;
		ret = inet_pton(AF_INET6, paddr, &addr.sin6_addr);
		addr.sin6_port = htons((unsigned short) port);
		if (ret != 1) {
			lua_pushnil(L);
			lua_pushinteger(L, EAFNOSUPPORT);
			return 2;
		}
		ret = bind(fd, (const struct sockaddr *) &addr, sizeof(addr));
	} else if (addr_f == AF_NETLINK) {
		char * endptr;
		unsigned int pid;
		struct sockaddr_nl addr;

		errno = 0;
		endptr = NULL;
		pid = (unsigned int) strtoul(paddr, &endptr, 0);
		if (errno != 0 || endptr == paddr || pid == ~0u)
			pid = 0;
		memset(&addr, 0, sizeof(addr));
		addr.nl_family = AF_NETLINK;
		addr.nl_pid = pid;
		addr.nl_groups = (unsigned int) port;
		ret = bind(fd, (const struct sockaddr *) &addr, sizeof(addr));
	} else /* if (addr_f == AF_UNIX) */ {
		struct sockaddr_un addr;
		memset(&addr, 0, sizeof(addr));
		addr.sun_family = AF_UNIX;
		memcpy(addr.sun_path, paddr,
			addrlen >= sizeof(addr.sun_path) ? sizeof(addr.sun_path) - 1 : addrlen);
		ret = bind(fd, (const struct sockaddr *) &addr, sizeof(addr));
	}

	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_bindto(lua_State * L)
{
	int ret, fd;
	size_t devlen;
	lua_Integer luai;
	const char * ndev;
	char netdev[IFNAMSIZ + 1];

	fd = -1;
	luai = -1;
	devlen = 0;
	ndev = NULL;

	ret = lua_gettop(L);
	if (sysutil_isinteger(L, ret, 1, &luai))
		fd = (int) luai;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	ndev = sysutil_isstring(L, ret, 2, &devlen);
	memset(netdev, 0, sizeof(netdev));
	if (ndev != NULL && devlen > 0) {
		strncpy(netdev, ndev, IFNAMSIZ);
		devlen = strlen(netdev);
	}
	ret = setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, netdev, (socklen_t) devlen);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_call(lua_State * L)
{
	lua_Integer luai;
	size_t inlen;
	apputil_t appu;
	const char * input;
	int options, dtype;
	int ret, ntop, error;

	ret = sysutil_checkstack(L, 4);
	if (ret < 0)
		return 0;

	ntop = lua_gettop(L);
	if (ntop < 2) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	luai = 0;
	dtype = lua_type(L, 2);
	if (sysutil_isinteger(L, ntop, 1, &luai) == 0 ||
		(dtype != LUA_TSTRING && dtype != LUA_TTABLE)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	options = (int) luai;
	appu = apputil_new(NULL, options);
	if (appu == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	error = 0;
	inlen = 0;
	input = NULL;
	if (dtype == LUA_TSTRING) {
		int idx;
		for (idx = 2; idx <= ntop; ++idx) {
			size_t arglen;
			const char * arg;
			if (lua_type(L, idx) != LUA_TSTRING)
				break;

			arglen = 0;
			arg = lua_tolstring(L, idx, &arglen);
			if (arg == NULL) {
				/* impossible scenario */
				fprintf(stderr, "Error, cannot fetch string at stack[%d]!\n", idx);
				fflush(stderr);
				continue;
			}
			ret = apputil_arg(appu, arg, arglen);
			if (ret < 0) {
				error = idx;
				fprintf(stderr, "Error, failed to insert argument '%s': %d\n", arg, ret);
				fflush(stderr);
				break;
			}
		}
	} else {
		int idx, newtop;
		newtop = lua_gettop(L);
		for (idx = 1; idx <= APPUTIL_MAXARGS; ++idx) {
			size_t arglen;
			const char * arg;

			lua_pushinteger(L, idx);
			lua_gettable(L, 2);
			if (lua_type(L, -1) != LUA_TSTRING) {
				lua_settop(L, newtop);
				break;
			}

			arglen = 0;
			arg = lua_tolstring(L, -1, &arglen);
			if (arg == NULL) {
				lua_settop(L, newtop);
				break;
			}

			ret = apputil_arg(appu, arg, arglen);
			lua_settop(L, newtop);
			if (ret < 0) {
				error = idx;
				fprintf(stderr, "Error, failed to insert argument '%s': %d\n", arg, ret);
				fflush(stderr);
				break;
			}
		}

		if (ntop >= 3 && lua_type(L, 3) == LUA_TSTRING)
			input = lua_tolstring(L, 3, &inlen);
	}

	if (error != 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		apputil_free(appu);
		return 2;
	}

	ret = apputil_call(appu, input, (unsigned int) inlen);
	if (ret < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		apputil_free(appu);
		return 2;
	}

	if (options & APPUTIL_OPTION_NOWAIT) {
		lua_pushinteger(L, (lua_Integer) apputil_getpid(appu, 1));
		lua_pushinteger(L, apputil_stdin(appu, 1));
		lua_pushinteger(L, apputil_stdout(appu, 1));
		apputil_free(appu);
		return 3;
	}

	ret = 1;
	lua_pushinteger(L, apputil_exitval(appu));
	if (options & (APPUTIL_OPTION_OUTPUT | APPUTIL_OPTION_OUTALL)) {
		char * output;
		unsigned int len, outlen;

		outlen = 0;
		len = (unsigned int) (options & APPUTIL_PIPE_MASK);
		if (len == 0)
			len = APPUTIL_BUFSIZE;
		output = apputil_read(appu, len, &outlen);
		if (output && outlen > 0) {
			if (options & APPUTIL_OPTION_RSTRIP) {
				while (outlen > 0) {
					char c = output[outlen - 1];
					if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\0')
						outlen--;
					else
						break;
				}
			}
			lua_pushlstring(L, output, (size_t) outlen);
			ret++;
		}
		if (output != NULL)
			free(output);
	}
	apputil_free(appu);
	return ret;
}

static int sysutil_chdir(lua_State * L)
{
	int ntop, ret;
	const char * dir;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	dir = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(dir)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ret = chdir(dir);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_checkip(lua_State * L)
{
	char buf[128];
	int ipv4, ipv6, ntop;
	const char * strp;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	strp = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(strp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ipv4 = inet_pton(AF_INET,  strp, (void *) buf);
	ipv6 = inet_pton(AF_INET6, strp, (void *) buf);
	lua_pushboolean(L, ipv4 == 1);
	lua_pushboolean(L, ipv6 == 1);
	return 2;
}

static int sysutil_checkmask(lua_State * L)
{
	const char * strp;
	int idx, ret, maskv;
	unsigned int addr[2], tmpv;

	idx = lua_gettop(L);
	strp = sysutil_isstring(L, idx, 1, NULL);
	if (empty_str(strp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	addr[0] = addr[1] = 0;
	ret = inet_pton(AF_INET, strp, (void *) addr);
	if (ret != 1) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	idx = 32;
	tmpv = 0;
	maskv = 0;
#if __BYTE_ORDER == __LITTLE_ENDIAN
	addr[0] = __builtin_bswap32(addr[0]);
#endif
	while (idx > 0) {
		idx--;
		if ((addr[0] & (0x1u << idx)) == 0)
			break;
		maskv++;
		tmpv |= (0x1u << idx);
	}

	if (tmpv == addr[0])
		lua_pushinteger(L, maskv);
	else
		lua_pushboolean(L, 0);
	sysutil_push_uint(L, (uint64_t) addr[0]);
	return 2;
}

static int sysutil_chmod(lua_State * L)
{
	mode_t mode;
	int ntop, ret;
	lua_Integer luai;

	ret = 0;
	luai = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 2, &luai) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	mode = (mode_t) luai;

	luai = 0;
	if (sysutil_isinteger(L, ntop, 1, &luai)) {
		int pfd = (int) luai;
		ret = fchmod(pfd, mode);
		if (ret < 0) {
			ret = errno;
			lua_pushnil(L);
			lua_pushinteger(L, ret);
			return 2;
		}
	} else if (lua_type(L, 1) == LUA_TSTRING) {
		const char * filp;
		filp = lua_tolstring(L, 1, NULL);
		if (empty_str(filp)) {
			lua_pushnil(L);
			lua_pushinteger(L, EFAULT);
			return 2;
		}
		ret = chmod(filp, mode);
		if (ret < 0) {
			ret = errno;
			lua_pushnil(L);
			lua_pushinteger(L, ret);
			return 2;
		}
	} else {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_chroot(lua_State * L)
{
	int ret;
	const char * fpath;

	fpath = sysutil_isstring(L, lua_gettop(L), 1, NULL);
	if (fpath == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ret = chroot(fpath);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_fcntl_common(lua_State * L,
	int opgflag, int opsflag, int setflag)
{
	lua_Integer luai;
	int Flags, fd, setval, ntop;

	luai = -1;
	setval = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	sysutil_isinteger(L, ntop, 1, &luai);
	fd = (int) luai;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	if (ntop >= 2)
		setval = lua_toboolean(L, 2);

	Flags = fcntl(fd, opgflag, 0ul);
	if (Flags == -1) {
		Flags = errno;
		lua_pushnil(L);
		lua_pushinteger(L, Flags);
		return 2;
	}

	if (setval != 0)
		setval = Flags | setflag;
	else
		setval = Flags & ~setflag;
	if (Flags == setval) {
		lua_pushinteger(L, 0);
		return 1;
	}

	if (fcntl(fd, opsflag, setval) == -1) {
		Flags = errno;
		lua_pushnil(L);
		lua_pushinteger(L, Flags);
		return 2;
	}

	lua_pushinteger(L, 0);
	return 1;
}

static int sysutil_cloexec(lua_State * L)
{
	return sysutil_fcntl_common(L, F_GETFD, F_SETFD, FD_CLOEXEC);
}

static int sysutil_close(lua_State * L)
{
	int ntop, idx;
	int number, error;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	number = error = 0;
	ntop = lua_gettop(L);
	for (idx = 1; idx <= ntop; ++idx) {
		int fd = -1;
		if (lua_type(L, idx) == LUA_TNUMBER)
			fd = (int) lua_tointeger(L, idx);
		if (fd >= 0) {
			if (close(fd) == 0)
				number++;
			else
				error++;
		}
	}

	lua_pushinteger(L, number);
	lua_pushinteger(L, error);
	return 2;
}

static int sysutil_cmpfile(lua_State * L)
{
	int ntop, ret, identical;
	uint64_t flen, csize;
	struct stat s_src, s_dst;
	const char * src, * dst;
	int f_src, f_dst;
	unsigned char * d_src, * d_dst;

	identical = 1;
	f_src = f_dst = -1;
	d_src = d_dst = NULL;
	ntop = lua_gettop(L);
	src = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(src)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	dst = sysutil_isstring(L, ntop, 2, NULL);
	if (empty_str(dst)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	memset(&s_src, 0, sizeof(s_src));
	memset(&s_dst, 0, sizeof(s_dst));
	ret = stat(src, &s_src);
	if (ret == 0)
		ret = stat(dst, &s_dst);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	if (!(S_ISREG(s_src.st_mode) && S_ISREG(s_dst.st_mode))) {
		lua_pushnil(L);
		lua_pushinteger(L, EEXIST);
		return 2;
	}

	if (s_src.st_dev == s_dst.st_dev &&
		s_src.st_ino == s_dst.st_ino) {
		lua_pushboolean(L, identical);
		return 1;
	}

	if (s_src.st_size != s_dst.st_size) {
		lua_pushboolean(L, 0);
		return 1;
	}

	csize = 0;
	flen = (uint64_t) s_src.st_size;
	d_src = (unsigned char *) malloc(CMP_BUFSIZ);
	d_dst = (unsigned char *) malloc(CMP_BUFSIZ);
	if (d_src == NULL || d_dst == NULL) {
		if (d_src != NULL)
			free(d_src);
		if (d_dst != NULL)
			free(d_dst);
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	f_src = open(src, O_RDONLY | O_CLOEXEC);
	if (f_src < 0) {
		ret = errno;
		goto err0;
	}

	f_dst = open(dst, O_RDONLY | O_CLOEXEC);
	if (f_dst < 0) {
		ret = errno;
		close(f_src);
err0:
		free(d_src);
		free(d_dst);
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	while (csize < flen) {
		ssize_t r0, r1;
		uint64_t left;

		left = flen - csize;
		if (left > CMP_BUFSIZ)
			left = CMP_BUFSIZ;

		r0 = read(f_src, d_src, (size_t) left);
		r1 = read(f_dst, d_dst, (size_t) left);
		if (r0 <= 0 || r0 != r1) {
			identical = 0;
			break;
		}

		/* `memcmp is much faster than computing the SHA256SUM */
		if (memcmp(d_src, d_dst, (size_t) r0) != 0) {
			identical = 0;
			break;
		}
		csize += (uint64_t) r0;
	}

	free(d_src); free(d_dst);
	close(f_src); close(f_dst);
	lua_pushboolean(L, identical);
	return 1;
}

static int tcp_connect_poll(int sockfd, int timeout, int * errp)
{
	socklen_t slt;
	int ret, error;
	struct pollfd tfd;

again:
	tfd.fd = sockfd;
	tfd.events = POLLOUT | POLLERR | POLLPRI;
	tfd.revents = 0;

	errno = 0;
	ret = poll(&tfd, 1, timeout);
	if (ret == 0) {
		*errp = ETIMEDOUT;
		return -1;
	}

	if (ret < 0) {
		error = errno;
		if (error == EINTR)
			goto again;

		fprintf(stderr, "Error, poll on TCP connect has failed: %s\n",
			strerror(error));
		fflush(stderr);
		*errp = error;
		return -1;
	}

	error = 0;
	slt = sizeof(error);
	ret = getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &slt);
	if (ret < 0) {
		error = errno;
		fprintf(stderr, "Error, failed to retrieve socket error: %s\n",
			strerror(error));
		fflush(stderr);
		*errp = error;
		return -1;
	}

	if (error != 0) {
		*errp = error;
		return -1;
	}
	return 0;
}

static int sysutil_connect(lua_State * L)
{
	size_t addrlen;
	lua_Integer l_int;
	const char * paddr;
	int ret, fd, port, addr_f, timeout;

	port = 0;
	addr_f = 0;
	addrlen = 0;
	paddr = NULL;
	timeout = 2500;
	ret = lua_gettop(L);
	if (ret < 4) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	/* get the connection timeout in milliseconds */
	l_int = 0;
	if (sysutil_isinteger(L, ret, 5, &l_int) && l_int > 0)
		timeout = (int) l_int;

	l_int = -1;
	/* get the socket file descriptor */
	if (sysutil_isinteger(L, ret, 1, &l_int) == 0)
		goto error;

	fd = (int) l_int;
	/* check for the socket file descriptor */
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	l_int = 0;
	/* get the address family type */
	if (sysutil_isinteger(L, ret, 2, &l_int) == 0)
		goto error;
	addr_f = (int) l_int;
	if (addr_f != AF_INET && addr_f != AF_INET6 && addr_f != AF_UNIX) {
		lua_pushnil(L);
		lua_pushinteger(L, EAFNOSUPPORT);
		return 2;
	}

	/* get the address as string */
	paddr = sysutil_isstring(L, ret, 3, &addrlen);
	if (addrlen == 0 || empty_str(paddr))
		goto error;

	l_int = -1;
	/* fetch the port number, not needed for AF_UNIX */
	if (sysutil_isinteger(L, ret, 4, &l_int) == 0) {
error:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	port = (int) l_int;
	if ((addr_f != AF_UNIX) && (port <= 0 || port >= 65536)) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	if (addr_f == AF_INET) {
		struct sockaddr_in addr;
		memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		ret = inet_pton(AF_INET, paddr, &addr.sin_addr);
		addr.sin_port = htons((unsigned short) port);
		if (ret != 1) {
			lua_pushnil(L);
			lua_pushinteger(L, EAFNOSUPPORT);
			return 2;
		}
		ret = connect(fd, (const struct sockaddr *) &addr, sizeof(addr));
	} else if (addr_f == AF_INET6) {
		struct sockaddr_in6 addr;
		memset(&addr, 0, sizeof(addr));
		addr.sin6_family = AF_INET6;
		ret = inet_pton(AF_INET6, paddr, &addr.sin6_addr);
		addr.sin6_port = htons((unsigned short) port);
		if (ret != 1) {
			lua_pushnil(L);
			lua_pushinteger(L, EAFNOSUPPORT);
			return 2;
		}
		ret = connect(fd, (const struct sockaddr *) &addr, sizeof(addr));
	} else /* if (addr_f == AF_UNIX) */ {
		struct sockaddr_un addr;
		memset(&addr, 0, sizeof(addr));
		addr.sun_family = AF_UNIX;
		memcpy(addr.sun_path, paddr,
			addrlen >= sizeof(addr.sun_path) ? sizeof(addr.sun_path) - 1 : addrlen);
		ret = connect(fd, (const struct sockaddr *) &addr, sizeof(addr));
	}

	if (ret < 0) {
		int err;
		ret = errno;
		if (ret != EINPROGRESS) {
			lua_pushnil(L);
			lua_pushinteger(L, ret);
			return 2;
		}

		err = 0;
		ret = tcp_connect_poll(fd, timeout, &err);
		if (ret < 0) {
			lua_pushnil(L);
			lua_pushinteger(L, err);
			return 2;
		}
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_copyfile(lua_State * L)
{
	int ntop, ret, error;
	uint64_t flen, csize;
	struct stat s_src, s_dst;
	const char * src, * dst;
	int f_src, f_dst;

	f_src = f_dst = -1;
	ntop = lua_gettop(L);
	src = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(src)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	dst = sysutil_isstring(L, ntop, 2, NULL);
	if (empty_str(dst)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	memset(&s_src, 0, sizeof(s_src));
	ret = stat(src, &s_src);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	if (!S_ISREG(s_src.st_mode)) {
		lua_pushnil(L);
		lua_pushinteger(L, EEXIST);
		return 2;
	}

	memset(&s_dst, 0, sizeof(s_dst));
	ret = stat(dst, &s_dst);
	if (ret == 0 &&
		s_src.st_dev == s_dst.st_dev &&
		s_src.st_ino == s_dst.st_ino) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	flen = (uint64_t) s_src.st_size;
	f_src = open(src, O_RDONLY | O_CLOEXEC);
	if (f_src < 0) {
		ret = errno;
		goto err0;
	}

	unlink(dst);
	f_dst = open(dst, O_WRONLY | O_CLOEXEC | O_TRUNC | O_CREAT, 0644);
	if (f_dst < 0) {
		ret = errno;
		close(f_src);
err0:
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	csize = 0;
	error = 0;
	while (csize < flen) {
		ssize_t ret;
		uint64_t chunk;

		chunk = flen - csize;
		if (chunk > 1048576)
			chunk = 1048576;

		ret = sendfile(f_dst, f_src, NULL, (size_t) chunk);
		if (ret < 0) {
			error = errno;
			break;
		}
		if (ret == 0) /* early EOF ? */
			break;
		csize += (uint64_t) ret;
	}

	close(f_src);
	if (error != 0) {
		close(f_dst);
		unlink(dst);
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	} else {
		fchmod(f_dst, s_src.st_mode);
		close(f_dst);
		lua_pushboolean(L, csize == flen);
		return 1;
	}
}

static int sysutil_common_delay(lua_State * L, int issec)
{
	int ret, error;
	int argc, nexti;
	lua_Integer luai;
	int64_t delaysec;
	struct timespec delay;
	pthread_mutex_t * lockp;

	error = 0;
	nexti = 2;
	lockp = NULL;
	delaysec = -1;
	ret = sysutil_checkstack(L, 2);
	if (ret < 0)
		return 0;

	argc = lua_gettop(L);
	if (argc <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	luai = 0;
	ret = sysutil_isinteger(L, argc, 1, &luai);
	if (ret == 0) {
		if (lua_type(L, 1) != LUA_TNUMBER) {
			lua_pushnil(L);
			lua_pushinteger(L, EINVAL);
			return 2;
		}
		delaysec = (int64_t) lua_tonumber(L, 1);
	} else
		delaysec = (int64_t) luai;

	if (delaysec == 0) {
		lua_pushinteger(L, 0);
		return 1;
	}

	if (delaysec < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (issec != 0) {
		delay.tv_sec = (time_t) delaysec;
		delay.tv_nsec = 0;
	} else {
		delay.tv_sec = (time_t) (delaysec / 1000);
		delay.tv_nsec = (long) ((delaysec % 1000) * 1000000);
	}

	if (argc >= 2 && lua_type(L, 2) == LUA_TBOOLEAN) {
		struct timespec nowt;
		if (delay.tv_sec > 0 && lua_toboolean(L, 2)) {
			nowt.tv_sec = 0;
			nowt.tv_nsec = 0;
			ret = clock_gettime(CLOCK_REALTIME, &nowt);
			if (ret == 0 && nowt.tv_nsec > 0) {
				delay.tv_sec -= 1;
				delay.tv_nsec = 1000000000 - nowt.tv_nsec;
			}
		}
		nexti++;
	}

	if (argc >= nexti) {
		unsigned long lockptr = 0ul;
		const char * mlock = sysutil_isstring(L, argc, nexti, NULL);
		if (mlock && mlock[0]) {
			errno = 0;
			lockptr = strtoul(mlock, NULL, 0);
			error = errno;
			if (error || lockptr == ULONG_MAX) {
				lockptr = 0;
				fprintf(stderr, "Error, invalid mutex pointer: %s\n", mlock);
				fflush(stderr);
			}
		}
		lockp = (pthread_mutex_t *) lockptr;
	}

	ret = lockp ? pthread_mutex_unlock(lockp) : 0;
	if (ret != 0) {
		fprintf(stderr, "Error, failed to release mutex %p: %d\n",
			lockp, ret);
		fflush(stderr);
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	error = 0;
	ret = nanosleep(&delay, NULL);
	if (ret == -1)
		error = errno;

	ret = lockp ? pthread_mutex_lock(lockp) : 0;
	if (ret != 0) {
		fprintf(stderr, "Error, failed to acquire mutex %p: %d\n",
			lockp, ret);
		fflush(stderr);
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, error);
	return 1;
}

static int sysutil_delay(lua_State * L)
{
	return sysutil_common_delay(L, 1);
}

static int sysutil_dirname(lua_State * L)
{
	int ntop;
	size_t len;
	const char * fpath;
	char * newpath, * r;

	len = 0;
	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, &len);
	if (len == 0 || empty_str(fpath)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	newpath = (char *) malloc(len + 1);
	if (newpath == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	memcpy(newpath, fpath, len);
	newpath[len] = '\0';
	r = dirname(newpath);
	if (r != NULL) {
		lua_pushstring(L, r);
		free(newpath);
		return 1;
	}

	free(newpath);
	lua_pushnil(L);
	lua_pushinteger(L, EINVAL);
	return 2;
}

static int sysutil_dup(lua_State * L)
{
	lua_Integer l_int;
	int oldfd, ntop, ret;

	ret = -1;
	oldfd = -1;
	l_int = (lua_Integer) -1l;

	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &l_int) != 0)
		oldfd = (int) l_int;
	if (oldfd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (sysutil_isinteger(L, ntop, 2, &l_int) != 0) {
		int newfd = (int) l_int;
		if (sysutil_isinteger(L, ntop, 3, &l_int) != 0) {
			ret = dup3(oldfd, newfd, (int) l_int);
		} else {
			ret = dup2(oldfd, newfd);
		}
	} else {
		ret = dup(oldfd);
	}
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_execvp(lua_State * L)
{
	int argc, ntop, ret, idx;
	char * args[APPUTIL_MAXARGS + 1];

	argc = 0;
	ret = LUA_TNONE;
	ntop = lua_gettop(L);
	if (ntop >= 1)
		ret = lua_type(L, 1);

	if (ret == LUA_TSTRING) {
		memset(args, 0, sizeof(char *) * (APPUTIL_MAXARGS + 1));
		for (idx = 1; idx <= ntop; ++idx) {
			char * arg1;
			size_t arglen;
			const char * arg;

			if (idx > APPUTIL_MAXARGS)
				break;
			if (lua_type(L, idx) != LUA_TSTRING)
				break;

			arglen = 0;
			arg = lua_tolstring(L, idx, &arglen);
			if (arg == NULL) {
				fputs("Error, cannot fetch string from stack!\n", stderr);
				fflush(stderr);
				continue;
			}

			arg1 = (char *) malloc(arglen + 1);
			if (arg1 == NULL) {
				fprintf(stderr, "Error, system out of memory: %zu\n", arglen);
				fflush(stderr);
				break;
			}

			if (arglen > 0)
				memcpy(arg1, arg, arglen);
			arg1[arglen] = '\0';
			args[argc++] = arg1;
		}
	} else if (ret == LUA_TTABLE) {
		memset(args, 0, sizeof(char *) * (APPUTIL_MAXARGS + 1));
		for (idx = 1; idx <= APPUTIL_MAXARGS; ++idx) {
			char * arg1;
			size_t arglen;
			const char * arg;

			lua_pushinteger(L, idx);
			lua_gettable(L, 1);
			if (lua_type(L, -1) != LUA_TSTRING)
				break;

			arglen = 0;
			arg = lua_tolstring(L, -1, &arglen);
			if (arg == NULL)
				break;

			arg1 = (char *) malloc(arglen + 1);
			if (arg1 == NULL) {
				fprintf(stderr, "Error, system out of memory: %zu\n", arglen);
				fflush(stderr);
				break;
			}

			if (arglen > 0)
				memcpy(arg1, arg, arglen);
			arg1[arglen] = '\0';
			args[argc++] = arg1;
			lua_settop(L, ntop);
		}
	} else {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (ntop != lua_gettop(L))
		lua_settop(L, ntop);

	if (argc == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	execvp(args[0], args);
	ret = errno;
	free_stra(args, APPUTIL_MAXARGS);
	lua_pushnil(L);
	lua_pushinteger(L, ret);
	return 2;
}

static int sysutil_exit(lua_State * L)
{
	int is_exit, ntop;
	lua_Integer l_int;

	l_int = 0;
	is_exit = 0;
	ntop = lua_gettop(L);
	sysutil_isinteger(L, ntop, 1, &l_int);
	if (ntop >= 2 && lua_type(L, 2) == LUA_TBOOLEAN)
		is_exit = lua_toboolean(L, 2);

	if (is_exit != 0)
		_exit((int) l_int);
	else
		exit((int) l_int);

	lua_pushnil(L);
	lua_pushinteger(L, EINTR);
	return 2;
}

static int sysutil_exitval(lua_State * L)
{
	int eval, ntop;
	lua_Integer luai;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	luai = 0;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	eval = (int) luai;
	if (WIFEXITED(eval)) {
		lua_pushboolean(L, 1);
		luai = (lua_Integer) WEXITSTATUS(eval);
		lua_pushinteger(L, luai);
		return 2;
	}

	if (WIFSIGNALED(eval)) {
		lua_pushboolean(L, 0);
		luai = (lua_Integer) WTERMSIG(eval);
		lua_pushinteger(L, luai);
		return 2;
	}

	lua_pushnil(L);
	lua_pushinteger(L, ERANGE);
	return 2;
}

static int sysutil_fcntl(lua_State * L)
{
	lua_Integer lint;
	int fd, opval, ret, ntop;
	unsigned long arg2;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	lint = -1;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &lint) == 0)
		goto err0;

	fd = (int) lint;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	lint = 0;
	if (sysutil_isinteger(L, ntop, 2, &lint) == 0) {
err0:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	opval = (int) lint;

	lint = 0;
	sysutil_isinteger(L, ntop, 3, &lint);
	arg2 = (unsigned long) lint;

	errno = 0;
	ret = fcntl(fd, opval, arg2);
	if (ret == -1) {
		ret = errno;
		lua_pushboolean(L, 0);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_fork(lua_State * L)
{
	pid_t p;
	int is_vfork;

	is_vfork = 0;
	if (lua_gettop(L) >= 1 && lua_type(L, 1) == LUA_TBOOLEAN)
		is_vfork = lua_toboolean(L, 1);

	if (is_vfork != 0)
		p = vfork();
	else
		p = fork();

	if (p < 0) {
		int error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}
	sysutil_push_uint(L, (uint64_t) p);
	return 1;
}

static int sysutil_getcwd(lua_State * L)
{
	char * dir, * rdir;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	dir = (char *) calloc(0x1, APPUTIL_BUFSIZE);
	if (dir == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	rdir = getcwd(dir, APPUTIL_BUFSIZE - 1);
	if (rdir == NULL) {
		int error = errno;
		free(dir);
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	lua_pushstring(L, rdir);
	free(dir);
	return 1;
}

static int sysutil_getenv(lua_State * L)
{
	int ntop;
	const char * envp;
	const char * valp;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	envp = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(envp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	valp = getenv(envp);
	if (valp == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOENT);
		return 2;
	}

	lua_pushstring(L, valp);
	return 1;
}

static int sysutil_getid(lua_State * L)
{
	unsigned long pid;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;
#if 1
	pid = (unsigned long) syscall(SYS_gettid, 0ul, 0ul);
#else
	pid = (unsigned long) gettid();
#endif

	sysutil_push_int(L, (int64_t) pid);
	sysutil_push_uint(L, (uint64_t) pthread_self());
	return 2;
}

static int sysutil_getpeername(lua_State * L)
{
	socklen_t slt;
	lua_Integer l_int;
	int ret, fd, ntop;
	struct sockaddr_storage addr;

	ntop = lua_gettop(L);
	if (ntop <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	l_int = -1;
	if (sysutil_isinteger(L, ntop, 1, &l_int) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	slt = sizeof(addr);
	memset(&addr, 0, sizeof(addr));
	ret = getpeername(fd, (struct sockaddr *) &addr, &slt);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	return sysutil_pushaddr(L, (char *) &addr, slt, 0);
}

static int sysutil_getpid(lua_State * L)
{
	pid_t pid;
	if (sysutil_checkstack(L, 1) < 0)
		return 0;

	pid = getpid();
	sysutil_push_int(L, (int64_t) pid);
	return 1;
}

static int sysutil_getppid(lua_State * L)
{
	pid_t pid;
	if (sysutil_checkstack(L, 1) < 0)
		return 0;

	pid = getppid();
	sysutil_push_int(L, (int64_t) pid);
	return 1;
}

static int sysutil_getrandom(lua_State * L)
{
	lua_Integer int_l;
	unsigned char * d;
	int ntop, asint;
	unsigned int gflags;
	size_t dlen, maplen;
	const char * mapstr;

	asint = 0;
	gflags = 0;
	mapstr = NULL;
	maplen = 0;
	int_l = (lua_Integer) -1l;

	ntop = lua_gettop(L);
	sysutil_isinteger(L, ntop, 1, &int_l);
	if (int_l <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	dlen = (size_t) int_l;
	if (ntop >= 2) {
		int type = lua_type(L, 2);
		if (type == LUA_TBOOLEAN)
			asint = lua_toboolean(L, 2);
		else if (type == LUA_TSTRING)
			mapstr = lua_tolstring(L, 2, &maplen);
	}
	d = (unsigned char *) malloc(dlen);
	if (d == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	int_l = (lua_Integer) -1l;
	sysutil_isinteger(L, ntop, 3, &int_l);
	if (int_l > 0)
		gflags = (unsigned int) int_l;
	if (getrandom(d, dlen, gflags) < 0) {
		int error = errno;
		free(d);
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	if (asint != 0) {
		size_t i;
		uint64_t val = 0;
		if (dlen >= 8) {
			free(d);
			lua_pushnil(L);
			lua_pushinteger(L, EFAULT);
			return 2;
		}

		for (i = 0; i < dlen; ++i)
			val = (val << 8) | (uint64_t) d[i];
		free(d);
		sysutil_push_uint(L, val);
		return 1;
	}

	if (mapstr && maplen >= 1) {
		size_t i;
		unsigned int mlen;
		char * e = (char *) malloc(dlen);
		if (e == NULL) {
			lua_pushnil(L);
			lua_pushinteger(L, ENOMEM);
			free(d);
			return 2;
		}

		mlen = (unsigned int) maplen;
		for (i = 0; i < dlen; i++) {
			unsigned int offs;
			offs = (unsigned int) d[i];
			e[i] = mapstr[offs % mlen];
		}
		lua_pushlstring(L, e, dlen);
		free(e);
	} else {
		lua_pushlstring(L, (const char *) d, dlen);
	}
	free(d);
	return 1;
}

static int sysutil_getrlimit(lua_State * L)
{
	int what, ret;
	lua_Integer luai;
	struct rlimit rl;

	luai = 0;
	what = -1;
	ret = lua_gettop(L);
	if (sysutil_isinteger(L, ret, 1, &luai))
		what = (int) luai;
	if (what == -1) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	rl.rlim_cur = 0;
	rl.rlim_max = 0;
	ret = getrlimit(what, &rl);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	sysutil_push_int(L, (int64_t) rl.rlim_cur);
	sysutil_push_int(L, (int64_t) rl.rlim_max);
	return 2;
}

static int sysutil_getsid(lua_State * L)
{
	pid_t pid;
	lua_Integer int_l;

	int_l = 0;
	sysutil_isinteger(L, lua_gettop(L), 1, &int_l);
	if (int_l < 0)
		int_l = 0;

	pid = getsid((pid_t) int_l);
	if (pid < 0) {
		int error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	sysutil_push_uint(L, (uint64_t) pid);
	return 1;
}

static int sysutil_getsockname(lua_State * L)
{
	socklen_t slt;
	lua_Integer l_int;
	int ret, fd, ntop;
	struct sockaddr_storage addr;

	l_int = -1;
	ntop = lua_gettop(L);
	if (ntop < 1) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (sysutil_isinteger(L, ntop, 1, &l_int) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	slt = sizeof(addr);
	memset(&addr, 0, sizeof(addr));
	ret = getsockname(fd, (struct sockaddr *) &addr, &slt);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	return sysutil_pushaddr(L, (char *) &addr, slt, 0);
}

static int sysutil_getsockopt(lua_State * L)
{
	int fd, ret;
	socklen_t optlen;
	lua_Integer l_int;
	int level, optval;

	optval = 0;
	ret = lua_gettop(L);
	if (ret < 3) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	l_int = -1;
	/* get socket file descriptor */
	if (sysutil_isinteger(L, ret, 1, &l_int) == 0)
		goto err0;
	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	/* the socket level we're manipulating */
	if (sysutil_isinteger(L, ret, 2, &l_int) == 0)
		goto err0;
	level = (int) l_int;

	l_int = 0;
	/* the socket option we're manipulating */
	if (sysutil_isinteger(L, ret, 3, &l_int) == 0) {
err0:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	optlen = sizeof(optval);
	ret = getsockopt(fd, level, (int) l_int, &optval, &optlen);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	lua_pushinteger(L, optval);
	return 2;
}

static int sysutil_glob(lua_State * L)
{
	glob_t gt;
	lua_Integer luai;
	int flags, ntop, ret;
	const char * pattern;

	flags = 0;
	pattern = NULL;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	pattern = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(pattern)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		flags = (int) luai;

	memset(&gt, 0, sizeof(gt));
	ret = glob(pattern, flags, NULL, &gt);
	if (ret != 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	do {
		size_t idx;
		int jdx = 0;

		ntop = lua_gettop(L);
		lua_createtable(L, (int) (gt.gl_pathc + 1), 0);
		for (idx = 0; idx < gt.gl_pathc; ++idx) {
			const char * pathv = gt.gl_pathv[idx];
			if (pathv && pathv[0]) {
				lua_pushinteger(L, ++jdx);
				lua_pushstring(L, pathv);
				lua_settable(L, -3);
			}
		}

		if (jdx == 0) {
			globfree(&gt);
			lua_settop(L, ntop);
			lua_pushnil(L);
			lua_pushinteger(L, EINVAL);
			return 2;
		}
	} while (0);

	globfree(&gt);
	return 1;
}

static int sysutil_inotify(lua_State * L)
{
	lua_Integer luai;
	unsigned int imask;
	int tmpval, ret, ifd, ntop;
	int i, timeout, * pfds;
	struct pollfd ipoll;

	ifd = -1;
	luai = 0;
	pfds = NULL;

	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai))
		imask = (unsigned int) luai;
	else
		imask = IN_MODIFY | IN_MOVE | IN_DELETE_SELF;

	ret = sysutil_isinteger(L, ntop, 2, &luai);
	if (ret == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	timeout = (int) luai;

	tmpval = (ntop >= 3) ? lua_type(L, 3) : -1;
	if (tmpval != LUA_TSTRING) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ifd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	if (ifd < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	pfds = (int *) malloc(512 * sizeof(int));
	if (pfds == NULL)
		goto err0;
	memset(pfds, 0xff, 512 * sizeof(int));

	for (i = 3; i < 512; ++i) {
		size_t len;
		const char * filp;
		ret = lua_type(L, i);
		if (ret != LUA_TSTRING)
			break;

		len = 0;
		filp = lua_tolstring(L, i, &len);
		if (filp && len > 0) {
			ret = inotify_add_watch(ifd, filp, imask);
			if (ret < 0)
				goto err0;
			pfds[i] = ret;
		}
	}

	ipoll.fd = ifd;
	ipoll.events = POLLIN;
	ipoll.revents = 0;
	ret = poll(&ipoll, 0x1, timeout);
	if (ret < 0)
		goto err0;

	if (ret == 0) {
		free(pfds);
		close(ifd);
		lua_pushnil(L);
		lua_pushinteger(L, ETIMEDOUT);
		return 2;
	}

	if (sysutil_inotify_read(L, ifd, pfds, ntop + 1) <= 0)
		goto err0;
	free(pfds);
	close(ifd);
	return 1;

err0:
	ret = errno;
	if (pfds != NULL)
		free(pfds);
	if (ifd != -1)
		close(ifd);
	lua_settop(L, ntop);
	lua_pushnil(L);
	lua_pushinteger(L, ret);
	return 2;
}

static int sysutil_ioctl(lua_State * L)
{
	lua_Integer int_l;
	int ntop, fd, ret;
	unsigned long opval;
	size_t vsize;
	char * valnew;
	const char * valptr;

	int_l = (lua_Integer) -1l;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &int_l) == 0 || int_l < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}
	fd = (int) int_l;

	int_l = (lua_Integer) -1l;
	if (sysutil_isinteger(L, ntop, 2, &int_l) == 0 || int_l == -1l) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	opval = (unsigned long) int_l;

	vsize = 0;
	valnew = NULL;
	valptr = sysutil_isstring(L, ntop, 3, &vsize);
	if (valptr && vsize > 0) {
		valnew = (char *) malloc(vsize + 1);
		if (valnew == NULL) {
			lua_pushnil(L);
			lua_pushinteger(L, ENOMEM);
			return 2;
		}
		memcpy(valnew, valptr, vsize);
		valnew[vsize] = '\0';
	}

	ret = ioctl(fd, opval, valnew);
	if (ret < 0) {
		ret = errno;
		free(valnew);
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	if (valnew != NULL) {
		lua_pushlstring(L, valnew, vsize);
		free(valnew);
		return 2;
	}
	return 1;
}

#define SYSUTIL_KILL       0
#define SYSUTIL_KILLID     1
#define SYSUTIL_KILLPG     2

static int sysutil_kill_common(lua_State * L, int killwhat)
{
	lua_Integer luai;
	unsigned long pid;
	int ntop, signo, error;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	luai = 0;
	signo = 0;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	error = 0;
	pid = (unsigned long) luai;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		signo = (int) luai;

	switch (killwhat) {
	case SYSUTIL_KILL:
		if (kill((pid_t) pid, signo) == -1)
			error = errno;
		break;

	case SYSUTIL_KILLID:
		error = pthread_kill((pthread_t) pid, signo);
		break;

	case SYSUTIL_KILLPG:
		if (killpg((pid_t) pid, signo) == -1)
			error = errno;
		break;

	default:
		error = EINVAL;
		break;
	}

	if (error != 0) {
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	lua_pushinteger(L, error);
	return 1;
}

static int sysutil_kill(lua_State * L)
{
	return sysutil_kill_common(L, SYSUTIL_KILL);
}

static int sysutil_killid(lua_State * L)
{
	return sysutil_kill_common(L, SYSUTIL_KILLID);
}

static int sysutil_killpg(lua_State * L)
{
	return sysutil_kill_common(L, SYSUTIL_KILLPG);
}

static int sysutil_listen(lua_State * L)
{
	lua_Integer luai;
	int fd, back_log, ret;

	fd = -1;
	back_log = 128;
	ret = lua_gettop(L);
	if (ret <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	luai = -1;
	if (sysutil_isinteger(L, ret, 1, &luai))
		fd = (int) luai;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	if (sysutil_isinteger(L, ret, 2, &luai)) {
		back_log = (int) luai;
		if (back_log < 0)
			back_log = 128;
	}

	ret = listen(fd, back_log);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_lockfile(lua_State * L)
{
	size_t msglen;
	lua_Integer l_int;
	struct timespec spec;
	int fd, timeout, ntop;
	const char * filp, * msgptr;

	fd = -1;
	msglen = 0;
	timeout = -1;

	ntop = lua_gettop(L);
	filp = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(filp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	l_int = -1;
	if (sysutil_isinteger(L, ntop, 3, &l_int))
		timeout = (int) l_int;

	fd = open(filp, O_RDWR | O_CLOEXEC | O_CREAT | O_EXCL, 0644);
	if (fd == -1) {
		int error;

		error = errno;
		if (error != EEXIST) {
			lua_pushnil(L);
			lua_pushinteger(L, error);
			return 2;
		}

		spec.tv_sec = 0; /* delay 0.1 second */
		spec.tv_nsec = 100 * 1000000;
		nanosleep(&spec, NULL);
		fd = open(filp, O_RDWR | O_CLOEXEC);
		if (fd == -1) {
			error = errno;
			lua_pushnil(L);
			lua_pushinteger(L, error);
			return 2;
		}
	}

	spec.tv_sec = 0;
	spec.tv_nsec = 0;
	if (timeout > 0)
		clock_gettime(CLOCK_BOOTTIME, &spec);

	for (;;) {
		int error, ret;
		int64_t flow;
		struct timespec nowt;
		ret = flock(fd, LOCK_EX | (timeout > 0 ? LOCK_NB : 0));
		if (ret == 0)
			break;

		error = errno;
		if (error == EINTR)
			continue;

		if (timeout <= 0) {
			close(fd);
			lua_pushnil(L);
			lua_pushinteger(L, error);
			return 2;
		}

		nowt.tv_sec = 0; nowt.tv_nsec = 0;
		clock_gettime(CLOCK_BOOTTIME, &nowt);
		flow = (int64_t) (nowt.tv_sec - spec.tv_sec);
		flow = flow * 1000 + (int64_t) ((nowt.tv_nsec - spec.tv_nsec) / 1000000);
		if (flow >= (int64_t) timeout) {
			close(fd);
			lua_pushnil(L);
			lua_pushinteger(L, ETIMEDOUT);
			return 2;
		}

		nowt.tv_sec = 0;
		nowt.tv_nsec = 200 * 1000000;
		nanosleep(&nowt, NULL);
	}

	msgptr = sysutil_isstring(L, ntop, 2, &msglen);
	if (msgptr != NULL && msglen > 0) {
		if (ftruncate(fd, 0) == 0)
			lseek(fd, 0, SEEK_SET);
		if (write(fd, msgptr, msglen) == (ssize_t) msglen) {
			fsync(fd);
		}
	}

	lua_pushinteger(L, fd);
	return 1;
}

static int sysutil_lseek(lua_State * L)
{
	off_t offs, off1;
	lua_Integer l_int;
	int pfd, where, ntop;

	offs = 0;
	where = SEEK_SET;
	pfd = -1;
	ntop = lua_gettop(L);
	if (ntop <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	l_int = -1;
	if (sysutil_isinteger(L, ntop, 1, &l_int))
		pfd = (int) l_int;
	if (pfd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	l_int = 0;
	if (sysutil_isinteger(L, ntop, 2, &l_int))
		offs = (off_t) l_int;

	l_int = 0;
	if (sysutil_isinteger(L, ntop, 3, &l_int))
		where = (int) l_int;

	if (where != SEEK_SET && where != SEEK_CUR && where != SEEK_END) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	off1 = lseek(pfd, offs, where);
	if (off1 == (off_t) -1l) {
		int error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	sysutil_push_int(L, (int64_t) off1);
	return 1;
}

static int sysutil_mdelay(lua_State * L)
{
	return sysutil_common_delay(L, 0);
}

static int create_dirs(char ** dirs, int dnum, mode_t mode, size_t dirlen)
{
	int ret, num;
	char * dpath;
	size_t curlen;
	struct stat dst;

	curlen = 0;
	dirlen += 128;
	dpath = (char *) malloc(dirlen);
	if (dpath == NULL)
		return -1;

	/* the first directory should be current directory or '/' */
	strncpy(dpath, dirs[0], dirlen);
	curlen = strlen(dpath);

	for (num = 1; num < dnum; ++num) {
		int error;
		size_t len;
		const char * d;

		len = 0;
		d = dirs[num];
		if (d != NULL)
			len = strlen(d);
		if (len == 0)
			break;

		dpath[curlen++] = '/';
		memcpy(dpath + curlen, d, len);
		curlen += len;
		dpath[curlen] = '\0';

		dst.st_mode = 0;
		ret = stat(dpath, &dst);
		if (ret < 0) {
			error = errno;
			if (error != ENOENT) {
				free(dpath);
				errno = error;
				return -1;
			}
			/* fprintf(stdout, "Creating directory: %s...\n", dpath);
			fflush(stdout); */
			ret = mkdir(dpath, mode);
		} else if (!S_ISDIR(dst.st_mode)) {
			free(dpath);
			errno = ENOTDIR;
			return -1;
		}

		if (ret < 0) {
			error = errno;
			free(dpath);
			errno = error;
			return -1;
		}
	}

	free(dpath);
	return 0;
}

static int split_dirs(const char * dpath, size_t dlen, char ** pdirs, int maxdirs)
{
	int dnum;
	char origdir[2];
	char * path, * next;

	path = sysutil_strdup(dpath, dlen);
	if (path == NULL)
		return -1;

	origdir[0] = path[0] != '/' ? '.' : '/';
	origdir[1] = '\0';
	pdirs[0] = sysutil_strdup(origdir, 1);
	if (pdirs[0] == NULL) {
		free(path);
		errno = ENOMEM;
		return -1;
	}

	dnum = 1;
	next = path;
	for (;;) {
		char cha;
		char * nextdir;

		/* consume consecutive '/' characters */
		for (;;) {
			cha = *next;
			if (cha != '/')
				break;
			next++;
		}
		if (cha == '\0')
			break;

		/* next directory name starts here */
		nextdir = next;

		/* skip until '/' character is found */
		for (;;) {
			cha = *next;
			if (cha == '/' || cha == '\0')
				break;
			next++;
		}

		pdirs[dnum] = sysutil_strdup(nextdir, (size_t) (next - nextdir));
		if (pdirs[dnum] == NULL) {
			free(path);
			free_stra(pdirs, dnum);
			errno = ENOMEM;
			return -1;
		}
		/* fprintf(stdout, "Split directory: %d => %s\n", dnum, pdirs[dnum]);
		fflush(stdout); */

		dnum++;
		if (dnum >= maxdirs) {
			if (cha != '\0') {
				free(path);
				free_stra(pdirs, dnum);
				errno = ENAMETOOLONG;
				return -1;
			}
			break;
		}
		if (cha == '\0')
			break;
	}

	free(path);
	return dnum;
}

static int sysutil_mkdir(lua_State * L)
{
	mode_t mode;
	int ret, ntop, error;
	lua_Integer luai;
	const char * dirp;
	char * dirs[100];
	size_t maxlen;

	error = 0;
	dirp = NULL;
	mode = 0755;
	maxlen = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	dirp = sysutil_isstring(L, ntop, 1, &maxlen);
	if (empty_str(dirp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		mode = (mode_t) luai;
	if (ntop <= 2 || lua_toboolean(L, 3) == 0) {
		ret = mkdir(dirp, mode);
		if (ret < 0) {
			error = errno;
			lua_pushnil(L);
			lua_pushinteger(L, error);
			return 2;
		}
		lua_pushinteger(L, ret);
		return 1;
	}

	/* we need to recursively create parent directories */
	memset(dirs, 0, 100 * sizeof(char *));

	/* split the directory first */
	ret = split_dirs(dirp, maxlen, dirs, 99);
	if (ret < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	/* create the list of directories one by one */
	ret = create_dirs(dirs, 99, mode, maxlen);
	if (ret < 0) {
		error = errno;
		lua_pushnil(L);
	}
	lua_pushinteger(L, (ret < 0) ? error : ret);
	free_stra(dirs, 99);
	return (ret < 0) ? 2 : 1;
}

static int sysutil_mkfifo(lua_State * L)
{
	mode_t mode;
	int ret, ntop;
	lua_Integer luai;
	const char * fpath;

	fpath = NULL;
	mode = 0755;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(fpath)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		mode = (mode_t) luai;

	ret = mkfifo(fpath, mode);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_mount(lua_State * L)
{
	lua_Integer mflags;
	int ret, ntop;
	const char * src, * dst, * fstype;
	const char * optstr;

	fstype = NULL;
	mflags = 0;
	ntop = lua_gettop(L);

	src = sysutil_isstring(L, ntop, 1, NULL);
	dst = sysutil_isstring(L, ntop, 2, NULL);
	if (empty_str(dst)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	fstype = sysutil_isstring(L, ntop, 3, NULL);
	if (sysutil_isinteger(L, ntop, 4, &mflags) == 0)
		mflags = 0;

	optstr = sysutil_isstring(L, ntop, 5, NULL);
	ret = mount(src, dst, fstype, (unsigned long) mflags, optstr);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_mountpoint(lua_State * L)
{
	int ntop;
	size_t mlen;
	const char * fpath;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	mlen = 0;
	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, &mlen);
	if (mlen == 0 || empty_str(fpath)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	lua_pushboolean(L, appf_mountpoint(fpath) == 0);
	return 1;
}

static int sysutil_multicast(lua_State * L)
{
	lua_Integer luai;
	int fd, ntop, ret;
	unsigned int netidx;
	const char * strptr;
	struct ip_mreqn ipmr;

	fd = -1;
	luai = -1;
	netidx = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai))
		fd = (int) luai;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	strptr = sysutil_isstring(L, ntop, 2, NULL);
	memset(&ipmr, 0, sizeof(ipmr));
	if (strptr == NULL ||
		inet_pton(AF_INET, strptr, &ipmr.imr_multiaddr.s_addr) != 1) {
		lua_pushnil(L);
		lua_pushinteger(L, EAFNOSUPPORT);
		return 2;
	}

	strptr = sysutil_isstring(L, ntop, 3, NULL);
	if (strptr != NULL)
		netidx = if_nametoindex(strptr);
	if (netidx == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ENODEV);
		return 2;
	}
	ipmr.imr_ifindex = (int) netidx;

	strptr = sysutil_isstring(L, ntop, 4, NULL);
	if (strptr && strptr[0] &&
		inet_pton(AF_INET, strptr, &ipmr.imr_address.s_addr) != 1)
		ipmr.imr_address.s_addr = INADDR_ANY;

	ret = setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &ipmr, sizeof(ipmr));
	if (ret == 0)
		ret = setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &ipmr, sizeof(ipmr));
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_nonblock(lua_State * L)
{
	return sysutil_fcntl_common(L, F_GETFL, F_SETFL, O_NONBLOCK);
}

static int sysutil_nslookup(lua_State * L)
{
	lua_Integer iptype;
	int ret, ntop, num;
	const char * hoststr;
	char addr_list[10][50];
	struct addrinfo * addrs, * addrp;

	ntop = lua_gettop(L);
	hoststr = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(hoststr)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	addrs = NULL;
	ret = getaddrinfo(hoststr, NULL, NULL, &addrs);
	if (ret != 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	num = 0;
	iptype = 0x3;
	memset(addr_list, 0, sizeof(addr_list));
	sysutil_isinteger(L, ntop, 2, &iptype);
	for (addrp = addrs; addrp != NULL; addrp = addrp->ai_next) {
		char addr[50];

		memset(addr, 0, sizeof(addr));
		if (addrp->ai_family == AF_INET && (iptype & 0x1) != 0) {
			const struct sockaddr_in * p;
			p = (const struct sockaddr_in *) addrp->ai_addr;
			inet_ntop(AF_INET, &p->sin_addr, addr, sizeof(addr) - 1);
		} else if (addrp->ai_family == AF_INET6 && (iptype & 0x2) != 0) {
			const struct sockaddr_in6 * p;
			p = (const struct sockaddr_in6 *) addrp->ai_addr;
			inet_ntop(AF_INET6, &p->sin6_addr, addr, sizeof(addr) - 1);
		}

		if (addr[0] != '\0') {
			int idx, isdup = 0;
			for (idx = 0; idx < num; ++idx) {
				if (strcmp(addr_list[idx], addr) == 0) {
					isdup = 1;
					break;
				}
			}
			if (isdup == 0) {
				snprintf(addr_list[num], sizeof(addr_list[num]),
					"%s", addr);
				num++;
			}
		}
		if (num >= 10)
			break;
	}

	freeaddrinfo(addrs);
	if (num == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	lua_createtable(L, num + 1, 0);
	for (ret = 0; ret < num; ++ret) {
		lua_pushstring(L, addr_list[ret]);
		lua_rawseti(L, ntop + 1, (lua_Integer) (ret + 1));
	}
	return 1;
}

static int sysutil_open(lua_State * L)
{
	mode_t mode;
	lua_Integer luai;
	const char * filp;
	int fd, ntop, flags;

	fd = -1;
	mode = (mode_t) 0644;
	flags = O_RDONLY | O_CLOEXEC;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	filp = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(filp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		flags = (int) luai;
	if (sysutil_isinteger(L, ntop, 3, &luai))
		mode = (mode_t) luai;

	fd = open(filp, flags, mode);
	if (fd == -1) {
		fd = errno;
		lua_pushnil(L);
		lua_pushinteger(L, fd);
		return 2;
	}

	lua_pushinteger(L, fd);
	return 1;
}

static int sysutil_pipe(lua_State * L)
{
	lua_Integer luai;
	int fds[2], ret;

	luai = 0;
	if (sysutil_isinteger(L, lua_gettop(L), 1, &luai) == 0)
		luai = 0;

	fds[0] = fds[1] = -1;
	ret = pipe2(fds, (int) luai);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, (lua_Integer) fds[0]);
	lua_pushinteger(L, (lua_Integer) fds[1]);
	return 2;
}

static int sysutil_pivot_root(lua_State * L)
{
	int ret;
	size_t plen;
	const char * new_path, * put_path;

	plen = 0;
	ret = lua_gettop(L);
	new_path = sysutil_isstring(L, ret, 1, &plen);
	if (new_path == NULL || plen == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	put_path = sysutil_isstring(L, ret, 2, &plen);
	if (put_path == NULL || plen == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ret = syscall(SYS_pivot_root, new_path, put_path);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_poll(lua_State * L)
{
	lua_Integer l_int;
	struct pollfd pfds[128];
	int ret, timeout, numfds, i, ntop;

	l_int = 0;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 2, &l_int) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	timeout = (int) l_int;

	ret = lua_type(L, 1);
	if (ret != LUA_TTABLE) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	numfds = 0;
	lua_pushnil(L);
	while (lua_next(L, 1) != 0) {
		int fd;

		l_int = -1;
		if (sysutil_isinteger(L, ntop + 1, ntop + 1, &l_int) == 0)
			break;
		fd = (int) l_int;
		if (fd < 0) {
			lua_settop(L, ntop + 1);
			continue;
		}

		l_int = 0;
		if (sysutil_isinteger(L, ntop + 2, ntop + 2, &l_int) == 0)
			break;
		if ((l_int & 0xffff) == 0) {
			lua_settop(L, ntop + 1);
			continue;
		}

		pfds[numfds].fd = fd;
		pfds[numfds].events = (short) l_int;
		pfds[numfds].revents = 0;
		if (++numfds >= 128)
			break;
		lua_settop(L, ntop + 1);
	}

	lua_settop(L, ntop);
	if (numfds == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	ret = poll(pfds, (nfds_t) numfds, timeout);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	if (ret == 0) {
		ret = ETIMEDOUT;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	ret = 0;
	for (i = 0; i < numfds; ++i) {
		if (pfds[i].revents != 0)
			ret++;
	}

	if (ret == 0) {
		ret = EFAULT;
		fprintf(stderr, "Fatal error, poll has returned zero event: %d\n", numfds);
		fflush(stderr);
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_createtable(L, 0, ret + 1);
	for (i = 0; i < numfds; ++i) {
		if (pfds[i].revents != 0) {
			lua_pushinteger(L, (lua_Integer) pfds[i].revents);
			lua_rawseti(L, ntop + 1, pfds[i].fd);
		}
	}

	if ((ntop + 1) != lua_gettop(L))
		lua_settop(L, ntop + 1);
	return 1;
}

static int sysutil_read(lua_State * L)
{
	ssize_t rl1;
	lua_Integer luai;
	size_t flen, maxlen;
	unsigned char * fild;
	int ntop, fd;
	const char * fpath;

	fd = -1;
	luai = -1;
	fild = NULL;
	flen = APPUTIL_BUFSIZE;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	if (ntop <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	fpath = sysutil_isstring(L, ntop, 1, NULL);
	if (fpath != NULL /* && fpath[0] != '\0' */) {
		fd = open(fpath, O_RDONLY | O_CLOEXEC);
		if (fd == -1) {
			int error = errno;
			lua_pushnil(L);
			lua_pushinteger(L, error);
			return 2;
		}
	} else if (sysutil_isinteger(L, ntop, 1, &luai)) {
		fd = (int) luai;
	}

	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 2, &luai)) {
		flen = (size_t) luai;
	} else if (fpath) {
		struct stat fst;
		if (fstat(fd, &fst) == 0) {
			flen = (size_t) fst.st_size;
			/* should not read zero length of data */
			if (flen == 0)
				flen = APPUTIL_BUFSIZE;
		}
	}

	luai = 0;
	maxlen = 512 * 1024 * 1024; /* 512MB */
	if (sysutil_isinteger(L, ntop, 3, &luai))
		maxlen = (size_t) luai;
	if (flen > maxlen)
		flen = maxlen;

	fild = (unsigned char *) malloc(flen);
	if (fild == NULL) {
		if (fpath)
			close(fd);
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	errno = 0;
	rl1 = read(fd, fild, flen);
	if (rl1 < 0) {
		int error = errno;
		if (fpath)
			close(fd);
		free(fild);
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	if (fpath)
		close(fd);
	luai = 0;
	sysutil_isinteger(L, ntop, 4, &luai);
	if (luai & APPUTIL_OPTION_RSTRIP) {
		while (rl1 > 0) {
			char c = fild[rl1 - 1];
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\0')
				rl1--;
			else
				break;
		}
	}

	lua_pushlstring(L, (const char *) fild, (size_t) rl1);
	free(fild);
	return 1;
}

static int sysutil_readlink(lua_State * L)
{
	int ntop;
	ssize_t rl1;
	char * output;
	const char * fpath;

	fpath = NULL;
	output = NULL;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(fpath)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	output = (char *) malloc(5000);
	if (output == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	rl1 = readlink(fpath, output, 5000);
	if (rl1 < 0) {
		int error = errno;
		free(output);
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	if (rl1 >= 5000)
		rl1 = 4999;
	lua_pushlstring(L, output, (size_t) rl1);
	free(output);
	return 1;
}

static int sysutil_readpass(lua_State * L)
{
	size_t plen;
	char * pbuf;
	int error, verbose;
	int ret, inflag, infd;
	struct termios tios, olds;

	error = 0;
	verbose = 0;
	pbuf = NULL;
	infd = STDIN_FILENO;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ret = lua_gettop(L);
	if (ret >= 1 && lua_type(L, 1) == LUA_TBOOLEAN)
		verbose = lua_toboolean(L, 1);

	/* flush standard input buffer */
	tcflush(infd, TCIFLUSH);

	inflag = fcntl(infd, F_GETFL, 0);
	if (inflag < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	ret = inflag & ~O_NONBLOCK;
	/* enable blocking mode for stdin */
	ret = fcntl(infd, F_SETFL, ret);
	if (ret < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	/* get terminal IO status */
	memset(&olds, 0, sizeof(olds));
	ret = tcgetattr(infd, &olds);
	if (ret < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		fcntl(infd, F_SETFL, inflag);
		return 2;
	}

	memcpy(&tios, &olds, sizeof(tios));
	tios.c_oflag = 0;
	tios.c_lflag &= ~(ECHO | ICANON | ISIG); /* disable echo from stdin */
	tios.c_iflag &= ~(INLCR | IGNCR);
	tios.c_iflag |= ICRNL;
	ret = tcsetattr(infd, TCSANOW, &tios);
	if (ret < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		fcntl(infd, F_SETFL, inflag);
		return 2;
	}

#define SYSUTIL_PASSLEN 2048
	pbuf = (char *) calloc(0x1, SYSUTIL_PASSLEN);
	if (pbuf == NULL) {
		fcntl(infd, F_SETFL, inflag);
		tcsetattr(infd, TCSANOW, &olds);
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	plen = 0;
	for (;;) {
		int isend = 0;
		char cha = '\0';

		if (read(infd, &cha, 0x1) != 0x1)
			break;
		if (cha == '\0' || cha == '\r' || cha == '\n')
			isend = -1;

		if (verbose) {
			size_t mlen = isend ? 2 : 1;
			const char * mask = isend ? "\r\n" : "*";
			if (write(STDOUT_FILENO, mask, mlen) == (ssize_t) mlen)
				tcflow(STDOUT_FILENO, TCOON);
		}

		if (isend != 0)
			break;
		pbuf[plen++] = cha;
		if (plen >= SYSUTIL_PASSLEN)
			break;
	}
#undef SYSUTIL_PASSLEN

	/* restore terminal input mode to default */
	tcflush(infd, TCIFLUSH);
	fcntl(infd, F_SETFL, inflag);
	tcsetattr(infd, TCSANOW, &olds);

	lua_pushlstring(L, pbuf, plen);
	if (plen > 0)
		memset(pbuf, 0, plen); /* clear password memory */
	free(pbuf);
	return 1;
}

static int sysutil_realpath(lua_State * L)
{
	int ntop;
	char * real;
	const char * unreal;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	unreal = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(unreal)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	real = (char *) calloc(0x1, 5000);
	if (real == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	if (realpath(unreal, real) == NULL) {
		int error = errno;
		free(real);
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	real[4999] = '\0';
	lua_pushstring(L, real);
	free(real);
	return 1;
}

static int sysutil_recvfrom(lua_State * L)
{
	ssize_t rval;
	socklen_t slt;
	size_t buflen;
	lua_Integer l_int;
	char * buf, addr[128];
	int fd, Flags, ntop;

	buf = NULL;
	buflen = 0;
	ntop = lua_gettop(L);
	if (ntop < 3) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	l_int = -1;
	sysutil_isinteger(L, ntop, 1, &l_int);
	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	l_int = 0;
	if (sysutil_isinteger(L, ntop, 2, &l_int) == 0)
		goto error;
	if (l_int <= 0 || l_int > 262144)
		buflen = 8192;
	else
		buflen = (size_t) l_int;

	l_int = 0;
	if (sysutil_isinteger(L, ntop, 3, &l_int) == 0) {
error:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	Flags = (int) l_int;

	buf = (char *) malloc(buflen);
	if (buf == NULL) {
		lua_pushnil(L);
		lua_pushinteger(L, ENOMEM);
		return 2;
	}

	slt = sizeof(addr);
	memset(addr, 0, sizeof(addr));
	rval = recvfrom(fd, buf, buflen, Flags, (struct sockaddr *) addr, &slt);
	if (rval < 0) {
		int ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		free(buf);
		return 2;
	}

	lua_pushlstring(L, buf, (size_t) rval);
	free(buf);
	return sysutil_pushaddr(L, addr, slt, 1);
}

static int sysutil_rename(lua_State * L)
{
	int ret;
	size_t len0, len1;
	const char * path0, * path1;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	len0 = len1 = 0;
	ret = lua_gettop(L);
	path0 = sysutil_isstring(L, ret, 1, &len0);
	path1 = sysutil_isstring(L, ret, 2, &len1);
	if (path0 == NULL || path1 == NULL || len0 == 0 || len1 == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	/* the new path should be different to the old */
	if (len0 == len1 && strcmp(path0, path1) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ret = rename(path0, path1);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_rmdir(lua_State * L)
{
	int idx, jdx;
	int error, ntop;

	jdx = 0;
	error = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	for (idx = 1; idx <= ntop; ++idx) {
		size_t lenp = 0;
		const char * dirp;

		dirp = sysutil_isstring(L, ntop, idx, &lenp);
		if (dirp == NULL || lenp == 0)
			continue;

		if (rmdir(dirp) == -1)
			error = errno;
		else
			jdx++;
	}

	lua_pushinteger(L, jdx);
	lua_pushinteger(L, error);
	return 2;
}

static int sysutil_sendfile(lua_State * L)
{
	off_t offs;
	ssize_t ret;
	lua_Integer count;
	int fdout, fdin, null_offs, ntop;

	fdout = fdin = -1;
	count = (lua_Integer) -1l;
	ntop = lua_gettop(L);

	if (sysutil_isinteger(L, ntop, 1, &count))
		fdout = (int) count;
	if (sysutil_isinteger(L, ntop, 2, &count))
		fdin = (int) count;
	if (fdout < 0 || fdin < 0 || fdout == fdin) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	offs = 0;
	null_offs = 1;
	if (sysutil_isinteger(L, ntop, 3, &count)) {
		null_offs = 0;
		offs = (off_t) count;
	}

	count = (lua_Integer) -1l;
	sysutil_isinteger(L, ntop, 4, &count);
	if (count <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	ret = sendfile(fdout, fdin, null_offs ? NULL : &offs, (size_t) count);
	if (ret < 0) {
		int error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	sysutil_push_uint(L, (uint64_t) ret);
	if (null_offs != 0)
		return 1;
	sysutil_push_int(L, (int64_t) offs);
	return 2;
}

static int sysutil_sendto(lua_State * L)
{
	ssize_t rval;
	size_t len, addrlen;
	lua_Integer l_int;
	int ntop, fd, port, Flags;
	const char * rawd, * addrp;
	struct sockaddr_in  v4addr;
	struct sockaddr_in6 v6addr;
	struct sockaddr_un  unaddr;

	len = 0;
	port = 0;
	rawd = NULL;
	addrlen = 0;
	addrp = NULL;
	ntop = lua_gettop(L);
	if (ntop < 3) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	l_int = -1;
	if (sysutil_isinteger(L, ntop, 1, &l_int) == 0)
		goto error;
	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	rawd = sysutil_isstring(L, ntop, 2, &len);
	if (rawd == NULL || len == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	l_int = 0;
	if (sysutil_isinteger(L, ntop, 3, &l_int) == 0) {
error:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	Flags = (int) l_int;

	addrp = sysutil_isstring(L, ntop, 4, &addrlen);
	if (addrp && addrlen > 0) {
		l_int = 0;
		if (sysutil_isinteger(L, ntop, 5, &l_int))
			port = (int) l_int;
	}

	if (addrp == NULL || addrlen == 0) {
		rval = send(fd, rawd, len, Flags);
		if (rval < 0) {
			fd = errno;
			lua_pushnil(L);
			lua_pushinteger(L, fd);
			return 2;
		}
		lua_pushinteger(L, (lua_Integer) rval);
		return 1;
	}

	memset(&v4addr, 0, sizeof(v4addr));
	if (inet_pton(AF_INET, addrp, &v4addr.sin_addr) == 1) {
		v4addr.sin_family = AF_INET;
		v4addr.sin_port = htons((unsigned short) port);
		rval = sendto(fd, rawd, len, Flags, (struct sockaddr *) &v4addr, sizeof(v4addr));
		if (rval < 0) {
			fd = errno;
			lua_pushnil(L);
			lua_pushinteger(L, fd);
			return 2;
		}
		lua_pushinteger(L, (lua_Integer) rval);
		return 1;
	}

	memset(&v6addr, 0, sizeof(v6addr));
	if (inet_pton(AF_INET6, addrp, &v6addr.sin6_addr) == 1) {
		v6addr.sin6_family = AF_INET6;
		v6addr.sin6_port = htons((unsigned short) port);
		rval = sendto(fd, rawd, len, Flags, (struct sockaddr *) &v6addr, sizeof(v6addr));
		if (rval < 0) {
			fd = errno;
			lua_pushnil(L);
			lua_pushinteger(L, fd);
			return 2;
		}
		lua_pushinteger(L, (lua_Integer) rval);
		return 1;
	}

	memset(&unaddr, 0, sizeof(unaddr));
	unaddr.sun_family = AF_UNIX;
	memcpy(unaddr.sun_path, addrp,
		addrlen >= sizeof(unaddr.sun_path) ? sizeof(unaddr.sun_path) - 1 : addrlen);
	rval = sendto(fd, rawd, len, Flags, (struct sockaddr *) &unaddr, sizeof(unaddr));
	if (rval < 0) {
		fd = errno;
		lua_pushnil(L);
		lua_pushinteger(L, fd);
		return 2;
	}
	lua_pushinteger(L, (lua_Integer) rval);
	return 1;
}

static int sysutil_setenv(lua_State * L)
{
	int ret, ntop;
	const char * envp;
	const char * valp;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	envp = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(envp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	valp = sysutil_isstring(L, ntop, 2, NULL);
	if (valp && valp[0]) {
		int override = 1;
		if (ntop >= 3)
			override = lua_toboolean(L, 3);
		errno = 0;
		ret = setenv(envp, valp, override);
	} else {
		errno = 0;
		ret = unsetenv(envp);
	}

	if (ret == -1) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_setname(lua_State * L)
{
	size_t tend;
	int ntop, ret;
	char thname[17];
	const char * tname;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	tname = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(tname)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	tend = sizeof(thname) - 1;
	strncpy(thname, tname, tend);
	thname[tend] = '\0';
	if (ntop >= 2 && lua_toboolean(L, 2)) {
		ret = pthread_setname_np(pthread_self(), thname);
		if (ret != 0) {
			lua_pushnil(L);
			lua_pushinteger(L, ret);
			return 2;
		}
	} else {
		ret = prctl(PR_SET_NAME, (unsigned long) thname, 0, 0, 0);
		if (ret != 0) {
			ret = errno;
			lua_pushnil(L);
			lua_pushinteger(L, ret);
			return 2;
		}
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_setrlimit(lua_State * L)
{
	int what, ret, ntop;
	struct rlimit rl;
	lua_Integer luai;

	luai = 0;
	what = -1;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai))
		what = (int) luai;
	if (what == -1)
		goto err0;

	luai = 0;
	if (sysutil_isinteger(L, ntop, 2, &luai) == 0) {
err0:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	rl.rlim_cur = 0;
	rl.rlim_max = 0;
	ret = getrlimit(what, &rl);
	if (ret < 0)
		goto err1;

	rl.rlim_cur = (rlim_t) luai;
	if (sysutil_isinteger(L, ntop, 3, &luai))
		rl.rlim_max = (rlim_t) luai;
	ret = setrlimit(what, &rl);
	if (ret == 0) {
		lua_pushinteger(L, ret);
		return 1;
	}

err1:
	ret = errno;
	lua_pushnil(L);
	lua_pushinteger(L, ret);
	return 2;
}

static int sysutil_setsid(lua_State * L)
{
	pid_t sid;
	int error;

	sid = setsid();
	if (sid < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}
	sysutil_push_uint(L, (uint64_t) sid);
	return 1;
}

static int sysutil_setsockopt(lua_State * L)
{
	socklen_t optlen;
	int fd, ret;
	lua_Integer l_int;
	int level, optname, optval;

	ret = lua_gettop(L);
	if (ret < 4) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	l_int = -1;
	/* get socket file descriptor */
	if (sysutil_isinteger(L, ret, 1, &l_int) == 0)
		goto err0;
	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	/* the socket level we're manipulating */
	if (sysutil_isinteger(L, ret, 2, &l_int) == 0)
		goto err0;
	level = (int) l_int;

	/* the socket option we're manipulating */
	if (sysutil_isinteger(L, ret, 3, &l_int) == 0)
		goto err0;
	optname = (int) l_int;

	l_int = 0;
	/* get the socket option value */
	if (sysutil_isinteger(L, ret, 4, &l_int) == 0) {
err0:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	optval = (int) l_int;
	optlen = sizeof(optval);

	ret = setsockopt(fd, level, optname, &optval, optlen);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	lua_pushinteger(L, optval);
	return 2;
}

static int sysutil_sha256(lua_State * L)
{
	size_t flen, rlen;
	int ntop, fd;
	const char * filp;
	struct zsha256 sha256;
	lua_Integer int_l;

	fd = -1;
	filp = NULL;
	flen = rlen = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	int_l = -1;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &int_l)) {
		fd = (int) int_l;
		if (fd < 0) {
			lua_pushnil(L);
			lua_pushinteger(L, EBADF);
			return 2;
		}
	} else {
		filp = sysutil_isstring(L, ntop, 1, &flen);
		if (filp && ntop >= 2 && lua_toboolean(L, 2)) {
			fd = open(filp, O_RDONLY | O_CLOEXEC | O_LARGEFILE);
			if (fd < 0) {
				fd = errno;
				lua_pushnil(L);
				lua_pushinteger(L, fd);
				return 2;
			}
		}
	}

	zsha256_init(&sha256);
	if (fd >= 0) {
		int error = 0;
		size_t totlen;
		unsigned char * bufp;
		const size_t rsize = 256 * 1024;

		bufp = (unsigned char *) malloc(rsize);
		if (bufp == NULL) {
			if (filp != NULL)
				close(fd);
			lua_pushnil(L);
			lua_pushinteger(L, ENOMEM);
			return 2;
		}

		rlen = 0;
		int_l = 0;
		totlen = (size_t) ~0ul;
		if (sysutil_isinteger(L, ntop, 4, &int_l) && int_l > 0)
			totlen = (size_t) int_l;
		else
			totlen--;

		while (rlen < totlen) {
			ssize_t rl1;
			size_t rl0 = totlen - rlen;
			if (rl0 > rsize)
				rl0 = rsize;
			rl1 = read(fd, bufp, rl0);
			if (rl1 < 0) {
				error = errno;
				if (error == EINTR) {
					error = 0;
					continue;
				}
				break;
			}

			if (rl1 == 0)
				break;
			rlen += (size_t) rl1;
			zsha256_update(&sha256, bufp, (unsigned int) rl1);
		}

		if (filp != NULL)
			close(fd);
		free(bufp);

		if (error != 0) { /* failed to read */
			lua_pushnil(L);
			lua_pushinteger(L, error);
			return 2;
		}
	} else if (filp && flen) {
		rlen = flen;
		zsha256_update(&sha256,
			(const unsigned char *) filp, (unsigned int) flen);
	}

	zsha256_final(&sha256, NULL, 0);
	if (ntop >= 3 && lua_toboolean(L, 3)) {
		char out[ZSHA256_STRSIZE];
		memset(out, 0, sizeof(out));
		zsha256_hex(out, sizeof(out), &sha256);
		lua_pushstring(L, out);
		sysutil_push_uint(L, (uint64_t) rlen);
		return 2;
	}

	lua_pushlstring(L, (const char *) sha256.hashval, 32);
	sysutil_push_uint(L, (uint64_t) rlen);
	return 2;
}

static int sysutil_signal(lua_State * L)
{
	lua_Integer luai;
	const char * pfunc;
	unsigned long func;
	int signo, ntop, error;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	error = 0;
	luai = -1;
	signo = -1;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai))
		signo = (int) luai;
	if (signo <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (ntop >= 2 && lua_type(L, 2) == LUA_TBOOLEAN) {
		sighandler_t ret;
		if (lua_toboolean(L, 2) != 0)
			ret = signal(signo, SIG_IGN);
		else
			ret = signal(signo, SIG_DFL);
		if (ret == SIG_ERR) {
			error = errno;
			lua_pushnil(L);
			if (error == 0)
				error = EPERM;
		}
		lua_pushinteger(L, error);
		return error ? 2 : 1;
	}

	error = 0;
	func = 0ul;
	pfunc = sysutil_isstring(L, ntop, 2, NULL);
	if (empty_str(pfunc) == 0) {
		char * endptr;
		errno = 0;
		endptr = NULL;
		func = (unsigned long) strtoull(pfunc, &endptr, 0);
		error = errno;
		if (func == ~0ul || endptr == pfunc)
			func = 0ul;
	}

	if (func == 0ul || error != 0) {
		lua_pushnil(L);
		lua_pushinteger(L, error ? : EFAULT);
		return 2;
	}

	if (signal(signo, (sighandler_t) func) == SIG_ERR) {
		error = errno;
		lua_pushnil(L);
		if (error == 0)
			error = EPERM;
	}
	lua_pushinteger(L, error);
	return error ? 2 : 1;
}

static int sysutil_socket(lua_State * L)
{
	int ret, ntop;
	lua_Integer l_int;
	int domain, type, proto;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;
	ntop = lua_gettop(L);
	if (ntop < 3) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	l_int = 0;
	ret = EINVAL;
	if (sysutil_isinteger(L, ntop, 1, &l_int) == 0)
		goto error;
	domain = (int) l_int;

	if (sysutil_isinteger(L, ntop, 2, &l_int) == 0)
		goto error;
	type = (int) l_int;
	type |= SOCK_CLOEXEC;

	if (sysutil_isinteger(L, ntop, 3, &l_int) == 0)
		goto error;
	proto = (int) l_int;

	ret = socket(domain, type, proto);
	if (ret < 0) {
		ret = errno;
error:
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_socketpair(lua_State * L)
{
	lua_Integer luai;
	int fds[2], ret, ntop;
	int domain, type, proto;

	domain = type = proto = -1;

	ntop = lua_gettop(L);
	luai = (lua_Integer) -1l;

	if (sysutil_isinteger(L, ntop, 1, &luai))
		domain = (int) luai;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		type = (int) luai;
	if (sysutil_isinteger(L, ntop, 3, &luai))
		proto = (int) luai;

	/* TODO: negative values are not valid ? */
	if (domain < 0 || type < 0 || proto < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	fds[0] = fds[1] = -1;
	ret = socketpair(domain, type, proto, fds);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, (lua_Integer) fds[0]);
	lua_pushinteger(L, (lua_Integer) fds[1]);
	return 2;
}

static int sysutil_socktime(lua_State * L)
{
	lua_Integer l_int;
	struct timeval tv;
	int fd, ret, isrecv;

	isrecv = 1;
	ret = lua_gettop(L);
	if (ret < 3) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	l_int = -1;
	/* get socket file descriptor */
	if (sysutil_isinteger(L, ret, 1, &l_int) == 0)
		goto error;
	fd = (int) l_int;
	if (fd < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	/* receive or send timeout socket option */
	if (lua_type(L, 2) == LUA_TBOOLEAN)
		isrecv = lua_toboolean(L, 2);

	l_int = -1;
	/* the socket level we're manipulating */
	if (sysutil_isinteger(L, ret, 3, &l_int) == 0 || l_int < 0) {
error:
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	tv.tv_sec = (time_t) l_int;
	tv.tv_usec = 0;
	ret = setsockopt(fd, SOL_SOCKET, isrecv ? SO_RCVTIMEO : SO_SNDTIMEO, &tv, sizeof(tv));
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_stat(lua_State * L)
{
	struct stat fst;
	const char * fpath;
	int error, ntop, issym;

	issym = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(fpath)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	if (ntop >= 2)
		issym = lua_toboolean(L, 2);

	memset(&fst, 0, sizeof(fst));
	error = issym ? lstat(fpath, &fst) : stat(fpath, &fst);
	if (error == -1) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		errno = error;
		return 2;
	}

	lua_createtable(L, 0, 15);

	sysutil_push_uint(L, (uint64_t) fst.st_dev);
	lua_setfield(L, -2, "st_dev");

	sysutil_push_uint(L, (uint64_t) fst.st_ino);
	lua_setfield(L, -2, "st_ino");

	lua_pushinteger(L, (lua_Integer) fst.st_mode);
	lua_setfield(L, -2, "st_mode");

	lua_pushinteger(L, (lua_Integer) fst.st_nlink);
	lua_setfield(L, -2, "st_nlink");

	lua_pushinteger(L, (lua_Integer) fst.st_uid);
	lua_setfield(L, -2, "st_uid");

	lua_pushinteger(L, (lua_Integer) fst.st_gid);
	lua_setfield(L, -2, "st_gid");

	lua_pushinteger(L, (lua_Integer) fst.st_rdev);
	lua_setfield(L, -2, "st_rdev");

	sysutil_push_uint(L, (uint64_t) fst.st_size);
	lua_setfield(L, -2, "st_size");

	lua_pushinteger(L, (lua_Integer) fst.st_blksize);
	lua_setfield(L, -2, "st_blksize");

	lua_pushinteger(L, (lua_Integer) fst.st_blocks);
	lua_setfield(L, -2, "st_blocks");

	sysutil_push_uint(L, (uint64_t) fst.st_atime);
	lua_setfield(L, -2, "st_atime");

	sysutil_push_uint(L, (uint64_t) fst.st_mtime);
	lua_setfield(L, -2, "st_mtime");

	sysutil_push_uint(L, (uint64_t) fst.st_ctime);
	lua_setfield(L, -2, "st_ctime");

	lua_pushboolean(L,  1);
	if (S_ISREG(fst.st_mode)) {
		lua_setfield(L, -2, "isreg");
	} else if (S_ISDIR(fst.st_mode)) {
		lua_setfield(L, -2, "isdir");
	} else if (S_ISLNK(fst.st_mode)) {
		lua_setfield(L, -2, "issym");
	} else if (S_ISCHR(fst.st_mode)) {
		lua_setfield(L, -2, "ischr");
	} else if (S_ISBLK(fst.st_mode)) {
		lua_setfield(L, -2, "isblk");
	} else if (S_ISFIFO(fst.st_mode)) {
		lua_setfield(L, -2, "isfifo");
	} else if (S_ISSOCK(fst.st_mode)) {
		lua_setfield(L, -2, "issock");
	} else {
		lua_setfield(L, -2, "isunk");
	}
	return 1;
}

static int sysutil_statvfs(lua_State * L)
{
	const char * fpath;
	int ntop, ret;

	ntop = lua_gettop(L);
	fpath = sysutil_isstring(L, ntop, 1, NULL);
	if (fpath == NULL || *fpath == '\0') {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (ntop >= 2 && lua_toboolean(L, 2)) {
		struct statfs fst;

		memset(&fst, 0, sizeof(fst));
		ret = statfs(fpath, &fst);
		if (ret < 0)
			goto error;

		lua_createtable(L, 0, 10);
		ntop = lua_gettop(L);

		sysutil_push_uint(L, 0x0FFFFFFFFull & (uint64_t) fst.f_type);
		lua_setfield(L, ntop, "f_type");

		sysutil_push_uint(L, (uint64_t) fst.f_bsize);
		lua_setfield(L, ntop, "f_bsize");

		sysutil_push_uint(L, (uint64_t) fst.f_blocks);
		lua_setfield(L, ntop, "f_blocks");

		sysutil_push_uint(L, (uint64_t) fst.f_bfree);
		lua_setfield(L, ntop, "f_bfree");

		sysutil_push_uint(L, (uint64_t) fst.f_bavail);
		lua_setfield(L, ntop, "f_bavail");

		sysutil_push_uint(L, (uint64_t) fst.f_files);
		lua_setfield(L, ntop, "f_files");

		sysutil_push_uint(L, (uint64_t) fst.f_ffree);
		lua_setfield(L, ntop, "f_ffree");

		sysutil_push_uint(L, (uint64_t) fst.f_frsize);
		lua_setfield(L, ntop, "f_frsize");

		sysutil_push_uint(L, (uint64_t) fst.f_namelen);
		lua_setfield(L, ntop, "f_namelen");

		sysutil_push_uint(L, (uint64_t) fst.f_flags);
		lua_setfield(L, ntop, "f_flags");
	} else {
		struct statvfs fst;

		memset(&fst, 0, sizeof(fst));
		ret = statvfs(fpath, &fst);
		if (ret < 0)
			goto error;

		lua_createtable(L, 0, 10);
		ntop = lua_gettop(L);

		sysutil_push_uint(L, (uint64_t) fst.f_frsize);
		lua_setfield(L, ntop, "f_frsize");

		sysutil_push_uint(L, (uint64_t) fst.f_bsize);
		lua_setfield(L, ntop, "f_bsize");

		sysutil_push_uint(L, (uint64_t) fst.f_blocks);
		lua_setfield(L, ntop, "f_blocks");

		sysutil_push_uint(L, (uint64_t) fst.f_bfree);
		lua_setfield(L, ntop, "f_bfree");

		sysutil_push_uint(L, (uint64_t) fst.f_bavail);
		lua_setfield(L, ntop, "f_bavail");

		sysutil_push_uint(L, (uint64_t) fst.f_files);
		lua_setfield(L, ntop, "f_files");

		sysutil_push_uint(L, (uint64_t) fst.f_ffree);
		lua_setfield(L, ntop, "f_ffree");

		sysutil_push_uint(L, (uint64_t) fst.f_fsid);
		lua_setfield(L, ntop, "f_fsid");

		sysutil_push_uint(L, (uint64_t) fst.f_namemax);
		lua_setfield(L, ntop, "f_namemax");

		sysutil_push_uint(L, (uint64_t) fst.f_flag);
		lua_setfield(L, ntop, "f_flag");
	}
	return 1;

error:
	ret = errno;
	lua_pushnil(L);
	lua_pushinteger(L, ret);
	return 2;
}

static int sysutil_strerror(lua_State * L)
{
	char errmsg[192];
	lua_Integer l_int;
	unsigned long rval;
	const unsigned long ulongm = ~0ul;
	const unsigned long uerrnm = 4096;

	l_int = -1;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;
	sysutil_isinteger(L, lua_gettop(L), 1, &l_int);
	memset(errmsg, 0, sizeof(errmsg));

	rval = (unsigned long) strerror_r((int) l_int, errmsg, sizeof(errmsg) - 1);
	if (errmsg[0] != '\0') {
		lua_pushstring(L, errmsg);
		return 1;
	}

	if (rval >= uerrnm && rval <= (ulongm - uerrnm)) {
		const char * ptr = (const char *) rval;
		if (ptr[0] != '\0') {
			lua_pushstring(L, ptr);
			return 1;
		}
	}

	lua_pushfstring(L, "unknown error %d", (int) l_int);
	return 1;
}

static int sysutil_symlink(lua_State * L)
{
	int ntop, error;
	const char * src;
	const char * dst;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	src = sysutil_isstring(L, ntop, 1, NULL);
	dst = sysutil_isstring(L, ntop, 2, NULL);
	if (empty_str(src) || empty_str(dst)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (ntop >= 3 && lua_toboolean(L, 3))
		error = link(src, dst);
	else
		error = symlink(src, dst);
	if (error < 0) {
		error = errno;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	lua_pushinteger(L, error);
	return 1;
}

static int sysutil_sync(lua_State * L)
{
	int ret;
	lua_Integer luai;

	ret = 0;
	luai = -1;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	if (sysutil_isinteger(L, lua_gettop(L), 1, &luai))
		ret = syncfs((int) luai);
	else
		sync();

	if (ret < 0) {
		ret = errno;
		lua_pushboolean(L, 0);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int system_tcpsock(int * sockp, int ipv6)
{
	int error;
	int sockfd;

	sockfd = *sockp;
	if (sockfd != -1) {
		close(sockfd);
		*sockp = -1;
	}

	sockfd = socket(ipv6 ? AF_INET6 : AF_INET,
		SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, IPPROTO_TCP);
	if (sockfd == -1) {
		error = errno;
		fprintf(stderr, "Error, failed to create TCP socket: %s\n",
			strerror(error));
		fflush(stderr);
		errno = error;
		return -1;
	}

	*sockp = sockfd;
	return 0;
}

static int system_tcpconn(const char * ipaddr, int portno,
	const void * ipv4addr, const void * ipv6addr, int timeout)
{
	int sockfd;
	int ret, error;
	socklen_t socklen;
	struct sockaddr_in v4addr;
	struct sockaddr_in6 v6addr;

	error = 0;
	sockfd = -1;
	socklen = 0;
	memset(&v4addr, 0, sizeof(v4addr));
	v4addr.sin_family = AF_INET;
	v4addr.sin_port = htons((unsigned short) portno);

	memset(&v6addr, 0, sizeof(v6addr));
	v6addr.sin6_family = AF_INET6;
	v6addr.sin6_port = htons((unsigned short) portno);

	if (ipaddr != NULL) {
		if (inet_pton(AF_INET, ipaddr, (void *) &v4addr.sin_addr) == 1) {
			socklen = sizeof(v4addr);
			system_tcpsock(&sockfd, 0);
		} else if (inet_pton(AF_INET6, ipaddr, (void *) &v6addr.sin6_addr) == 1) {
			socklen = sizeof(v6addr);
			system_tcpsock(&sockfd, 1);
		} else {
			error = EADDRNOTAVAIL;
			goto err0;
		}
	}

	if (socklen)
		goto docon;

	if (ipv4addr != NULL) {
		const struct sockaddr_in * addrp;
		addrp = (const struct sockaddr_in *) ipv4addr;

		socklen = sizeof(v4addr);
		v4addr.sin_addr = addrp->sin_addr;
		system_tcpsock(&sockfd, 0);
	} else if (ipv6addr != NULL) {
		const struct sockaddr_in6 * addrp;
		addrp = (const struct sockaddr_in6 *) ipv6addr;

		socklen = sizeof(v6addr);
		v6addr.sin6_addr = addrp->sin6_addr;
		system_tcpsock(&sockfd, 1);
	} else {
		error = EADDRNOTAVAIL;
		goto err0;
	}

docon:
	if (sockfd < 0) {
		error = EBADF;
		goto err0;
	}

	do {
		const struct sockaddr * addrp;
		addrp = (const struct sockaddr *) &v4addr;
		if (socklen != sizeof(v4addr))
			addrp = (const struct sockaddr *) &v6addr;
		errno = 0;
		ret = connect(sockfd, addrp, socklen);
		error = errno;
	} while (0);

	if (ret == 0) {
		error = 0;
		goto err0;
	}

	if (error == ECONNREFUSED)
		goto err0;
	if (error == EINPROGRESS) {
		error = 0;
		tcp_connect_poll(sockfd, timeout, &error);
	} else if (error != ENETUNREACH) {
		fprintf(stderr, "Error, TCP connect has failed: %s\n",
			strerror(error));
		fflush(stderr);
	}

err0:
	if (sockfd >= 0)
		close(sockfd);
	return error;
}

static int sysutil_tcpcheck(lua_State * L)
{
	lua_Integer luai;
	const char * hostip;
	struct addrinfo * i_info;
	struct addrinfo * a_info;
	int ntop, timeo, portn, rval;

	rval = 0;
	timeo = 2500; /* 2500 milliseconds */
	i_info = a_info = NULL;
	if (sysutil_checkstack(L, 3) < 0)
		return 0;

	ntop = lua_gettop(L);
	hostip = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(hostip)) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	luai = -1;
	sysutil_isinteger(L, ntop, 2, &luai);
	portn = (int) luai;
	if (portn <= 0 || portn >= 0x10000) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 3, &luai))
		timeo = (int) luai;

	rval = system_tcpconn(hostip, portn, NULL, NULL, timeo);
	if (rval != EADDRNOTAVAIL) {
		lua_pushinteger(L, rval);
		return 1;
	}

	a_info = NULL;
	rval = getaddrinfo(hostip, NULL, NULL, &a_info);
	if (rval != 0) {
		if (a_info != NULL)
			freeaddrinfo(a_info);
		lua_pushinteger(L, rval);
		return 1;
	}

	rval = EADDRNOTAVAIL;
	for (i_info = a_info; i_info != NULL; i_info = i_info->ai_next) {
		int error;
		if (i_info->ai_addrlen == sizeof(struct sockaddr_in)) {
			error = system_tcpconn(NULL, portn, i_info->ai_addr, NULL, timeo);
			rval = error;
			if (error == 0 || error == ECONNREFUSED)
				break;
		} else if (i_info->ai_addrlen == sizeof(struct sockaddr_in6)) {
			error = system_tcpconn(NULL, portn, NULL, i_info->ai_addr, timeo);
			rval = error;
			if (error == 0 || error == ECONNREFUSED)
				break;
		} else {
			rval = EADDRNOTAVAIL;
			fprintf(stderr, "Error, invalid ipaddr length: %d\n",
				(int) i_info->ai_addrlen);
			fflush(stderr);
		}
	}

	if (a_info != NULL)
		freeaddrinfo(a_info);
	lua_pushinteger(L, rval);
	return 1;
}

#ifdef _GNU_SOURCE
static int sysutil_tee(lua_State * L)
{
	ssize_t ret;
	size_t teelen;
	int ntop, fdin, fdout, flags;
	lua_Integer luai;

	flags = 0;
	fdin = fdout = -1;

	luai = 0;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 1, &luai))
		fdin = (int) luai;
	if (sysutil_isinteger(L, ntop, 2, &luai))
		fdout = (int) luai;
	if (fdin < 0 || fdout < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EBADF);
		return 2;
	}

	luai = 0;
	if (sysutil_isinteger(L, ntop, 3, &luai) == 0 || luai <= 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	teelen = (size_t) luai;

	if (sysutil_isinteger(L, ntop, 4, &luai))
		flags = (int) luai;

	ret = tee(fdin, fdout, teelen, flags);
	if (ret < 0) {
		flags = errno;
		lua_pushnil(L);
		lua_pushinteger(L, flags);
		return 2;
	}

	sysutil_push_int(L, (int64_t) ret);
	return 1;
}
#endif

static int sysutil_timedur(lua_State * L)
{
	char tbuf[64];
	lua_Number dur;
	int ret, dsec, hsec, days;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;
	ret = lua_type(L, 1);
	if (ret != LUA_TNUMBER) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	dur = lua_tonumber(L, 1);
	if (dur < 0) {
		lua_pushnil(L);
		lua_pushinteger(L, ERANGE);
		return 2;
	}

	if (lua_gettop(L) >= 2 && lua_toboolean(L, 2)) {
		int64_t d = (int64_t) dur;
		int msec = (int) (d % 1000);
		d /= 1000;
		days = (int) (d / 86400);
		dsec = (int) (d % 86400);
		hsec = dsec % 3600;
		ret = snprintf(tbuf, sizeof(tbuf), "%d %s, %02d:%02d:%02d.%03d",
			days, days >= 2 ? "days" : "day",
			dsec / 3600, hsec / 60, hsec % 60, msec);
	} else {
		int64_t d = (int64_t) dur;
		days = (int) (d / 86400);
		dsec = (int) (d % 86400);
		hsec = dsec % 3600;
		ret = snprintf(tbuf, sizeof(tbuf), "%d %s, %02d:%02d:%02d",
			days, days >= 2 ? "days" : "day",
			dsec / 3600, hsec / 60, hsec % 60);
	}

	if (ret <= 0) {
		tbuf[sizeof(tbuf) - 1] = '\0';
		lua_pushstring(L, tbuf);
		return 1;
	}

	if (ret >= sizeof(tbuf))
		ret = (int) (sizeof(tbuf) - 1);
	lua_pushlstring(L, tbuf, (size_t) ret);
	return 1;
}

static int sysutil_timestr(lua_State * L)
{
	time_t then;
	char tbuf[64];
	struct tm tim, * pt;
	int ret, msec, isutc;

	then = 0;
	msec = -1;
	isutc = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ret = lua_gettop(L) >= 1 ? lua_type(L, 1) : LUA_TNIL;
	if (ret == LUA_TNIL) {
		struct timespec spec;
		spec.tv_sec = 0;
		spec.tv_nsec = 0;
		clock_gettime(CLOCK_REALTIME, &spec);
		then = spec.tv_sec;
		msec = (int) (spec.tv_nsec / 1000000);
		if (lua_type(L, 2) == LUA_TBOOLEAN)
			isutc = lua_toboolean(L, 2);
	} else if (ret == LUA_TNUMBER) {
		then = (time_t) lua_tonumber(L, 1);
		if (lua_type(L, 2) == LUA_TNUMBER)
			msec = (int) (lua_tointeger(L, 2) % 1000);
		if (lua_type(L, 3) == LUA_TBOOLEAN)
			isutc = lua_toboolean(L, 3);
	} else {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	memset(&tim, 0, sizeof(tim));
	if (isutc != 0)
		pt = gmtime_r(&then, &tim);
	else
		pt = localtime_r(&then, &tim);
	if (pt == NULL)
		pt = &tim;

	if (msec >= 0)
		ret = snprintf(tbuf, sizeof(tbuf), "%d-%02d-%02d %02d:%02d:%02d.%03d",
			pt->tm_year + 1900, pt->tm_mon + 1, pt->tm_mday,
			pt->tm_hour, pt->tm_min, pt->tm_sec, msec);
	else
		ret = snprintf(tbuf, sizeof(tbuf), "%d-%02d-%02d %02d:%02d:%02d",
			pt->tm_year + 1900, pt->tm_mon + 1, pt->tm_mday,
			pt->tm_hour, pt->tm_min, pt->tm_sec);

	if (ret <= 0) {
		tbuf[sizeof(tbuf) - 1] = '\0';
		lua_pushstring(L, tbuf);
		return 1;
	}

	if (ret >= sizeof(tbuf))
		ret = (int) (sizeof(tbuf) - 1);
	lua_pushlstring(L, tbuf, (size_t) ret);
	return 1;
}

static int sysutil_truncate(lua_State * L)
{
	off_t offs;
	lua_Integer luai;
	int ret, ntop;

	luai = 0;
	ntop = lua_gettop(L);
	if (sysutil_isinteger(L, ntop, 2, &luai) == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}
	offs = (off_t) luai;

	ret = lua_type(L, 1);
	if (ret == LUA_TNUMBER) {
		int fd = (int) lua_tointeger(L, 1);
		if (fd < 0) {
			lua_pushnil(L);
			lua_pushinteger(L, EBADF);
			return 2;
		}
		ret = ftruncate(fd, offs);
	} else if (ret == LUA_TSTRING) {
		const char * filp;
		filp = lua_tolstring(L, 1, NULL);
		if (filp && filp[0])
			ret = truncate(filp, offs);
		else {
			ret = -1;
			errno = EINVAL;
		}
	} else {
		lua_pushnil(L);
		lua_pushinteger(L, ENOENT);
		return 2;
	}

	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}
	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_umask(lua_State * L)
{
	mode_t uval;
	int doset, ntop;
	lua_Integer l_int;

	l_int = 0;
	ntop = lua_gettop(L);
	doset = sysutil_isinteger(L, ntop, 1, &l_int);

	uval = umask((mode_t) l_int);
	if (doset == 0) {
		/* restore the original value */
		umask(uval);
	}
	lua_pushinteger(L, (lua_Integer) uval);
	return 1;
}

static int sysutil_umount(lua_State * L)
{
	const char * mp;
	int ntop, ret;
	lua_Integer uflags;

	uflags = 0;
	ntop = lua_gettop(L);
	mp = sysutil_isstring(L, ntop, 1, NULL);
	if (empty_str(mp)) {
		lua_pushnil(L);
		lua_pushinteger(L, EINVAL);
		return 2;
	}

	if (sysutil_isinteger(L, ntop, 2, &uflags) == 0)
		uflags = 0;

	if (uflags == 0)
		ret = umount(mp);
	else
		ret = umount2(mp, (int) uflags);

	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_pushinteger(L, ret);
	return 1;
}

static int sysutil_uname(lua_State * L)
{
	int ret;
	struct utsname uts;

	memset(&uts, 0, sizeof(uts));
	ret = uname(&uts);
	if (ret < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	lua_createtable(L, 0, 5);
	ret = lua_gettop(L);

	lua_pushstring(L, uts.sysname);
	lua_setfield(L, ret, "sysname");

	lua_pushstring(L, uts.nodename);
	lua_setfield(L, ret, "nodename");

	lua_pushstring(L, uts.release);
	lua_setfield(L, ret, "release");

	lua_pushstring(L, uts.version);
	lua_setfield(L, ret, "version");

	lua_pushstring(L, uts.machine);
	lua_setfield(L, ret, "machine");

	if (lua_gettop(L) != ret)
		lua_settop(L, ret);
	return 1;
}

static int sysutil_unlink(lua_State * L)
{
	int idx, jdx;
	int ntop, error;

	jdx = 0;
	error = 0;
	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	ntop = lua_gettop(L);
	for (idx = 1; idx <= ntop; ++idx) {
		size_t lenp = 0;
		const char * filp;

		filp = sysutil_isstring(L, ntop, idx, &lenp);
		if (filp == NULL || lenp == 0)
			continue;

		if (unlink(filp) == -1)
			error = errno;
		else
			jdx++;
	}

	lua_pushinteger(L, jdx);
	lua_pushinteger(L, error);
	return 2;
}

static int sysutil_upmsec(lua_State * L)
{
	int ret;
	struct timespec nowt;
	uint64_t res;

	if (sysutil_checkstack(L, 2) < 0)
		return 0;

	nowt.tv_sec = 0;
	nowt.tv_nsec = 0;
	ret = clock_gettime(CLOCK_BOOTTIME, &nowt);
	if (ret == -1) {
		ret = clock_gettime(CLOCK_MONOTONIC, &nowt);
		if (ret == -1) {
			ret = errno;
			fprintf(stderr, "Error, failed to determine system uptime: %s\n",
				strerror(ret));
			fflush(stderr);
			return 0;
		}
	}

	res = (uint64_t) nowt.tv_sec;
	res = res * 1000 + (uint64_t) (nowt.tv_nsec / 1000000);
	sysutil_push_uint(L, res);
	return 1;
}

static int sysutil_uptime(lua_State * L)
{
	int ret, ntop;
	lua_Integer isutc;
	struct timespec uptim;

	ret = sysutil_checkstack(L, 2);
	if (ret < 0)
		return 0;

	isutc = 0;
	uptim.tv_sec = 0;
	uptim.tv_nsec = 0;
	ntop = lua_gettop(L);
	sysutil_isinteger(L, ntop, 1, &isutc);

	if (isutc == 1970) {
		ret = clock_gettime(CLOCK_REALTIME, &uptim);
	} else {
		ret = clock_gettime(CLOCK_BOOTTIME, &uptim);
		if (ret == -1)
			ret = clock_gettime(CLOCK_MONOTONIC, &uptim);
	}

	if (ret == -1) {
		ret = errno;
		fprintf(stderr, "Error, failed to get system uptime: %s\n", strerror(ret));
		fflush(stderr);
		time(&uptim.tv_sec);
		uptim.tv_nsec = 0;
	}

	sysutil_push_uint(L, (uint64_t) uptim.tv_sec);
	if (ntop >= 2 && lua_toboolean(L, 2))
		lua_pushinteger(L, (lua_Integer) uptim.tv_nsec);
	else
		lua_pushinteger(L, (lua_Integer) (uptim.tv_nsec / 1000000));
	return 2;
}

static int sysutil_waitpid(lua_State * L)
{
	pid_t pid, pid1;
	lua_Integer luai;
	int ntop, nohang, est;

	nohang = 0;
	pid = (pid_t) -1l;
	if (sysutil_checkstack(L, 3) < 0)
		return 0;

	luai = 0;
	ntop = lua_gettop(L);
	if (ntop >= 1 && lua_type(L, 1) != LUA_TNIL) {
		if (sysutil_isinteger(L, ntop, 1, &luai))
			pid = (pid_t) luai;
		else {
			lua_pushnil(L);
			lua_pushinteger(L, EINVAL);
			return 2;
		}
	}
	if (ntop >= 2 && lua_toboolean(L, 2))
		nohang = WNOHANG;

again:
	est = 0;
	pid1 = waitpid(pid, &est, nohang);
	if (pid1 < 0) {
		int error = errno;
		if (error == EINTR && nohang == 0)
			goto again;
		lua_pushnil(L);
		lua_pushinteger(L, error);
		return 2;
	}

	if (pid1 > 0) {
		/* child process not running */
		lua_pushboolean(L, 0);
		lua_pushinteger(L, est);
		lua_pushinteger(L, (lua_Integer) pid1);
		return 3;
	}

	/* child process happily running */
	lua_pushboolean(L, 1);
	lua_pushinteger(L, (lua_Integer) (pid > 0 ? pid : pid1));
	return 2;
}

static int sysutil_write(lua_State * L)
{
	size_t dlen;
	ssize_t retval;
	lua_Integer luai;
	int fd, ret, ntop;
	const char * filp, * data;

	fd = -1;
	dlen = 0;
	luai = -1;
	filp = NULL;

	ntop = lua_gettop(L);
	data = sysutil_isstring(L, ntop, 2, &dlen);
	if (data == NULL || dlen == 0) {
		lua_pushnil(L);
		lua_pushinteger(L, EFAULT);
		return 2;
	}

	if (sysutil_isinteger(L, ntop, 1, &luai)) {
		fd = (int) luai;
		if (fd < 0)
			errno = EBADF;
	} else {
		filp = sysutil_isstring(L, ntop, 1, NULL);
		if (empty_str(filp)) {
			errno = EINVAL;
		} else {
			int oflags = O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC;
			luai = 0;
			if (sysutil_isinteger(L, ntop, 3, &luai))
				oflags = (int) luai;
			fd = open(filp, oflags, 0644);
		}
	}

	if (fd < 0) {
		ret = errno;
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	retval = write(fd, data, dlen);
	if (retval < 0) {
		ret = errno;
		if (filp != NULL)
			close(fd);
		lua_pushnil(L);
		lua_pushinteger(L, ret);
		return 2;
	}

	if (filp != NULL)
		close(fd);
	lua_pushinteger(L, (lua_Integer) retval);
	return 1;
}

int sysutil_inotify_read(lua_State * L,
	int ifd, const int * pfds, int pfdnum)
{
	char * pbuf;
	int retval, ntop;
	ssize_t plen, len;
	const struct inotify_event * iev;
	const ssize_t evtlen = (ssize_t) sizeof(struct inotify_event);

	retval = 0;
	pbuf = (char *) malloc(32768);
	if (pbuf == NULL)
		return -1;

	errno = 0;
	plen = read(ifd, pbuf, 32768);
	if (plen < evtlen) {
		int ret = errno;
		if (ret == 0)
			ret = ERANGE;
		fprintf(stderr, "Error, failed to read inotify: %s\n", strerror(ret));
		fflush(stderr);
		free(pbuf);
		errno = ret;
		return -1;
	}

	len = 0;
	ntop = lua_gettop(L);
	lua_createtable(L, 0, (ntop > 1) ? ntop - 1 : 1);
	iev = (const struct inotify_event *) pbuf;
	if (lua_type(L, ntop + 1) != LUA_TTABLE) {
		fputs("Error, failed to create Lua table.\n", stderr);
		fflush(stderr);
		free(pbuf);
		errno = EINVAL;
		return -1;
	}

	while ((len + evtlen) <= plen) {
		size_t totlen;
		if (iev->len > 0 && iev->name[0]) {
			retval++;
			lua_pushinteger(L, (lua_Integer) iev->mask);
			lua_setfield(L, ntop + 1, iev->name);
		} else {
			int i, j = -1;
			const char * filp;
			for (i = 1; i < pfdnum; ++i) {
				if (pfds[i] == iev->wd) {
					j = i;
					break;
				}
			}

			filp = (j > 0 && j <= ntop) ? lua_tolstring(L, j, NULL) : NULL;
			if (filp && filp[0]) {
				retval++;
				lua_pushinteger(L, (lua_Integer) iev->mask);
				lua_setfield(L, ntop + 1, filp);
			}
		}

		totlen = sizeof(*iev) + iev->len;
		len += (ssize_t) totlen;
		iev = (const struct inotify_event *) (((unsigned char *) iev) + totlen);
	}

	free(pbuf);
	return retval;
}

static int sysutil_zipstdio(lua_State * L)
{
	int ntop;
	const char * pdev;

	ntop = lua_gettop(L);
	pdev = sysutil_isstring(L, ntop, 1, NULL);
	if (pdev && pdev[0] == '\0')
		pdev = NULL;
	lua_pushinteger(L, appf_zipstdio(pdev, 0));
	return 1;
}

static const luaL_Reg sysutil_regs[] = {
	{ "accept",         sysutil_accept },
	{ "access",         sysutil_access },
	{ "base64",         sysutil_base64 },
	{ "basename",       sysutil_basename },
	{ "bind",           sysutil_bind },
	{ "bindto",         sysutil_bindto },
	{ "call",           sysutil_call },
	{ "chdir",          sysutil_chdir },
	{ "checkip",        sysutil_checkip },
	{ "checkmask",      sysutil_checkmask },
	{ "chmod",          sysutil_chmod },
	{ "chroot",         sysutil_chroot },
	{ "cloexec",        sysutil_cloexec },
	{ "close",          sysutil_close },
	{ "cmpfile",        sysutil_cmpfile },
	{ "connect",        sysutil_connect },
	{ "copyfile",       sysutil_copyfile },
	{ "delay",          sysutil_delay },
	{ "dirname",        sysutil_dirname },
	{ "dup",            sysutil_dup },
	{ "execvp",         sysutil_execvp },
	{ "exit",           sysutil_exit },
	{ "exitval",        sysutil_exitval },
	{ "fcntl",          sysutil_fcntl },
	{ "fork",           sysutil_fork },
	{ "getcwd",         sysutil_getcwd },
	{ "getenv",         sysutil_getenv },
	{ "getid",          sysutil_getid },       /* calls pthread_self() */
	{ "getpeername",    sysutil_getpeername },
	{ "getpid",         sysutil_getpid },
	{ "getppid",        sysutil_getppid },
	{ "getrandom",      sysutil_getrandom },
	{ "getrlimit",      sysutil_getrlimit },
	{ "getsid",         sysutil_getsid },
	{ "getsockname",    sysutil_getsockname },
	{ "getsockopt",     sysutil_getsockopt },
	{ "glob",           sysutil_glob },
	{ "inotify",        sysutil_inotify },
	{ "ioctl",          sysutil_ioctl },
	{ "kill",           sysutil_kill },
	{ "killid",         sysutil_killid },      /* calls pthread_kill(...) */
	{ "killpg",         sysutil_killpg },
	{ "listen",         sysutil_listen },
	{ "lockfile",       sysutil_lockfile },
	{ "lseek",          sysutil_lseek },
	{ "mdelay",         sysutil_mdelay },
	{ "mkdir",          sysutil_mkdir },
	{ "mkfifo",         sysutil_mkfifo },
	{ "mount",          sysutil_mount },
	{ "mountpoint",     sysutil_mountpoint },
	{ "multicast",      sysutil_multicast },
	{ "nonblock",       sysutil_nonblock },
	{ "nslookup",       sysutil_nslookup },
	{ "open",           sysutil_open },
	{ "pipe",           sysutil_pipe },
	{ "pivot_root",     sysutil_pivot_root },
	{ "poll",           sysutil_poll },
	{ "read",           sysutil_read },
	{ "readlink",       sysutil_readlink },
	{ "readpass",       sysutil_readpass },
	{ "realpath",       sysutil_realpath },
	{ "recvfrom",       sysutil_recvfrom },
	{ "rename",         sysutil_rename },
	{ "rmdir",          sysutil_rmdir },
	{ "sendfile",       sysutil_sendfile },
	{ "sendto",         sysutil_sendto },
	{ "setenv",         sysutil_setenv },
	{ "setname",        sysutil_setname },
	{ "setrlimit",      sysutil_setrlimit },
	{ "setsid",         sysutil_setsid },
	{ "setsockopt",     sysutil_setsockopt },
	{ "sha256",         sysutil_sha256 },
	{ "signal",         sysutil_signal },
	{ "socket",         sysutil_socket },
	{ "socketpair",     sysutil_socketpair },
	{ "socktime",       sysutil_socktime },
	{ "stat",           sysutil_stat },
	{ "statvfs",        sysutil_statvfs },
	{ "strerror",       sysutil_strerror },
	{ "symlink",        sysutil_symlink },
	{ "sync",           sysutil_sync },
	{ "tcpcheck",       sysutil_tcpcheck },
#ifdef _GNU_SOURCE
	{ "tee",            sysutil_tee },
#endif
	{ "timedur",        sysutil_timedur },
	{ "timestr",        sysutil_timestr },
	{ "truncate",       sysutil_truncate },
	{ "umask",          sysutil_umask },
	{ "umount",         sysutil_umount },
	{ "uname",          sysutil_uname },
	{ "unlink",         sysutil_unlink },
	{ "upmsec",         sysutil_upmsec },
	{ "uptime",         sysutil_uptime },
	{ "waitpid",        sysutil_waitpid },
	{ "write",          sysutil_write },
	{ "zipstdio",       sysutil_zipstdio },
#if LUA_VERSION_NUM <= 501
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
	{ placeholder,      NULL },
#endif
	{ NULL,             NULL },
};

int luaopen_sysutil(lua_State * L)
{
#if LUA_VERSION_NUM >= 502
	/* Expanded from macro `luaL_newlib. */
	/* 95: reserve extra slots from following constants: */
	luaL_checkversion(L);
	lua_createtable(L, 0, 432);
	luaL_setfuncs(L, sysutil_regs, 0);
#else
	luaL_register(L, "sysutil", sysutil_regs);
#endif

	const int ntop = lua_gettop(L);
	lua_pushinteger(L, APPUTIL_OPTION_NULLIO);
	lua_setfield(L, ntop, "OPT_NULLIO");

	lua_pushinteger(L, APPUTIL_OPTION_INPUT);
	lua_setfield(L, ntop, "OPT_INPUT");

	lua_pushinteger(L, APPUTIL_OPTION_OUTPUT);
	lua_setfield(L, ntop, "OPT_OUTPUT");

	lua_pushinteger(L, APPUTIL_OPTION_OUTALL);
	lua_setfield(L, ntop, "OPT_OUTALL");

	lua_pushinteger(L, APPUTIL_OPTION_NOWAIT);
	lua_setfield(L, ntop, "OPT_NOWAIT");

	lua_pushinteger(L, APPUTIL_OPTION_CLOSER);
	lua_setfield(L, ntop, "OPT_CLOSER");

	lua_pushinteger(L, APPUTIL_OPTION_LOWPRI);
	lua_setfield(L, ntop, "OPT_LOWPRI");

	lua_pushinteger(L, APPUTIL_OPTION_EXEC);
	lua_setfield(L, ntop, "OPT_EXEC");

	lua_pushinteger(L, APPUTIL_OPTION_SYMLINK);
	lua_setfield(L, ntop, "OPT_SYMLINK");

	lua_pushinteger(L, APPUTIL_OPTION_RSTRIP);
	lua_setfield(L, ntop, "OPT_RSTRIP");

	lua_pushinteger(L, sizeof(void *));
	lua_setfield(L, ntop, "SIZEOF_PTR");

	/* whence for `lseek(2) system call */
	SYSCON_ADD(L, ntop, SEEK_SET);
	SYSCON_ADD(L, ntop, SEEK_CUR);
	SYSCON_ADD(L, ntop, SEEK_END);

	/* flags for `getrandom system call */
	SYSCON_ADD(L, ntop, GRND_RANDOM);
	SYSCON_ADD(L, ntop, GRND_NONBLOCK);

	/* File open flags definitions */
	SYSCON_ADD(L, ntop, O_RDONLY);
	SYSCON_ADD(L, ntop, O_RDWR);
	SYSCON_ADD(L, ntop, O_WRONLY);
	SYSCON_ADD(L, ntop, O_APPEND);
	SYSCON_ADD(L, ntop, O_ASYNC);
	SYSCON_ADD(L, ntop, O_CLOEXEC);
	SYSCON_ADD(L, ntop, O_CREAT);
	SYSCON_ADD(L, ntop, O_DIRECT);
	SYSCON_ADD(L, ntop, O_DIRECTORY);
	SYSCON_ADD(L, ntop, O_DSYNC);
	SYSCON_ADD(L, ntop, O_EXCL);
	SYSCON_ADD(L, ntop, O_LARGEFILE);
	SYSCON_ADD(L, ntop, O_NOATIME);
	SYSCON_ADD(L, ntop, O_NOCTTY);
	SYSCON_ADD(L, ntop, O_NOFOLLOW);
	SYSCON_ADD(L, ntop, O_NONBLOCK);
	SYSCON_ADD(L, ntop, O_PATH);
	SYSCON_ADD(L, ntop, O_SYNC);
	SYSCON_ADD(L, ntop, O_TMPFILE);
	SYSCON_ADD(L, ntop, O_TRUNC);

	/* socket related definitions */
	SYSCON_ADD(L, ntop, AF_INET);
	SYSCON_ADD(L, ntop, AF_INET6);
	SYSCON_ADD(L, ntop, AF_UNIX);
	SYSCON_ADD(L, ntop, AF_NETLINK);
	SYSCON_ADD(L, ntop, SOCK_STREAM);
	SYSCON_ADD(L, ntop, SOCK_DGRAM);
	SYSCON_ADD(L, ntop, SOCK_SEQPACKET);
	SYSCON_ADD(L, ntop, SOCK_RAW);
	SYSCON_ADD(L, ntop, SOCK_PACKET);
	SYSCON_ADD(L, ntop, SOCK_NONBLOCK);
	SYSCON_ADD(L, ntop, SOCK_CLOEXEC);
	SYSCON_ADD(L, ntop, IPPROTO_IP);
	SYSCON_ADD(L, ntop, IPPROTO_ICMP);
	SYSCON_ADD(L, ntop, IPPROTO_UDP);
	SYSCON_ADD(L, ntop, IPPROTO_UDPLITE);
	SYSCON_ADD(L, ntop, IPPROTO_TCP);
	SYSCON_ADD(L, ntop, IPPROTO_IGMP);

	/* definitions for socket operations */
	SYSCON_ADD(L, ntop, SOL_SOCKET);
	SYSCON_ADD(L, ntop, SOL_TCP);
	SYSCON_ADD(L, ntop, SO_BROADCAST);
	SYSCON_ADD(L, ntop, SO_ERROR);
	SYSCON_ADD(L, ntop, SO_DONTROUTE);
	SYSCON_ADD(L, ntop, SO_KEEPALIVE);
	SYSCON_ADD(L, ntop, SO_RCVBUF);
	SYSCON_ADD(L, ntop, SO_REUSEADDR);
	SYSCON_ADD(L, ntop, SO_REUSEPORT);
	SYSCON_ADD(L, ntop, SO_SNDBUF);
	SYSCON_ADD(L, ntop, SO_TIMESTAMP);
	SYSCON_ADD(L, ntop, TCP_NODELAY);
	SYSCON_ADD(L, ntop, TCP_CORK);
	SYSCON_ADD(L, ntop, TCP_KEEPIDLE);
	SYSCON_ADD(L, ntop, TCP_KEEPINTVL);
	SYSCON_ADD(L, ntop, TCP_KEEPCNT);
	SYSCON_ADD(L, ntop, TCP_SYNCNT);
	SYSCON_ADD(L, ntop, NETLINK_ROUTE);
	SYSCON_ADD(L, ntop, NETLINK_SELINUX);
	SYSCON_ADD(L, ntop, NETLINK_AUDIT);
	SYSCON_ADD(L, ntop, NETLINK_CONNECTOR);
	SYSCON_ADD(L, ntop, NETLINK_NETFILTER);
	SYSCON_ADD(L, ntop, NETLINK_SOCK_DIAG);
	SYSCON_ADD(L, ntop, NETLINK_KOBJECT_UEVENT);
	SYSCON_ADD(L, ntop, NETLINK_GENERIC);

	/* flags for send/recv/sendto/recvfrom system calls */
	SYSCON_ADD(L, ntop, MSG_CONFIRM);
	SYSCON_ADD(L, ntop, MSG_DONTROUTE);
	SYSCON_ADD(L, ntop, MSG_DONTWAIT);
	SYSCON_ADD(L, ntop, MSG_EOR);
	SYSCON_ADD(L, ntop, MSG_MORE);
	SYSCON_ADD(L, ntop, MSG_NOSIGNAL);
	SYSCON_ADD(L, ntop, MSG_OOB);
	SYSCON_ADD(L, ntop, MSG_PEEK);
	SYSCON_ADD(L, ntop, MSG_TRUNC);
	SYSCON_ADD(L, ntop, MSG_WAITALL);

	/* constants for IO `poll */
	SYSCON_ADD(L, ntop, POLLIN);
	SYSCON_ADD(L, ntop, POLLPRI);
	SYSCON_ADD(L, ntop, POLLOUT);
	SYSCON_ADD(L, ntop, POLLERR);
	SYSCON_ADD(L, ntop, POLLHUP);
	SYSCON_ADD(L, ntop, POLLNVAL);

	/* add constants for signal handling */
	SYSCON_ADD(L, ntop, SIGHUP);
	SYSCON_ADD(L, ntop, SIGINT);
	SYSCON_ADD(L, ntop, SIGQUIT);
	SYSCON_ADD(L, ntop, SIGILL);
	SYSCON_ADD(L, ntop, SIGTRAP);
	SYSCON_ADD(L, ntop, SIGABRT);
	SYSCON_ADD(L, ntop, SIGBUS);
	SYSCON_ADD(L, ntop, SIGFPE);
	SYSCON_ADD(L, ntop, SIGKILL);
	SYSCON_ADD(L, ntop, SIGUSR1);
	SYSCON_ADD(L, ntop, SIGSEGV);
	SYSCON_ADD(L, ntop, SIGUSR2);
	SYSCON_ADD(L, ntop, SIGPIPE);
	SYSCON_ADD(L, ntop, SIGALRM);
	SYSCON_ADD(L, ntop, SIGTERM);
#ifdef SIGSTKFLT
	SYSCON_ADD(L, ntop, SIGSTKFLT);
#endif
	SYSCON_ADD(L, ntop, SIGCHLD);
	SYSCON_ADD(L, ntop, SIGCONT);
	SYSCON_ADD(L, ntop, SIGSTOP);
	SYSCON_ADD(L, ntop, SIGTSTP);
	SYSCON_ADD(L, ntop, SIGTTIN);
	SYSCON_ADD(L, ntop, SIGTTOU);
	SYSCON_ADD(L, ntop, SIGURG);
	SYSCON_ADD(L, ntop, SIGXCPU);
	SYSCON_ADD(L, ntop, SIGXFSZ);
	SYSCON_ADD(L, ntop, SIGVTALRM);
	SYSCON_ADD(L, ntop, SIGPROF);
	SYSCON_ADD(L, ntop, SIGWINCH);
	SYSCON_ADD(L, ntop, SIGIO);
	SYSCON_ADD(L, ntop, SIGPWR);
	SYSCON_ADD(L, ntop, SIGSYS);
	SYSCON_ADD(L, ntop, SIGRTMIN);

	/* inotify related definitions */
	SYSCON_ADD(L, ntop, IN_ACCESS);
	SYSCON_ADD(L, ntop, IN_ATTRIB);
	SYSCON_ADD(L, ntop, IN_CLOSE_WRITE);
	SYSCON_ADD(L, ntop, IN_CLOSE_NOWRITE);
	SYSCON_ADD(L, ntop, IN_CREATE);
	SYSCON_ADD(L, ntop, IN_DELETE);
	SYSCON_ADD(L, ntop, IN_DELETE_SELF);
	SYSCON_ADD(L, ntop, IN_MODIFY);
	SYSCON_ADD(L, ntop, IN_MOVE_SELF);
	SYSCON_ADD(L, ntop, IN_MOVED_FROM);
	SYSCON_ADD(L, ntop, IN_MOVED_TO);
	SYSCON_ADD(L, ntop, IN_OPEN);
	SYSCON_ADD(L, ntop, IN_MOVE);
	SYSCON_ADD(L, ntop, IN_CLOSE);
	SYSCON_ADD(L, ntop, IN_DONT_FOLLOW);
	SYSCON_ADD(L, ntop, IN_EXCL_UNLINK);
	SYSCON_ADD(L, ntop, IN_MASK_ADD);
	SYSCON_ADD(L, ntop, IN_ONESHOT);
	SYSCON_ADD(L, ntop, IN_ONLYDIR);
#ifdef IN_MASK_CREATE
	SYSCON_ADD(L, ntop, IN_MASK_CREATE);
#endif
	SYSCON_ADD(L, ntop, IN_IGNORED);
	SYSCON_ADD(L, ntop, IN_ISDIR);
	SYSCON_ADD(L, ntop, IN_Q_OVERFLOW);
	SYSCON_ADD(L, ntop, IN_UNMOUNT);

	/* flags for `glob(3) */
	SYSCON_ADD(L, ntop, GLOB_ERR);
	SYSCON_ADD(L, ntop, GLOB_MARK);
	SYSCON_ADD(L, ntop, GLOB_NOSORT);
	SYSCON_ADD(L, ntop, GLOB_DOOFFS);
	SYSCON_ADD(L, ntop, GLOB_NOCHECK);
	SYSCON_ADD(L, ntop, GLOB_APPEND);
	SYSCON_ADD(L, ntop, GLOB_NOESCAPE);

	/* operation definitions for `fcntl(2) */
	SYSCON_ADD(L, ntop, F_DUPFD);
	SYSCON_ADD(L, ntop, F_DUPFD_CLOEXEC);
	SYSCON_ADD(L, ntop, F_GETFD);
	SYSCON_ADD(L, ntop, F_SETFD);
	SYSCON_ADD(L, ntop, FD_CLOEXEC);
	SYSCON_ADD(L, ntop, F_GETFL);
	SYSCON_ADD(L, ntop, F_SETFL);
	SYSCON_ADD(L, ntop, F_NOTIFY);
	SYSCON_ADD(L, ntop, F_SETPIPE_SZ);
	SYSCON_ADD(L, ntop, F_GETPIPE_SZ);

	/* flags for umount/mount system calls */
	SYSCON_ADD(L, ntop, MNT_FORCE);
	SYSCON_ADD(L, ntop, MNT_DETACH);
	SYSCON_ADD(L, ntop, MNT_EXPIRE);
	SYSCON_ADD(L, ntop, UMOUNT_NOFOLLOW);
	SYSCON_ADD(L, ntop, MS_DIRSYNC);
	SYSCON_ADD(L, ntop, MS_LAZYTIME);
	SYSCON_ADD(L, ntop, MS_MANDLOCK);
	SYSCON_ADD(L, ntop, MS_NOATIME);
	SYSCON_ADD(L, ntop, MS_NODEV);
	SYSCON_ADD(L, ntop, MS_NODIRATIME);
	SYSCON_ADD(L, ntop, MS_NOEXEC);
	SYSCON_ADD(L, ntop, MS_NOSUID);
	SYSCON_ADD(L, ntop, MS_RDONLY);
	SYSCON_ADD(L, ntop, MS_REC);
	SYSCON_ADD(L, ntop, MS_RELATIME);
	SYSCON_ADD(L, ntop, MS_SILENT);
	SYSCON_ADD(L, ntop, MS_STRICTATIME);
	SYSCON_ADD(L, ntop, MS_SYNCHRONOUS);
#ifdef MS_NOSYMFOLLOW
	SYSCON_ADD(L, ntop, MS_NOSYMFOLLOW);
#endif
	SYSCON_ADD(L, ntop, MS_SHARED);
	SYSCON_ADD(L, ntop, MS_PRIVATE);
	SYSCON_ADD(L, ntop, MS_SLAVE);
	SYSCON_ADD(L, ntop, MS_UNBINDABLE);
	SYSCON_ADD(L, ntop, MS_MOVE);
	SYSCON_ADD(L, ntop, MS_REMOUNT);

	/* access(2) mode bits */
	SYSCON_ADD(L, ntop, F_OK);
	SYSCON_ADD(L, ntop, R_OK);
	SYSCON_ADD(L, ntop, W_OK);
	SYSCON_ADD(L, ntop, X_OK);

	/* resource limit selectors for getrlimit(2)/setrlimit(2) */
	SYSCON_ADD(L, ntop, RLIMIT_CPU);
	SYSCON_ADD(L, ntop, RLIMIT_FSIZE);
	SYSCON_ADD(L, ntop, RLIMIT_DATA);
	SYSCON_ADD(L, ntop, RLIMIT_STACK);
	SYSCON_ADD(L, ntop, RLIMIT_CORE);
	SYSCON_ADD(L, ntop, RLIMIT_RSS);
	SYSCON_ADD(L, ntop, RLIMIT_NPROC);
	SYSCON_ADD(L, ntop, RLIMIT_NOFILE);
	SYSCON_ADD(L, ntop, RLIMIT_MEMLOCK);
	SYSCON_ADD(L, ntop, RLIMIT_AS);
	SYSCON_ADD(L, ntop, RLIMIT_LOCKS);
	SYSCON_ADD(L, ntop, RLIMIT_SIGPENDING);
	SYSCON_ADD(L, ntop, RLIMIT_MSGQUEUE);
	SYSCON_ADD(L, ntop, RLIMIT_NICE);
	SYSCON_ADD(L, ntop, RLIMIT_RTPRIO);
	SYSCON_ADD(L, ntop, RLIMIT_RTTIME);

	/* error constants */
	SYSCON_ADD(L, ntop, EPERM);
	SYSCON_ADD(L, ntop, ENOENT);
	SYSCON_ADD(L, ntop, ESRCH);
	SYSCON_ADD(L, ntop, EINTR);
	SYSCON_ADD(L, ntop, EIO);
	SYSCON_ADD(L, ntop, ENXIO);
	SYSCON_ADD(L, ntop, E2BIG);
	SYSCON_ADD(L, ntop, ENOEXEC);
	SYSCON_ADD(L, ntop, EBADF);
	SYSCON_ADD(L, ntop, ECHILD);
	SYSCON_ADD(L, ntop, EAGAIN);
	SYSCON_ADD(L, ntop, ENOMEM);
	SYSCON_ADD(L, ntop, EACCES);
	SYSCON_ADD(L, ntop, EFAULT);
	SYSCON_ADD(L, ntop, ENOTBLK);
	SYSCON_ADD(L, ntop, EBUSY);
	SYSCON_ADD(L, ntop, EEXIST);
	SYSCON_ADD(L, ntop, EXDEV);
	SYSCON_ADD(L, ntop, ENODEV);
	SYSCON_ADD(L, ntop, ENOTDIR);
	SYSCON_ADD(L, ntop, EISDIR);
	SYSCON_ADD(L, ntop, EINVAL);
	SYSCON_ADD(L, ntop, ENFILE);
	SYSCON_ADD(L, ntop, EMFILE);
	SYSCON_ADD(L, ntop, ENOTTY);
	SYSCON_ADD(L, ntop, ETXTBSY);
	SYSCON_ADD(L, ntop, EFBIG);
	SYSCON_ADD(L, ntop, ENOSPC);
	SYSCON_ADD(L, ntop, ESPIPE);
	SYSCON_ADD(L, ntop, EROFS);
	SYSCON_ADD(L, ntop, EMLINK);
	SYSCON_ADD(L, ntop, EPIPE);
	SYSCON_ADD(L, ntop, EDOM);
	SYSCON_ADD(L, ntop, ERANGE);
	SYSCON_ADD(L, ntop, EDEADLK);
	SYSCON_ADD(L, ntop, ENAMETOOLONG);
	SYSCON_ADD(L, ntop, ENOLCK);
	SYSCON_ADD(L, ntop, ENOSYS);
	SYSCON_ADD(L, ntop, ENOTEMPTY);
	SYSCON_ADD(L, ntop, ELOOP);
	SYSCON_ADD(L, ntop, EWOULDBLOCK);
	SYSCON_ADD(L, ntop, ENOMSG);
	SYSCON_ADD(L, ntop, EIDRM);
	SYSCON_ADD(L, ntop, ECHRNG);
	SYSCON_ADD(L, ntop, EL2NSYNC);
	SYSCON_ADD(L, ntop, EL3HLT);
	SYSCON_ADD(L, ntop, EL3RST);
	SYSCON_ADD(L, ntop, ELNRNG);
	SYSCON_ADD(L, ntop, EUNATCH);
	SYSCON_ADD(L, ntop, ENOCSI);
	SYSCON_ADD(L, ntop, EL2HLT);
	SYSCON_ADD(L, ntop, EBADE);
	SYSCON_ADD(L, ntop, EBADR);
	SYSCON_ADD(L, ntop, EXFULL);
	SYSCON_ADD(L, ntop, ENOANO);
	SYSCON_ADD(L, ntop, EBADRQC);
	SYSCON_ADD(L, ntop, EBADSLT);
	SYSCON_ADD(L, ntop, EDEADLOCK);
	SYSCON_ADD(L, ntop, EBFONT);
	SYSCON_ADD(L, ntop, ENOSTR);
	SYSCON_ADD(L, ntop, ENODATA);
	SYSCON_ADD(L, ntop, ETIME);
	SYSCON_ADD(L, ntop, ENOSR);
	SYSCON_ADD(L, ntop, ENONET);
	SYSCON_ADD(L, ntop, ENOPKG);
	SYSCON_ADD(L, ntop, EREMOTE);
	SYSCON_ADD(L, ntop, ENOLINK);
	SYSCON_ADD(L, ntop, EADV);
	SYSCON_ADD(L, ntop, ESRMNT);
	SYSCON_ADD(L, ntop, ECOMM);
	SYSCON_ADD(L, ntop, EPROTO);
	SYSCON_ADD(L, ntop, EMULTIHOP);
	SYSCON_ADD(L, ntop, EDOTDOT);
	SYSCON_ADD(L, ntop, EBADMSG);
	SYSCON_ADD(L, ntop, EOVERFLOW);
	SYSCON_ADD(L, ntop, ENOTUNIQ);
	SYSCON_ADD(L, ntop, EBADFD);
	SYSCON_ADD(L, ntop, EREMCHG);
	SYSCON_ADD(L, ntop, ELIBACC);
	SYSCON_ADD(L, ntop, ELIBBAD);
	SYSCON_ADD(L, ntop, ELIBSCN);
	SYSCON_ADD(L, ntop, ELIBMAX);
	SYSCON_ADD(L, ntop, ELIBEXEC);
	SYSCON_ADD(L, ntop, EILSEQ);
	SYSCON_ADD(L, ntop, ERESTART);
	SYSCON_ADD(L, ntop, ESTRPIPE);
	SYSCON_ADD(L, ntop, EUSERS);
	SYSCON_ADD(L, ntop, ENOTSOCK);
	SYSCON_ADD(L, ntop, EDESTADDRREQ);
	SYSCON_ADD(L, ntop, EMSGSIZE);
	SYSCON_ADD(L, ntop, EPROTOTYPE);
	SYSCON_ADD(L, ntop, ENOPROTOOPT);
	SYSCON_ADD(L, ntop, EPROTONOSUPPORT);
	SYSCON_ADD(L, ntop, ESOCKTNOSUPPORT);
	SYSCON_ADD(L, ntop, EOPNOTSUPP);
	SYSCON_ADD(L, ntop, EPFNOSUPPORT);
	SYSCON_ADD(L, ntop, EAFNOSUPPORT);
	SYSCON_ADD(L, ntop, EADDRINUSE);
	SYSCON_ADD(L, ntop, EADDRNOTAVAIL);
	SYSCON_ADD(L, ntop, ENETDOWN);
	SYSCON_ADD(L, ntop, ENETUNREACH);
	SYSCON_ADD(L, ntop, ENETRESET);
	SYSCON_ADD(L, ntop, ECONNABORTED);
	SYSCON_ADD(L, ntop, ECONNRESET);
	SYSCON_ADD(L, ntop, ENOBUFS);
	SYSCON_ADD(L, ntop, EISCONN);
	SYSCON_ADD(L, ntop, ENOTCONN);
	SYSCON_ADD(L, ntop, ESHUTDOWN);
	SYSCON_ADD(L, ntop, ETOOMANYREFS);
	SYSCON_ADD(L, ntop, ETIMEDOUT);
	SYSCON_ADD(L, ntop, ECONNREFUSED);
	SYSCON_ADD(L, ntop, EHOSTDOWN);
	SYSCON_ADD(L, ntop, EHOSTUNREACH);
	SYSCON_ADD(L, ntop, EALREADY);
	SYSCON_ADD(L, ntop, EINPROGRESS);
	SYSCON_ADD(L, ntop, ESTALE);
	SYSCON_ADD(L, ntop, EUCLEAN);
	SYSCON_ADD(L, ntop, ENOTNAM);
	SYSCON_ADD(L, ntop, ENAVAIL);
	SYSCON_ADD(L, ntop, EISNAM);
	SYSCON_ADD(L, ntop, EREMOTEIO);
	SYSCON_ADD(L, ntop, EDQUOT);
	SYSCON_ADD(L, ntop, ENOMEDIUM);
	SYSCON_ADD(L, ntop, EMEDIUMTYPE);
	SYSCON_ADD(L, ntop, ECANCELED);
	SYSCON_ADD(L, ntop, ENOKEY);
	SYSCON_ADD(L, ntop, EKEYEXPIRED);
	SYSCON_ADD(L, ntop, EKEYREVOKED);
	SYSCON_ADD(L, ntop, EKEYREJECTED);
	SYSCON_ADD(L, ntop, EOWNERDEAD);
	SYSCON_ADD(L, ntop, ENOTRECOVERABLE);
	SYSCON_ADD(L, ntop, ERFKILL);
	SYSCON_ADD(L, ntop, ENOTSUP);

	return 1;
}
