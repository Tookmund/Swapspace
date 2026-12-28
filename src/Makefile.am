AM_CFLAGS = --std=gnu99 -Wall -Wextra -DVARPREFIX='"$(localstatedir)"' -DETCPREFIX='"$(sysconfdir)"'

sbin_PROGRAMS = swapspace
swapspace_SOURCES = log.c main.c memory.c opts.c state.c support.c swaps.c

noinst_HEADERS = env.h log.h main.h memory.h opts.h state.h support.h swaps.h

noinst_PROGRAMS = hog
hog_SOURCES = hog.c

