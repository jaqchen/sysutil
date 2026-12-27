--
-- Minimal dependency-free test helper for the sysutil test suite.
--
-- Every test file is a stand-alone Lua script.  On success it prints a
-- single PASS line and exits with status 0.  A test that cannot run in the
-- current environment should call T.skip(); it prints SKIP and exits with
-- status 77 so tests/run.lua can count it separately.
--

local T = { checks = 0 }
local cleanup = {}

local function shellquote(s)
	return "'" .. tostring(s):gsub("'", "'\\''") .. "'"
end

local function format_value(v)
	if type(v) == "string" then
		if #v > 160 then
			v = v:sub(1, 157) .. "..."
		end
		return string.format("%q", v)
	end
	return tostring(v)
end

local function command_ok(cmd)
	local a, b = os.execute(cmd)
	if type(a) == "number" then
		return a == 0
	end
	return a == true
end

function T.cleanup_add(path)
	cleanup[#cleanup + 1] = path
end

function T.cleanup_all()
	for idx = #cleanup, 1, -1 do
		os.execute("rm -rf " .. shellquote(cleanup[idx]))
		cleanup[idx] = nil
	end
end

function T.skip(reason)
	T.cleanup_all()
	io.stdout:write("SKIP: ", tostring(reason or "not supported"), "\n")
	io.stdout:flush()
	os.exit(77)
end

function T.is_root()
	local f = io.open("/proc/self/status", "r")
	if not f then
		return false
	end
	for line in f:lines() do
		local uid = line:match("^Uid:%s+(%d+)")
		if uid then
			f:close()
			return uid == "0"
		end
	end
	f:close()
	return false
end

function T.ok(cond, msg)
	T.checks = T.checks + 1
	if not cond then
		error(string.format("assertion failed: %s",
			msg or "value is false or nil"), 2)
	end
end

function T.eq(actual, expected, msg)
	T.checks = T.checks + 1
	if actual ~= expected then
		error(string.format(
			"assertion failed: %s\n  expected: %s\n    actual: %s",
			msg or "values differ",
			format_value(expected), format_value(actual)), 2)
	end
end

function T.neq(actual, unexpected, msg)
	T.checks = T.checks + 1
	if actual == unexpected then
		error(string.format(
			"assertion failed: %s\n  did not expect: %s",
			msg or "values should differ", format_value(unexpected)), 2)
	end
end

function T.type_is(value, expected, msg)
	T.checks = T.checks + 1
	if type(value) ~= expected then
		error(string.format(
			"assertion failed: %s\n  expected type: %s\n    actual type: %s (%s)",
			msg or "unexpected type", expected, type(value),
			format_value(value)), 2)
	end
end

function T.nil_err(value, err, expected_err, msg)
	T.checks = T.checks + 2
	if value ~= nil then
		error(string.format(
			"assertion failed: %s\n  expected nil, got %s",
			msg or "expected failure", format_value(value)), 2)
	end
	if expected_err ~= nil then
		if err ~= expected_err then
			error(string.format(
				"assertion failed: %s\n  expected errno: %s\n    actual errno: %s",
				msg or "wrong error number",
				format_value(expected_err), format_value(err)), 2)
		end
	elseif type(err) ~= "number" then
		error(string.format(
			"assertion failed: %s\n  expected numeric error, got %s",
			msg or "missing error number", format_value(err)), 2)
	end
end

function T.false_err(ok, err, expected_err, msg)
	T.checks = T.checks + 2
	if ok ~= false then
		error(string.format(
			"assertion failed: %s\n  expected false, got %s",
			msg or "expected failure", format_value(ok)), 2)
	end
	if err ~= expected_err then
		error(string.format(
			"assertion failed: %s\n  expected errno: %s\n    actual errno: %s",
			msg or "wrong error number",
			format_value(expected_err), format_value(err)), 2)
	end
end

function T.write_file(path, data)
	local f, err = io.open(path, "wb")
	if not f then
		error("unable to open " .. path .. ": " .. tostring(err))
	end
	f:write(data)
	f:close()
end

function T.read_file(path)
	local f, err = io.open(path, "rb")
	if not f then
		return nil, err
	end
	local data = f:read("*a")
	f:close()
	return data
end

-- Create a unique temporary directory and register it for cleanup.
function T.tmpdir(tag)
	local base = os.tmpname()
	os.remove(base)
	local path = base .. "-" .. (tag or "sysutil")
	if not command_ok("mkdir -p " .. shellquote(path)) then
		error("failed to create temporary directory: " .. path)
	end
	T.cleanup_add(path)
	return path
end

function T.tmpfile(tag)
	local dir = T.tmpdir(tag)
	return dir .. "/file"
end

function T.finish(name)
	T.cleanup_all()
	io.stdout:write(string.format("PASS: %s (%d checks)\n",
		name or "test", T.checks))
	io.stdout:flush()
end

T.shellquote = shellquote

return T
