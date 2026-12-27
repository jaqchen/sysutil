local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local function child_exit(status)
	local ok, code = M.exitval(status)
	return ok, code
end

-- Argument validation.
local ok, err = M.call()
t.nil_err(ok, err, M.EINVAL, "missing arguments")

ok, err = M.call("not-options", "/bin/true")
t.nil_err(ok, err, M.EINVAL, "options must be an integer")

ok, err = M.call(M.OPT_OUTPUT, 42)
t.nil_err(ok, err, M.EINVAL, "command must be a string or a table")

-- Capturing stdout and decoding the wait status.
local status, output = M.call(M.OPT_OUTPUT + M.OPT_RSTRIP,
	"/bin/echo", "hello")
t.eq(status, 0)
t.eq(output, "hello")
local exited, code = child_exit(status)
t.eq(exited, true)
t.eq(code, 0)

status = M.call(M.OPT_NULLIO, "/bin/sh", "-c", "exit 3")
t.eq(status, 3 * 256, "call returns the raw wait status")
exited, code = child_exit(status)
t.eq(exited, true)
t.eq(code, 3)

-- A command table plus an input string in the third argument.
status, output = M.call(M.OPT_OUTPUT + M.OPT_RSTRIP,
	{ "/bin/cat" }, "table input")
t.eq(status, 0)
t.eq(output, "table input")

-- Interactive use with NOWAIT, INPUT, and OUTPUT.
local pid, stdin_fd, stdout_fd = M.call(
	M.OPT_INPUT + M.OPT_OUTPUT + M.OPT_NOWAIT, { "/bin/cat" })
t.type_is(pid, "number")
t.type_is(stdin_fd, "number")
t.type_is(stdout_fd, "number")
t.eq(M.write(stdin_fd, "ping\n"), 5)
M.close(stdin_fd)
local input_output = M.read(stdout_fd, 64)
M.close(stdout_fd)
t.eq(input_output, "ping\n")
local alive, wait_status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
t.eq(child_exit(wait_status), true)

-- NULLIO points standard descriptors at /dev/null.
status, output = M.call(M.OPT_NULLIO + M.OPT_OUTPUT + M.OPT_RSTRIP,
	"/bin/sh", "-c",
	"readlink /proc/self/fd/0; readlink /proc/self/fd/2")
t.eq(status, 0)
t.eq(output, "/dev/null\n/dev/null")

-- OUTALL captures stdout and stderr together.
status, output = M.call(M.OPT_OUTALL + M.OPT_RSTRIP,
	"/bin/sh", "-c", "echo to-stdout; echo to-stderr >&2")
t.eq(status, 0)
t.ok(output:find("to-stdout", 1, true) ~= nil)
t.ok(output:find("to-stderr", 1, true) ~= nil)

-- RSTRIP only removes trailing whitespace.
status, output = M.call(M.OPT_OUTPUT + M.OPT_RSTRIP,
	"/bin/echo", "  spaced  ")
t.eq(status, 0)
t.eq(output, "  spaced")

-- The default capture limit is 8 KiB; the upper option bits raise it.
local large_command = "head -c 20000 /dev/zero | tr '\\0' x"
status, output = M.call(M.OPT_OUTPUT, "/bin/sh", "-c", large_command)
t.eq(status, 0)
t.eq(#output, 8192, "default capture limit")

status, output = M.call(M.OPT_OUTPUT + 0x10000, "/bin/sh", "-c",
	large_command)
t.eq(status, 0)
t.eq(#output, 20000, "custom capture limit")

-- NOWAIT without INPUT or OUTPUT returns three values and no pipes.
local npid, nin, nout = M.call(M.OPT_NOWAIT, "/bin/true")
t.type_is(npid, "number")
t.eq(nin, -1)
t.eq(nout, -1)
M.waitpid(npid)

-- OPT_CLOSER closes inherited descriptors above stderr.
local devnull = M.open("/dev/null", M.O_RDONLY)
local fd42 = M.dup(devnull, 42)
status, output = M.call(M.OPT_OUTPUT + M.OPT_CLOSER,
	"/bin/sh", "-c",
	"test -e /proc/$$/fd/42 && echo open || echo closed")
t.eq(status, 0)
t.eq(output, "closed\n")

status, output = M.call(M.OPT_OUTPUT, "/bin/sh", "-c",
	"test -e /proc/$$/fd/42 && echo open || echo closed")
t.eq(status, 0)
t.eq(output, "open\n", "without OPT_CLOSER the descriptor is inherited")
M.close(devnull, fd42)

-- OPT_LOWPRI lowers the child's nice value.
if M.access("/usr/bin/nice", M.X_OK) == 0 then
	status, output = M.call(
		M.OPT_OUTPUT + M.OPT_LOWPRI + M.OPT_RSTRIP, "/usr/bin/nice")
	t.eq(status, 0)
	t.eq(output, "19")
end

-- OPT_SYMLINK replaces argv[0] with the next argument.
status, output = M.call(M.OPT_OUTPUT + M.OPT_SYMLINK + M.OPT_RSTRIP,
	"/bin/sh", "sh", "-c", "echo symlinked")
t.eq(status, 0)
t.eq(output, "symlinked")

-- OPT_EXEC replaces the current process.
pid = M.fork()
if pid == 0 then
	M.call(M.OPT_EXEC, "/bin/sh", "-c", "exit 42")
	M.exit(99, true)
end
alive, wait_status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
exited, code = child_exit(wait_status)
t.eq(exited, true)
t.eq(code, 42)

-- Failed execs are reported by the child's exit code 94.
status, output = M.call(M.OPT_OUTPUT + M.OPT_OUTALL,
	"/sysutil-no-such-executable")
exited, code = child_exit(status)
t.eq(exited, true)
t.eq(code, 94)
t.ok(output:find("failed to run application", 1, true) ~= nil)

-- INPUT requires NOWAIT, and the failure is reported as EFAULT.
local bad, bad_err = M.call(M.OPT_INPUT, "/bin/cat")
t.nil_err(bad, bad_err, M.EFAULT)

-- Return arity: output is only returned when it is non-empty.
t.eq(select("#", M.call(M.OPT_OUTPUT, "/bin/true")), 1)
t.eq(select("#", M.call(M.OPT_OUTPUT, "/bin/echo", "x")), 2)

t.finish("call")
