# `sysutil` constants reference

Every numeric field exported by `require "sysutil"` is listed below.
The values are the constants defined by the system headers at the time the
module was compiled, not hard-coded numbers. They **must not** be assumed to
have the same numeric value on another CPU architecture, C library, or
kernel configuration. Always use the named field, for example
`sysutil.O_CLOEXEC` or `sysutil.ENOENT`.

`sysutil` additionally exports functions and the `call` option flags. See
the [API reference](api.md) and the [detailed `call` guide](../README.md#the-call-method).
The value of `SIZEOF_PTR` is architecture-dependent (4 on 32-bit builds and
8 on 64-bit builds on typical Linux systems).


## Module option flags

These constants are bit flags for the options word passed to
[`call`](../README.md#the-call-method). The low ten bits are flags; bits 16-30
of the same word may additionally carry a capture-buffer size, as explained
in the `call` guide. `SIZEOF_PTR` is the size of a native pointer (4 or 8)
for the architecture the module was compiled for.

| Constant | Value | Meaning |
| --- | --- | --- |
| `OPT_NULLIO` | 0x01 | Redirect the child's stdin, stdout, and stderr to `/dev/null` before applying other stdio options. |
| `OPT_INPUT` | 0x02 | Create a stdin pipe. With `OPT_NOWAIT`, the parent receives the write end; this option requires `OPT_NOWAIT`. |
| `OPT_OUTPUT` | 0x04 | Capture the child's stdout through a pipe and return the captured text after the child exits. |
| `OPT_OUTALL` | 0x08 | Capture both stdout and stderr; stderr is redirected to the same pipe as stdout. |
| `OPT_NOWAIT` | 0x10 | Return immediately with the child PID and requested pipe descriptors instead of waiting for the child. |
| `OPT_CLOSER` | 0x20 | Close inherited descriptors above stderr in the child before `exec`. |
| `OPT_LOWPRI` | 0x40 | Lower child priority with nice value 19 and the `SCHED_IDLE` scheduler on a best-effort basis. |
| `OPT_EXEC` | 0x80 | Do not fork; replace the current process by `exec`. If `exec` fails the process exits with code 94. |
| `OPT_SYMLINK` | 0x100 | Use the next command word as `argv[0]`; useful for BusyBox-style multi-call binaries and for applet-style links. |
| `OPT_RSTRIP` | 0x200 | Strip trailing spaces, tabs, CR, LF, and NUL bytes from captured output. |
| `SIZEOF_PTR` | - | Size of a native pointer in bytes for the compiling architecture. |

## File access modes

Modes for [`access`](api.md#access). Combine the permission bits when
asking for more than one kind of access; `F_OK` is 0 and checks existence
only.

| Constant | Meaning |
| --- | --- |
| `F_OK` | Test only that the path exists. |
| `R_OK` | Test for read permission. |
| `W_OK` | Test for write permission. |
| `X_OK` | Test for execute (or directory search) permission. |

## File open flags

Flags for [`open`](api.md#open), passed as a numeric argument. They come
from `<fcntl.h>` and may be combined. The first three select the access
mode and are mutually exclusive.

| Constant | Meaning |
| --- | --- |
| `O_RDONLY` | Open read-only. |
| `O_WRONLY` | Open write-only. |
| `O_RDWR` | Open for reading and writing. |
| `O_APPEND` | Append writes at the end of the file. |
| `O_ASYNC` | Enable asynchronous I/O notification for the descriptor. |
| `O_CLOEXEC` | Close the descriptor on `exec`. |
| `O_CREAT` | Create the file if it does not exist. |
| `O_DIRECT` | Try to bypass the page cache for reads and writes. |
| `O_DIRECTORY` | Fail unless the path is a directory. |
| `O_DSYNC` | Synchronize data on writes (data-only sync). |
| `O_EXCL` | With `O_CREAT`, fail if the file already exists. |
| `O_LARGEFILE` | Allow files larger than 2 GiB on 32-bit systems. |
| `O_NOATIME` | Do not update the access time. |
| `O_NOCTTY` | Do not make the opened terminal the controlling terminal. |
| `O_NOFOLLOW` | Do not follow a trailing symbolic link. |
| `O_NONBLOCK` | Open in non-blocking mode. |
| `O_PATH` | Obtain a path-only descriptor. |
| `O_SYNC` | Synchronize data and metadata on writes. |
| `O_TMPFILE` | Create an unnamed temporary regular file in the target directory. |
| `O_TRUNC` | Truncate the file to length zero if it exists. |

## `lseek` whence values

The origin for the offset argument of [`lseek`](api.md#lseek).

| Constant | Meaning |
| --- | --- |
| `SEEK_SET` | The offset is absolute from the beginning of the file. |
| `SEEK_CUR` | The offset is relative to the current position. |
| `SEEK_END` | The offset is relative to the end of the file. |

## Randomness flags

Flags for [`getrandom`](api.md#getrandom).

| Constant | Meaning |
| --- | --- |
| `GRND_NONBLOCK` | Do not block if the entropy pool is not initialized; fail with `EAGAIN` instead. |
| `GRND_RANDOM` | Read from the blocking pool when available (legacy behavior). |

## `fcntl` and descriptor flags

Commands and flags for [`fcntl`](api.md#fcntl), [`cloexec`](api.md#cloexec), and
[`nonblock`](api.md#nonblock).

| Constant | Meaning |
| --- | --- |
| `F_DUPFD` | Duplicate a descriptor to the lowest free number at or above the argument. |
| `F_DUPFD_CLOEXEC` | Like `F_DUPFD`, also setting `FD_CLOEXEC`. |
| `F_GETFD` | Get descriptor flags. |
| `F_SETFD` | Set descriptor flags. |
| `FD_CLOEXEC` | Close-on-exec descriptor flag. |
| `F_GETFL` | Get status flags (for example `O_NONBLOCK`). |
| `F_SETFL` | Set status flags. |
| `F_NOTIFY` | Request directory-change notifications (legacy dnotify interface). |
| `F_SETPIPE_SZ` | Set the capacity of a pipe. |
| `F_GETPIPE_SZ` | Get the capacity of a pipe. |

## Address families and socket types

For [`socket`](api.md#socket), [`socketpair`](api.md#socketpair),
[`bind`](api.md#bind), and [`connect`](api.md#connect). The `SOCK_NONBLOCK`
and `SOCK_CLOEXEC` values are type flags that can be OR-ed with the socket
type.

| Constant | Meaning |
| --- | --- |
| `AF_INET` | IPv4 Internet protocols. |
| `AF_INET6` | IPv6 Internet protocols. |
| `AF_NETLINK` | Kernel-userspace netlink sockets. |
| `AF_UNIX` | Local Unix-domain sockets. |
| `SOCK_STREAM` | Connection-oriented byte stream (for example TCP). |
| `SOCK_DGRAM` | Connectionless datagrams (for example UDP). |
| `SOCK_SEQPACKET` | Connection-oriented, message-oriented sequenced packets. |
| `SOCK_RAW` | Raw protocol access. |
| `SOCK_PACKET` | Obsolete packet socket interface. |
| `SOCK_NONBLOCK` | Set `O_NONBLOCK` on the new socket. |
| `SOCK_CLOEXEC` | Set `FD_CLOEXEC` on the new socket. |

## Protocols and socket levels

Protocol arguments for [`socket`](api.md#socket), and levels for
[`getsockopt`](api.md#getsockopt) and [`setsockopt`](api.md#setsockopt).

| Constant | Meaning |
| --- | --- |
| `IPPROTO_IP` | Dummy protocol for IPv4. |
| `IPPROTO_ICMP` | Internet Control Message Protocol. |
| `IPPROTO_UDP` | User Datagram Protocol. |
| `IPPROTO_UDPLITE` | UDP-Lite protocol. |
| `IPPROTO_TCP` | Transmission Control Protocol. |
| `IPPROTO_IGMP` | Internet Group Management Protocol. |
| `SOL_SOCKET` | Socket-level options. |
| `SOL_TCP` | TCP-level options. |

## Socket options

Option names for [`getsockopt`](api.md#getsockopt) and [`setsockopt`](api.md#setsockopt).

| Constant | Meaning |
| --- | --- |
| `SO_BROADCAST` | Permit sending broadcast datagrams. |
| `SO_DONTROUTE` | Bypass normal routing for outgoing packets. |
| `SO_ERROR` | Retrieve and clear a pending socket error. |
| `SO_KEEPALIVE` | Enable TCP keep-alive probes. |
| `SO_RCVBUF` | Set or get the receive buffer size. |
| `SO_REUSEADDR` | Allow reuse of local addresses. |
| `SO_REUSEPORT` | Allow multiple sockets to bind the same port (where supported). |
| `SO_SNDBUF` | Set or get the send buffer size. |
| `SO_TIMESTAMP` | Request receive timestamps. |
| `TCP_NODELAY` | Disable the Nagle algorithm. |
| `TCP_CORK` | Cork outgoing TCP segments. |
| `TCP_KEEPIDLE` | Idle time before the first keep-alive probe. |
| `TCP_KEEPINTVL` | Interval between keep-alive probes. |
| `TCP_KEEPCNT` | Number of keep-alive probes before giving up. |
| `TCP_SYNCNT` | Number of SYN retransmissions for a connection. |

## Netlink protocols

Protocol identifiers for AF_NETLINK sockets.

| Constant | Meaning |
| --- | --- |
| `NETLINK_ROUTE` | Routing and link-state notifications. |
| `NETLINK_SELINUX` | SELinux notifications. |
| `NETLINK_AUDIT` | Audit subsystem messages. |
| `NETLINK_CONNECTOR` | Kernel connector messages. |
| `NETLINK_NETFILTER` | Netfilter subsystem messages. |
| `NETLINK_SOCK_DIAG` | Socket diagnostics. |
| `NETLINK_KOBJECT_UEVENT` | Kernel object event notifications (udev-style uevents). |
| `NETLINK_GENERIC` | Generic netlink family. |

## Message flags

Flags for [`sendto`](api.md#sendto) and [`recvfrom`](api.md#recvfrom).

| Constant | Meaning |
| --- | --- |
| `MSG_CONFIRM` | Request a confirmation from the link layer. |
| `MSG_DONTROUTE` | Do not use a gateway to send this message. |
| `MSG_DONTWAIT` | Perform a non-blocking operation. |
| `MSG_EOR` | The message ends a record. |
| `MSG_MORE` | More data follows in a later call. |
| `MSG_NOSIGNAL` | Do not generate `SIGPIPE` on write errors. |
| `MSG_OOB` | Send or receive out-of-band data. |
| `MSG_PEEK` | Peek at incoming data without consuming it. |
| `MSG_TRUNC` | Return the real length of a truncated datagram. |
| `MSG_WAITALL` | Wait for the full requested amount of data. |

## Poll flags

Event and result flags for [`poll`](api.md#poll).

| Constant | Meaning |
| --- | --- |
| `POLLIN` | Data is available to read. |
| `POLLPRI` | Urgent data is available. |
| `POLLOUT` | Writing is possible without blocking. |
| `POLLERR` | Error condition. |
| `POLLHUP` | Hang-up; the peer closed the channel. |
| `POLLNVAL` | The descriptor was not open. |

## Signals

Signal numbers for [`kill`](api.md#kill), [`killpg`](api.md#killpg), [`killid`](api.md#killid), and [`signal`](api.md#signal).

| Constant | Meaning |
| --- | --- |
| `SIGHUP` | Hang-up (terminal or controlling process disconnected). |
| `SIGINT` | Interrupt from the keyboard. |
| `SIGQUIT` | Quit from the keyboard and produce a core dump. |
| `SIGILL` | Illegal instruction. |
| `SIGTRAP` | Trace or breakpoint trap. |
| `SIGABRT` | Abort requested by the process. |
| `SIGBUS` | Bus error. |
| `SIGFPE` | Floating-point exception. |
| `SIGKILL` | Kill; cannot be caught or ignored. |
| `SIGUSR1` | User-defined signal 1. |
| `SIGSEGV` | Segmentation violation. |
| `SIGUSR2` | User-defined signal 2. |
| `SIGPIPE` | Broken pipe or socket. |
| `SIGALRM` | Timer expired. |
| `SIGTERM` | Termination request. |
| `SIGSTKFLT` | Stack fault. |
| `SIGCHLD` | Child stopped or exited. |
| `SIGCONT` | Continue a stopped process. |
| `SIGSTOP` | Stop; cannot be caught or ignored. |
| `SIGTSTP` | Stop from the terminal. |
| `SIGTTIN` | Background read from the terminal. |
| `SIGTTOU` | Background write to the terminal. |
| `SIGURG` | Urgent condition on a socket. |
| `SIGXCPU` | CPU time limit exceeded. |
| `SIGXFSZ` | File size limit exceeded. |
| `SIGVTALRM` | Virtual CPU timer expired. |
| `SIGPROF` | Profiling timer expired. |
| `SIGWINCH` | Terminal window size changed. |
| `SIGIO` | Asynchronous I/O is possible. |
| `SIGPWR` | Power failure. |
| `SIGSYS` | Bad system call. |
| `SIGRTMIN` | First real-time signal (the upper range is platform-dependent). |

## inotify masks

Event masks for [`inotify`](api.md#inotify). See `inotify(7)` for the full semantics.

| Constant | Meaning |
| --- | --- |
| `IN_ACCESS` | File was accessed. |
| `IN_ATTRIB` | Metadata changed (permissions, timestamps, link count, and so on). |
| `IN_CLOSE` | File was closed (either event). |
| `IN_CLOSE_NOWRITE` | File was closed without writing. |
| `IN_CLOSE_WRITE` | File was closed after writing. |
| `IN_CREATE` | File or directory was created in a watched directory. |
| `IN_DELETE` | File or directory was deleted in a watched directory. |
| `IN_DELETE_SELF` | Watched file or directory itself was deleted. |
| `IN_DONT_FOLLOW` | Do not follow a symbolic link when adding a watch. |
| `IN_EXCL_UNLINK` | Exclude events for unlinked children. |
| `IN_IGNORED` | Watch was removed by the kernel. |
| `IN_ISDIR` | Event refers to a directory. |
| `IN_MASK_ADD` | Add bits to an existing watch mask. |
| `IN_MASK_CREATE` | Add a watch only if none exists. |
| `IN_MODIFY` | File was modified. |
| `IN_MOVE` | File was moved (either event). |
| `IN_MOVED_FROM` | File was moved away (with cookie). |
| `IN_MOVED_TO` | File was moved in (with cookie). |
| `IN_MOVE_SELF` | Watched object itself was moved. |
| `IN_ONESHOT` | Remove the watch after one event. |
| `IN_ONLYDIR` | Watch only if the path is a directory. |
| `IN_OPEN` | File was opened. |
| `IN_Q_OVERFLOW` | Event queue overflowed. |
| `IN_UNMOUNT` | Filesystem containing the watched object was unmounted. |

## Glob flags

Flags for [`glob`](api.md#glob).

| Constant | Meaning |
| --- | --- |
| `GLOB_ERR` | Return an error on a read error or unreadable directory. |
| `GLOB_MARK` | Append a slash to each matching directory. |
| `GLOB_NOSORT` | Do not sort the results. |
| `GLOB_DOOFFS` | Use the leading-offset field of `glob_t` (the wrapper does not expose that field). |
| `GLOB_NOCHECK` | Return the pattern itself when there is no match. |
| `GLOB_APPEND` | Append matches to previous results (the wrapper returns a new table). |
| `GLOB_NOESCAPE` | Treat backslashes as ordinary characters. |

## Mount and unmount flags

Flags for [`mount`](api.md#mount) and [`umount`](api.md#umount).

| Constant | Meaning |
| --- | --- |
| `MNT_FORCE` | Force unmount even if the filesystem is busy (where supported). |
| `MNT_DETACH` | Lazy unmount; detach the filesystem now and clean up when no longer busy. |
| `MNT_EXPIRE` | Mark the mount for expiration (where supported). |
| `UMOUNT_NOFOLLOW` | Do not follow a symbolic link when resolving the unmount target. |
| `MS_DIRSYNC` | Synchronize directory updates. |
| `MS_LAZYTIME` | Only update timestamps lazily. |
| `MS_MANDLOCK` | Allow mandatory locking. |
| `MS_NOATIME` | Do not update access times on the mounted filesystem. |
| `MS_NODEV` | Disallow access to device special files. |
| `MS_NODIRATIME` | Do not update directory access times. |
| `MS_NOEXEC` | Disallow execution of programs. |
| `MS_NOSUID` | Ignore set-user-ID and set-group-ID bits. |
| `MS_NOSYMFOLLOW` | Do not follow symbolic links (where supported). |
| `MS_RDONLY` | Mount read-only. |
| `MS_REC` | Apply recursively for bind or propagation mounts. |
| `MS_RELATIME` | Update access time only when it is older than the modification time. |
| `MS_REMOUNT` | Remount an existing mount. |
| `MS_SILENT` | Suppress kernel diagnostics for this mount. |
| `MS_STRICTATIME` | Always update access times. |
| `MS_SYNCHRONOUS` | Perform synchronous writes. |
| `MS_SHARED` | Make the mount shared for propagation. |
| `MS_PRIVATE` | Make the mount private for propagation. |
| `MS_SLAVE` | Make the mount a slave for propagation. |
| `MS_UNBINDABLE` | Make the mount unbindable. |
| `MS_MOVE` | Move a subtree to a new location. |

## Resource limits

Selectors for [`getrlimit`](api.md#getrlimit) and [`setrlimit`](api.md#setrlimit).

| Constant | Meaning |
| --- | --- |
| `RLIMIT_CPU` | Maximum CPU time in seconds. |
| `RLIMIT_FSIZE` | Maximum size of files the process may create. |
| `RLIMIT_DATA` | Maximum size of the data segment. |
| `RLIMIT_STACK` | Maximum stack size. |
| `RLIMIT_CORE` | Maximum size of a core dump. |
| `RLIMIT_RSS` | Maximum resident set size (advisory on Linux). |
| `RLIMIT_NPROC` | Maximum number of processes for the real user ID. |
| `RLIMIT_NOFILE` | Maximum number of open files per process. |
| `RLIMIT_MEMLOCK` | Maximum memory that may be locked into RAM. |
| `RLIMIT_AS` | Maximum address space size. |
| `RLIMIT_LOCKS` | Maximum number of file locks. |
| `RLIMIT_SIGPENDING` | Maximum number of queued signals. |
| `RLIMIT_MSGQUEUE` | Maximum bytes in POSIX message queues. |
| `RLIMIT_NICE` | Maximum nice priority that can be raised. |
| `RLIMIT_RTPRIO` | Maximum real-time priority. |
| `RLIMIT_RTTIME` | Maximum contiguous real-time CPU time. |

## Error numbers

The module exports a broad set of Linux `errno` names. The table below
uses the messages returned by the C library on the build system. Some names
are aliases on Linux (`EWOULDBLOCK` is normally the same value as `EAGAIN`,
and `EDEADLOCK` is normally the same as `EDEADLK`). The set of available
error names can grow with kernel and C-library versions.

| Constant | Meaning (system message) |
| --- | --- |

| `E2BIG` | Argument list too long |
| `EACCES` | Permission denied |
| `EADDRINUSE` | Address already in use |
| `EADDRNOTAVAIL` | Cannot assign requested address |
| `EADV` | Advertise error |
| `EAFNOSUPPORT` | Address family not supported by protocol |
| `EAGAIN` | Resource temporarily unavailable |
| `EALREADY` | Operation already in progress |
| `EBADE` | Invalid exchange |
| `EBADF` | Bad file descriptor |
| `EBADFD` | File descriptor in bad state |
| `EBADMSG` | Bad message |
| `EBADR` | Invalid request descriptor |
| `EBADRQC` | Invalid request code |
| `EBADSLT` | Invalid slot |
| `EBFONT` | Bad font file format |
| `EBUSY` | Device or resource busy |
| `ECANCELED` | Operation canceled |
| `ECHILD` | No child processes |
| `ECHRNG` | Channel number out of range |
| `ECOMM` | Communication error on send |
| `ECONNABORTED` | Software caused connection abort |
| `ECONNREFUSED` | Connection refused |
| `ECONNRESET` | Connection reset by peer |
| `EDEADLK` | Resource deadlock avoided |
| `EDEADLOCK` | Resource deadlock avoided |
| `EDESTADDRREQ` | Destination address required |
| `EDOM` | Numerical argument out of domain |
| `EDOTDOT` | RFS specific error |
| `EDQUOT` | Disk quota exceeded |
| `EEXIST` | File exists |
| `EFAULT` | Bad address |
| `EFBIG` | File too large |
| `EHOSTDOWN` | Host is down |
| `EHOSTUNREACH` | No route to host |
| `EIDRM` | Identifier removed |
| `EILSEQ` | Invalid or incomplete multibyte or wide character |
| `EINPROGRESS` | Operation now in progress |
| `EINTR` | Interrupted system call |
| `EINVAL` | Invalid argument |
| `EIO` | Input/output error |
| `EISCONN` | Transport endpoint is already connected |
| `EISDIR` | Is a directory |
| `EISNAM` | Is a named type file |
| `EKEYEXPIRED` | Key has expired |
| `EKEYREJECTED` | Key was rejected by service |
| `EKEYREVOKED` | Key has been revoked |
| `EL2HLT` | Level 2 halted |
| `EL2NSYNC` | Level 2 not synchronized |
| `EL3HLT` | Level 3 halted |
| `EL3RST` | Level 3 reset |
| `ELIBACC` | Can not access a needed shared library |
| `ELIBBAD` | Accessing a corrupted shared library |
| `ELIBEXEC` | Cannot exec a shared library directly |
| `ELIBMAX` | Attempting to link in too many shared libraries |
| `ELIBSCN` | .lib section in a.out corrupted |
| `ELNRNG` | Link number out of range |
| `ELOOP` | Too many levels of symbolic links |
| `EMEDIUMTYPE` | Wrong medium type |
| `EMFILE` | Too many open files |
| `EMLINK` | Too many links |
| `EMSGSIZE` | Message too long |
| `EMULTIHOP` | Multihop attempted |
| `ENAMETOOLONG` | File name too long |
| `ENAVAIL` | No XENIX semaphores available |
| `ENETDOWN` | Network is down |
| `ENETRESET` | Network dropped connection on reset |
| `ENETUNREACH` | Network is unreachable |
| `ENFILE` | Too many open files in system |
| `ENOANO` | No anode |
| `ENOBUFS` | No buffer space available |
| `ENOCSI` | No CSI structure available |
| `ENODATA` | No data available |
| `ENODEV` | No such device |
| `ENOENT` | No such file or directory |
| `ENOEXEC` | Exec format error |
| `ENOKEY` | Required key not available |
| `ENOLCK` | No locks available |
| `ENOLINK` | Link has been severed |
| `ENOMEDIUM` | No medium found |
| `ENOMEM` | Cannot allocate memory |
| `ENOMSG` | No message of desired type |
| `ENONET` | Machine is not on the network |
| `ENOPKG` | Package not installed |
| `ENOPROTOOPT` | Protocol not available |
| `ENOSPC` | No space left on device |
| `ENOSR` | Out of streams resources |
| `ENOSTR` | Device not a stream |
| `ENOSYS` | Function not implemented |
| `ENOTBLK` | Block device required |
| `ENOTCONN` | Transport endpoint is not connected |
| `ENOTDIR` | Not a directory |
| `ENOTEMPTY` | Directory not empty |
| `ENOTNAM` | Not a XENIX named type file |
| `ENOTRECOVERABLE` | State not recoverable |
| `ENOTSOCK` | Socket operation on non-socket |
| `ENOTSUP` | Operation not supported |
| `ENOTTY` | Inappropriate ioctl for device |
| `ENOTUNIQ` | Name not unique on network |
| `ENXIO` | No such device or address |
| `EOPNOTSUPP` | Operation not supported |
| `EOVERFLOW` | Value too large for defined data type |
| `EOWNERDEAD` | Owner died |
| `EPERM` | Operation not permitted |
| `EPFNOSUPPORT` | Protocol family not supported |
| `EPIPE` | Broken pipe |
| `EPROTO` | Protocol error |
| `EPROTONOSUPPORT` | Protocol not supported |
| `EPROTOTYPE` | Protocol wrong type for socket |
| `ERANGE` | Numerical result out of range |
| `EREMCHG` | Remote address changed |
| `EREMOTE` | Object is remote |
| `EREMOTEIO` | Remote I/O error |
| `ERESTART` | Interrupted system call should be restarted |
| `ERFKILL` | Operation not possible due to RF-kill |
| `EROFS` | Read-only file system |
| `ESHUTDOWN` | Cannot send after transport endpoint shutdown |
| `ESOCKTNOSUPPORT` | Socket type not supported |
| `ESPIPE` | Illegal seek |
| `ESRCH` | No such process |
| `ESRMNT` | Srmount error |
| `ESTALE` | Stale file handle |
| `ESTRPIPE` | Streams pipe error |
| `ETIME` | Timer expired |
| `ETIMEDOUT` | Connection timed out |
| `ETOOMANYREFS` | Too many references: cannot splice |
| `ETXTBSY` | Text file busy |
| `EUCLEAN` | Structure needs cleaning |
| `EUNATCH` | Protocol driver not attached |
| `EUSERS` | Too many users |
| `EWOULDBLOCK` | Resource temporarily unavailable |
| `EXDEV` | Invalid cross-device link |
| `EXFULL` | Exchange full |

## Related documentation

- [API reference](api.md)
- [Constants used by `call`](../README.md#the-call-method)
- [`sysutil.cgroup` reference](cgroup.md)
