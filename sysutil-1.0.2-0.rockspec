rockspec_format = "3.0"

package = "sysutil"
version = "1.0.2-0"

source = {
	url = "https://github.com/jaqchen/sysutil/archive/refs/tags/v1.0.2.tar.gz",
	dir = "sysutil-1.0.2",
}

description = {
	summary = "Small Linux system utilities for Lua (processes, files, sockets, signals)",
	detailed = [[
		sysutil is a compact compiled Lua module for Linux system programming.
		It provides a command executor (sysutil.call), process/signal control,
		file and directory operations, descriptor and pipe helpers, IPv4/IPv6/
		AF_UNIX sockets, inotify, resource limits, mounts, time helpers,
		Base64, SHA-256, and secure random data. System constants such as
		O_*, AF_*, SOCK_*, E*, RLIMIT_*, and signal numbers are exported from
		the same module and are taken from the headers used at build time, so
		they are correct for each CPU architecture.

		The companion module sysutil.cgroup provides cgroup v2 operations.
		The module supports Lua 5.1 through 5.4 and has no Lua userdata or
		third-party runtime dependencies.
	]],
	homepage = "https://github.com/jaqchen/sysutil",
	issues_url = "https://github.com/jaqchen/sysutil/issues",
	license = "Apache-2.0",
	labels = {
		"linux", "system", "process", "filesystem", "socket", "embedded",
		"inotify", "posix", "sha256", "base64", "cgroup",
	},
}

supported_platforms = {
	"linux",
}

dependencies = {
	"lua >= 5.1",
}

build = {
	type = "make",

	build_target = "sysutil.so",
	-- The Makefile's install target writes to a system prefix. LuaRocks must
	-- install the files below into its own tree instead.
	install_pass = false,

	build_variables = {
		LUA_INCDIR = "$(LUA_INCDIR)",
		CFLAGS = "$(CFLAGS)",
	},

	install = {
		lib = {
			["sysutil"] = "sysutil.so",
		},
		lua = {
			["sysutil.cgroup"] = "sysutil/cgroup.lua",
		},
	},
}
