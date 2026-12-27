#  Copyright 2022 Ye Holmes <yeholmes@outlook.com>
#
#  Licensed under the Apache License, Version 2.0 (the "License");
#  you may not use this file except in compliance with the License.
#  You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
#  Unless required by applicable law or agreed to in writing, software
#  distributed under the License is distributed on an "AS IS" BASIS,
#  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
#  See the License for the specific language governing permissions and
#  limitations under the License.

MAKEFLAGS += -r -R
CC        ?= gcc
STRIP     ?= strip

# Lua interpreter used by `make tests`, and installation layout.
LUA          ?= lua5.1
LUA_VERSION  ?= 5.1
PREFIX       ?= /usr/local
LUA_LIBDIR   ?= $(PREFIX)/lib/lua/$(LUA_VERSION)
LUA_SHAREDIR ?= $(PREFIX)/share/lua/$(LUA_VERSION)
DESTDIR      ?=
INSTALL      ?= install

# Optional CFLAGS supplied by the caller (e.g. LuaRocks) are preserved.
CFLAGS ?=
override CFLAGS += -Wall -Wno-unused-result -fPIC -D_GNU_SOURCE -ggdb -O2
override CFLAGS += -fno-omit-frame-pointer -fvisibility=hidden -I. \
	$(if $(LUA_INCDIR),-I$(LUA_INCDIR)) $(EXTRA_CFLAGS)
LDLIBS   := -lpthread
TARGETS   = apputil.o base64.o sysutil.so sysutil.o zsha256_util.o zsha256_test.o zsha256

.PHONY: all clean install uninstall tests test dist
all: $(TARGETS)

sysutil.so: sysutil.o apputil.o zsha256_util.o base64.o
	$(CC) -shared -o $@ $^ $(LDFLAGS) $(LDLIBS)
	$(STRIP) -s $@

zsha256: zsha256_test.o zsha256_util.o apputil.o
	$(CC) -o $@ $^ $(LDFLAGS) $(LDLIBS)

%.o: %.c apputil.h
	$(CC) -c $(CFLAGS) -o $@ $<

install: sysutil.so sysutil/cgroup.lua
	$(INSTALL) -d "$(DESTDIR)$(LUA_LIBDIR)"
	$(INSTALL) -m 755 sysutil.so "$(DESTDIR)$(LUA_LIBDIR)/sysutil.so"
	$(INSTALL) -d "$(DESTDIR)$(LUA_SHAREDIR)/sysutil"
	$(INSTALL) -m 644 sysutil/cgroup.lua \
		"$(DESTDIR)$(LUA_SHAREDIR)/sysutil/cgroup.lua"

uninstall:
	rm -f "$(DESTDIR)$(LUA_LIBDIR)/sysutil.so"
	rm -f "$(DESTDIR)$(LUA_SHAREDIR)/sysutil/cgroup.lua"

tests test: sysutil.so
	@LUA="$(LUA)" LUA_CPATH="./?.so;;" \
		LUA_PATH="./tests/?.lua;./?.lua;;" \
		$(LUA) tests/run.lua

dist:
	./scripts/make-release.sh

clean:
	rm -rf *.o $(TARGETS)
