/*
This file is part of Swapspace.

Copyright (C) 2005,2006, Software Industry Industry Promotion Agency (SIPA)
Copyright (C) 2010, Jeroen T. Vermeulen
Copyright (C) 2019,2021, Jacob Adams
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

#include <check.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>
#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <stdlib.h>

/* Stubs for external dependencies */
bool quiet = true;
bool verbose = false;
char localbuf[16384];
time_t runclock = 0;

void log_start(const char myname[]) {}
void log_close(void) {}
void logm(int priority, const char fmt[], ...) {}
void log_perr(int priority, const char msg[], int fault_errno) {}
void log_perr_str(int priority, const char msg[], const char arg[], int err) {}
void log_discrep(int priority, const char msg[], int swapfile,
    long long expected, long long found) {}
int runcommand(const char cmd[], const char arg[]) { return 0; }
int runcommandformat(const char fmt[], const char cmd[], const char arg[]) { return 0; }
int swapon(const char path[], int flags) { return 0; }
int swapoff(const char path[]) { return 0; }
void request_diet(void) {}
void handle_requirements(void) {}
void dump_state(void) {}
void dump_memory(void) {}

/* Mock I/O for /proc/swaps */
static FILE *mock_fp = NULL;
static const char *mock_data = NULL;
static int mock_data_len = 0;
static int mock_data_pos = 0;

FILE *fopen(const char *path, const char *mode)
{
  (void)mode;
  if (path && strcmp(path, "/proc/swaps") == 0) {
    mock_data_pos = 0;
    return (FILE *)&mock_fp;
  }
  return NULL;
}

int fclose(FILE *fp) { (void)fp; return 0; }
int ferror(FILE *fp) { (void)fp; return 0; }
char *fgets(char *s, int n, FILE *fp)
{
  (void)fp;
  if (mock_data_pos >= mock_data_len) return NULL;
  int copied = 0;
  while (copied < n - 1 && mock_data_pos < mock_data_len && mock_data[mock_data_pos] != '\n') {
    s[copied++] = mock_data[mock_data_pos++];
  }
  if (mock_data_pos < mock_data_len && mock_data[mock_data_pos] == '\n') {
    mock_data_pos++;
  }
  s[copied] = '\0';
  return s;
}

/* Simple sscanf mock */
static int mock_sscanf(const char *str, const char *fmt, va_list ap)
{
  const char *fp = fmt;
  const char *sp = str;
  int matched = 0;

  while (*fp && *sp) {
    if (*fp == '%') {
      fp++;
      int width = 0;
      while (*fp >= '0' && *fp <= '9') {
        width = width * 10 + (*fp - '0');
        fp++;
      }
      int long_count = 0;
      while (*fp == 'l' || *fp == 'h' || *fp == 'L') {
        if (*fp == 'l') long_count++;
        fp++;
      }
      char spec = *fp++;
      if (spec == '\0') break;

      if (spec == 's') {
        char *dst = va_arg(ap, char *);
        int w = (width > 0 && width < 65536) ? width : 65535;
        int i = 0;
        while (*sp == ' ' || *sp == '\t') sp++;
        while (*sp && *sp != ' ' && *sp != '\t' && *sp != '\n' && i < w - 1) {
          dst[i++] = *sp++;
        }
        dst[i] = '\0';
        matched++;
      } else if (spec == 'c') {
        char *dst = va_arg(ap, char *);
        if (*sp) {
          *dst = *sp++;
          matched++;
        }
      } else if (spec == 'd' || spec == 'i' || spec == 'u' ||
                 spec == 'x' || spec == 'X' || spec == 'o') {
        long long *dst = va_arg(ap, long long *);
        while (*sp == ' ' || *sp == '\t') sp++;
        char *end;
        *dst = strtoll(sp, &end, 10);
        if (end != sp) {
          sp = end;
          matched++;
        }
      } else if (spec == '%') {
        if (*sp == '%') { sp++; matched++; }
      }
    } else if (*fp == *sp) {
      fp++;
      sp++;
    } else if (*fp == ' ' || *fp == '\t') {
      fp++;
      while (*sp == ' ' || *sp == '\t') sp++;
    } else {
      break;
    }
  }
  return matched;
}

int sscanf(const char *str, const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  int ret = mock_sscanf(str, fmt, ap);
  va_end(ap);
  return ret;
}

int vsscanf(const char *str, const char *fmt, va_list ap)
{
  return mock_sscanf(str, fmt, ap);
}

int unlink(const char *path) { (void)path; return 0; }
int open(const char *path, int flags, ...) { (void)path; (void)flags; return -1; }
int close(int fd) { (void)fd; return 0; }
ssize_t write(int fd, const void *buf, size_t count) { (void)fd; (void)buf; return (ssize_t)count; }
int posix_fallocate(int fd, off_t offset, off_t len) { (void)fd; (void)offset; (void)len; return 0; }
int chdir(const char *path) { (void)path; return 0; }
char *getcwd(char *buf, size_t size) { if (size > 0) buf[0] = '\0'; return buf; }
int getpagesize(void) { return 4096; }

/* Pre-include: allow swaps.c static to be exposed */
#define static
#define likely(x) (x)
#define unlikely(x) (x)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CHECK_CONFIG_ERR(expr) ((void)0)
#define VARPREFIX "/var"
#define MAXSWAPS_SHIFT 5
#define MAX_SWAPFILES (1 << MAXSWAPS_SHIFT)
#define PROC_SWAPS_CACHE_TTL 1
#define MEMSIZE_ERROR LLONG_MIN
#define KILO (1024LL)
#define MEGA (KILO*KILO)
#define GIGA (KILO*MEGA)
#define TERA (KILO*GIGA)
#define SEEK(fd,pos,whence) lseek(fd,pos,whence)
#define PATH_MAX 4096
#define PMS "4096"
#define O_LARGEFILE 0
#define O_NOFOLLOW 0
#define O_WRONLY 1
#define O_CREAT 0100
#define O_EXCL 0200
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IFDIR 040000
#define FS_IOC_GETFLAGS 0x80086601
#define FS_IOC_SETFLAGS 0x40086602
#define FS_COMPR_FL 0x00000004
#define FS_NOCOW_FL 0x00800000
#define LOG_ERR 3
#define LOG_WARNING 4
#define LOG_NOTICE 5
#define LOG_DEBUG 7
#define LOG_CRIT 2
#define LOG_INFO 6
#define LOG_DAEMON 24
#define EINTR 4
#define ENOENT 2
#define ENOTDIR 20
#define ELOOP 40
#define EACCES 13
#define EFBIG 27
#define ENOSPC 28
#define EIO 5
#define EINVAL 22
#define EBUSY 16
#define E2BIG 7
#define ENOTSUP 95
#define SEEK_SET 0
#define SEEK_END 2

/* Forward declarations */
void swap_state_reset(void);

/* Include swaps.c directly */
#include "../src/swaps.c"

/* swap_state_reset implementation */
void swap_state_reset(void)
{
  int i;
  for (i = 0; i <= MAX_SWAPFILES; ++i) {
    swapfiles[i].size = 0;
    swapfiles[i].used = 0;
    swapfiles[i].created = 0;
    swapfiles[i].observed_in_wild = false;
  }
  sequence_number = 0;
  proc_swaps_read_ok = false;
  proc_swaps_last_read = (time_t)-1;
  pfalloc_ok = true;
  swappath[0] = '\0';
  swappath_len = 0;
  min_swapsize = 4 * MEGA;
  max_swapsize = 2 * TERA;
}

static void setup(void)
{
  swap_state_reset();
  mock_data = NULL;
  mock_data_len = 0;
  mock_data_pos = 0;
}

static void teardown(void)
{
}

START_TEST(test_valid_swapfile_valid)
{
  int seqno = -1;
  ck_assert(valid_swapfile("0", &seqno));
  ck_assert_int_eq(seqno, 0);
  ck_assert(valid_swapfile("15", &seqno));
  ck_assert_int_eq(seqno, 15);
  ck_assert(valid_swapfile("31", &seqno));
  ck_assert_int_eq(seqno, 31);
}
END_TEST

START_TEST(test_valid_swapfile_invalid)
{
  int seqno = -1;
  ck_assert(!valid_swapfile("", &seqno));
  ck_assert(!valid_swapfile("abc", &seqno));
  ck_assert(!valid_swapfile("-1", &seqno));
  ck_assert(!valid_swapfile("32", &seqno));
  ck_assert(!valid_swapfile("5a", &seqno));
}
END_TEST

START_TEST(test_inc_swapno)
{
  ck_assert_int_eq(inc_swapno(0), 1);
  ck_assert_int_eq(inc_swapno(30), 31);
  ck_assert_int_eq(inc_swapno(31), 0);
}
END_TEST

START_TEST(test_find_free_empty)
{
  ck_assert_int_eq(find_free(0), 1);
  ck_assert_int_eq(find_free(15), 16);
  ck_assert_int_eq(find_free(30), 31);
}
END_TEST

START_TEST(test_parse_swapfile_line_ours)
{
  snprintf(swappath, sizeof(swappath), "/var/lib/swapspace");
  swappath_len = strlen(swappath);
  char path[256];
  snprintf(path, sizeof(path), "%s/%d", swappath, 5);
  char line[512];
  snprintf(line, sizeof(line), "%s file 1048576 0 -1", path);
  struct swapfile_info result;
  result.name[0] = 'x';
  bool r = parse_swapfile_line(line, &result);
  ck_assert(r);
  ck_assert_str_eq(result.name, path);
  ck_assert_int_eq(result.size, 1048576LL * 1024);
  ck_assert_int_eq(result.used, 0);
}
END_TEST

START_TEST(test_parse_swapfile_line_not_ours)
{
  snprintf(swappath, sizeof(swappath), "/var/lib/swapspace");
  swappath_len = strlen(swappath);
  char line[] = "/some/other/path file 1048576 0 -1";
  struct swapfile_info result;
  result.name[0] = 'x';
  bool r = parse_swapfile_line(line, &result);
  ck_assert(r);
  ck_assert(result.name[0] == '\0');
}
END_TEST

START_TEST(test_read_proc_swaps_parses_and_observes)
{
  runclock = 1;
  snprintf(swappath, sizeof(swappath), "/var/lib/swapspace");
  swappath_len = strlen(swappath);
  char path[256];
  snprintf(path, sizeof(path), "%s/%d", swappath, 3);
  char proc_data[512];
  snprintf(proc_data, sizeof(proc_data),
      "Filename Type Size Used Priority\n"
      "%s file 2097152 524288 -1\n",
      path);
  mock_data = proc_data;
  mock_data_len = strlen(proc_data);
  bool r = read_proc_swaps();
  ck_assert(r);
  ck_assert(proc_swaps_parsed());
  ck_assert(swapfiles[3].size == 2097152LL * 1024);
  ck_assert(swapfiles[3].used == 524288LL * 1024);
  ck_assert(swapfiles[3].observed_in_wild);
}
END_TEST

START_TEST(test_read_proc_swaps_cache)
{
  runclock = 1;
  snprintf(swappath, sizeof(swappath), "/var/lib/swapspace");
  swappath_len = strlen(swappath);
  char proc_data[512];
  snprintf(proc_data, sizeof(proc_data),
      "Filename Type Size Used Priority\n"
      "%s/3 file 2097152 0 -1\n",
      swappath);
  mock_data = proc_data;
  mock_data_len = strlen(proc_data);
  bool r1 = read_proc_swaps();
  ck_assert(r1);
  ck_assert_int_eq(swapfiles[3].size, 2097152LL * 1024);

  /* Change backing data without advancing runclock: should hit cache */
  char empty_data[] = "Filename Type Size Used Priority\n";
  mock_data = empty_data;
  mock_data_len = strlen(empty_data);
  bool r2 = read_proc_swaps();
  ck_assert(r2);
  ck_assert_int_eq(swapfiles[3].size, 2097152LL * 1024);

  /* Advance runclock past TTL: should re-read and clear unseen slot */
  runclock += PROC_SWAPS_CACHE_TTL + 1;
  bool r3 = read_proc_swaps();
  ck_assert(r3);
  ck_assert_int_eq(swapfiles[3].size, 0);
}
END_TEST

START_TEST(test_read_proc_swaps_missing_clears_unseen)
{
  runclock = 1;
  swapfiles[7].size = 4096;
  swapfiles[7].observed_in_wild = true;
  mock_data = "Filename Type Size Used Priority\n";
  mock_data_len = strlen(mock_data);
  bool r = read_proc_swaps();
  ck_assert(r);
  ck_assert_int_eq(swapfiles[7].size, 0);
}
END_TEST

START_TEST(test_retire_swapfile_clears_slot)
{
  swapfiles[2].size = 8192;
  bool r = retire_swapfile(2);
  ck_assert(r);
  ck_assert_int_eq(swapfiles[2].size, 0);
}
END_TEST

START_TEST(test_retire_all_clears_all)
{
  swapfiles[1].size = 4096;
  swapfiles[2].size = 8192;
  swapfiles[3].size = 16384;
  bool r = retire_all();
  ck_assert(r);
  ck_assert_int_eq(swapfiles[1].size, 0);
  ck_assert_int_eq(swapfiles[2].size, 0);
  ck_assert_int_eq(swapfiles[3].size, 0);
}
END_TEST

START_TEST(test_find_retirable_returns_none)
{
  int r = find_retirable(4096);
  ck_assert_int_eq(r, MAX_SWAPFILES);
}
END_TEST

START_TEST(test_retirable_logic)
{
  swapfiles[4].size = 2048;
  ck_assert(!retirable(4, 1024));
  ck_assert(retirable(4, 4096));
  ck_assert(!retirable(5, 4096));
}
END_TEST

Suite *swap_suite(void)
{
  Suite *s = suite_create("Swapspace");
  TCase *tc = tcase_create("Core");
  tcase_add_checked_fixture(tc, setup, teardown);
  tcase_add_test(tc, test_valid_swapfile_valid);
  tcase_add_test(tc, test_valid_swapfile_invalid);
  tcase_add_test(tc, test_inc_swapno);
  tcase_add_test(tc, test_find_free_empty);
  tcase_add_test(tc, test_parse_swapfile_line_ours);
  tcase_add_test(tc, test_parse_swapfile_line_not_ours);
  tcase_add_test(tc, test_read_proc_swaps_parses_and_observes);
  tcase_add_test(tc, test_read_proc_swaps_cache);
  tcase_add_test(tc, test_read_proc_swaps_missing_clears_unseen);
  tcase_add_test(tc, test_retire_swapfile_clears_slot);
  tcase_add_test(tc, test_retire_all_clears_all);
  tcase_add_test(tc, test_find_retirable_returns_none);
  tcase_add_test(tc, test_retirable_logic);
  suite_add_tcase(s, tc);
  return s;
}

int main(void)
{
  int failures = 0;
  SRunner *runner = srunner_create(swap_suite());
  srunner_run_all(runner, CK_NORMAL);
  failures = srunner_ntests_failed(runner);
  srunner_free(runner);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
