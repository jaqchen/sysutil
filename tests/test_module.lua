local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.OPT_NULLIO, 0x01)
t.eq(M.OPT_INPUT, 0x02)
t.eq(M.OPT_OUTPUT, 0x04)
t.eq(M.OPT_OUTALL, 0x08)
t.eq(M.OPT_NOWAIT, 0x10)
t.eq(M.OPT_CLOSER, 0x20)
t.eq(M.OPT_LOWPRI, 0x40)
t.eq(M.OPT_EXEC, 0x80)
t.eq(M.OPT_SYMLINK, 0x100)
t.eq(M.OPT_RSTRIP, 0x200)

t.type_is(M.SIZEOF_PTR, "number")
t.ok(M.SIZEOF_PTR > 0)

t.eq(M.F_OK, 0)
t.eq(M.R_OK, 4)
t.eq(M.W_OK, 2)
t.eq(M.X_OK, 1)

local required_constants = {
	"SEEK_SET", "SEEK_CUR", "SEEK_END",
	"GRND_NONBLOCK", "GRND_RANDOM",
	"O_RDONLY", "O_WRONLY", "O_RDWR", "O_CREAT", "O_TRUNC",
	"AF_INET", "AF_INET6", "AF_UNIX", "AF_NETLINK",
	"SOCK_STREAM", "SOCK_DGRAM", "SOCK_RAW",
	"IPPROTO_TCP", "IPPROTO_UDP",
	"SOL_SOCKET", "SO_REUSEADDR", "TCP_NODELAY",
	"MSG_DONTWAIT", "POLLIN", "SIGHUP", "SIGTERM",
	"IN_MODIFY", "IN_CREATE", "GLOB_NOCHECK",
	"F_GETFD", "F_GETFL", "FD_CLOEXEC",
	"MS_RDONLY", "MNT_DETACH",
	"EPERM", "ENOENT", "EAGAIN", "EINVAL", "ETIMEDOUT",
	"RLIMIT_NOFILE", "RLIMIT_CPU",
}
for _, name in ipairs(required_constants) do
	t.type_is(M[name], "number", name)
end

local C = require "sysutil.cgroup"
t.type_is(C, "table")
for _, name in ipairs({
	"create", "attach", "detach", "set", "get", "destroy",
}) do
	t.type_is(C[name], "function", "sysutil.cgroup." .. name)
end

t.finish("module")
