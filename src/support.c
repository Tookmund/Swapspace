/*
This file is part of Swapspace.

Copyright (C) 2005,2006, Software Industry Industry Promotion Agency (SIPA)
Copyright (C) 2010, Jeroen T. Vermeulen
Written by Jeroen T. Vermeulen.

Swapspace is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

Swapspace is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with swapspace; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA
*/
#include "env.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "log.h"
#include "main.h"
#include "support.h"

#ifndef HAVE_SWAPON
/// Replacement function for system function.
int swapon(const char path[], int flags)
{
  (void)flags;
  return runcommand("/sbin/swapon", path) == 0 ? 0 : -1;
}
#endif

#ifndef HAVE_SWAPOFF
/// Replacement function for system function.
int swapoff(const char path[])
{
  return runcommand("/sbin/swapoff", path) == 0 ? 0 : -1;
}
#endif


int runcommand(const char cmd[], const char arg[])
{
  if (verbose)
  {
    logm(LOG_DEBUG, "Running: (%s %s)", cmd, arg);
  }

  const pid_t pid = fork();
  if (pid < 0)
  {
    return -1;
  }
  if (pid == 0)
  {
    char *const argv[] = { (char *)cmd, (char *)arg, NULL };
    if (strchr(cmd, '/'))
      execv(cmd, argv);
    else
      execvp(cmd, argv);
    _exit(127);
  }

  int status = 0;
  while (waitpid(pid, &status, 0) < 0)
  {
    if (errno == EINTR) continue;
    return -1;
  }

  if (WIFEXITED(status))
    return WEXITSTATUS(status);

  errno = ECHILD;
  return -1;
}
