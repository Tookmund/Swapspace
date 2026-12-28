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

#include <check.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>
#include <stdlib.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>

#include "../src/main.h"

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

/* Mock I/O for /proc/meminfo */
static FILE *mock_fp = NULL;
static const char *mock_data = NULL;
static int mock_data_len = 0;
static int mock_data_pos = 0;
static int mock_ferror_result = 0;

FILE *fopen(const char *path, const char *mode)
{
  (void)mode;
  if (path && strcmp(path, "/proc/meminfo") == 0) {
    mock_data_pos = 0;
    return (FILE *)&mock_fp;
  }
  if (path && strcmp(path, "/proc/vmstat") == 0) {
    mock_data_pos = 0;
    return (FILE *)&mock_fp;
  }
  return NULL;
}

int fclose(FILE *fp) { (void)fp; return 0; }
int ferror(FILE *fp) { (void)fp; return mock_ferror_result; }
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

/* Pre-include: expose static symbols */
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

/* Include memory.c directly */
#include "../src/memory.c"

/* Reset memory module globals */
static void memory_reset(void)
{
  lower_freelimit = 20;
  upper_freelimit = 60;
  freetarget = 30;
  buffer_elasticity = 30;
  cache_elasticity = 80;
}

void swap_state_reset(void) {}

static void setup(void)
{
  memory_reset();
  mock_data = NULL;
  mock_data_len = 0;
  mock_data_pos = 0;
  mock_ferror_result = 0;
}

static void teardown(void)
{
}

START_TEST(test_imbibe_meminfo_entry_maps_fields)
{
  struct memstate st = {0};
  struct meminfo_item inf;

  inf.entry[0] = '\0';
  inf.value = 1000;
  strcpy(inf.entry, "MemTotal");
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.MemTotal, 1000);

  strcpy(inf.entry, "MemFree");
  inf.value = 500;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.MemFree, 500);

  strcpy(inf.entry, "MemAvailable");
  inf.value = 2000;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.MemAvailable, 2000);
  ck_assert(st.has_mem_available);

  strcpy(inf.entry, "Buffers");
  inf.value = 300;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.Buffers, 300);

  strcpy(inf.entry, "Cached");
  inf.value = 400;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.Cached, 400);

  strcpy(inf.entry, "SwapTotal");
  inf.value = 5000;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.SwapTotal, 5000);

  strcpy(inf.entry, "SwapFree");
  inf.value = 2500;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.SwapFree, 2500);

  strcpy(inf.entry, "Shmem");
  inf.value = 100;
  imbibe_meminfo_entry(&inf, &st);
  ck_assert_int_eq(st.Shmem, 100);
}
END_TEST

START_TEST(test_buffers_free_returns_elasticity)
{
  struct memstate st = {0};
  st.Buffers = 10000;
  buffer_elasticity = 30;
  ck_assert_int_eq(buffers_free(&st), 3000);
}
END_TEST

START_TEST(test_cache_free_ignores_negative_cache)
{
  struct memstate st = {0};
  st.Cached = 1000;
  st.Dirty = 800;
  st.Writeback = 300;
  st.Shmem = 500;
  cache_elasticity = 80;
  ck_assert_int_eq(cache_free(&st), 0);
}
END_TEST

START_TEST(test_space_free_with_kernel_mem_available)
{
  struct memstate st = {0};
  st.MemFree = 1000;
  st.MemAvailable = 5000;
  st.SwapFree = 2000;
  st.has_mem_available = true;
  cache_elasticity = 80;
  ck_assert_int_eq(space_free(&st), 1000 + (4000 * 80 / 100) + 2000);
}
END_TEST

START_TEST(test_space_total_sums_mem_and_swap)
{
  struct memstate st = {0};
  st.MemTotal = 8000;
  st.SwapTotal = 4000;
  ck_assert_int_eq(space_total(&st), 12000);
}
END_TEST

START_TEST(test_pct_free_within_range)
{
  struct memstate st = {0};
  st.MemTotal = 10000;
  st.MemFree = 1000;
  st.SwapTotal = 0;
  st.SwapFree = 0;
  ck_assert_int_eq(pct_free(&st), 10);
}
END_TEST

START_TEST(test_ideal_swapsize_below_freetarget)
{
  ck_assert_int_eq(ideal_swapsize(10000, 1000), 2800);
}
END_TEST

START_TEST(test_memory_check_config_valid)
{
  lower_freelimit = 10;
  upper_freelimit = 80;
  freetarget = 30;
  ck_assert(memory_check_config());
}
END_TEST

START_TEST(test_memory_check_config_inverted_limits)
{
  lower_freelimit = 80;
  upper_freelimit = 10;
  freetarget = 30;
  ck_assert(!memory_check_config());
}
END_TEST

START_TEST(test_memory_check_config_freetarget_out_of_range)
{
  lower_freelimit = 10;
  upper_freelimit = 80;
  freetarget = 5;
  ck_assert(!memory_check_config());

  freetarget = 90;
  ck_assert(!memory_check_config());
}
END_TEST

START_TEST(test_set_freetarget_updates_value)
{
  ck_assert_int_eq(freetarget, 30);
  set_freetarget(50);
  ck_assert_int_eq(freetarget, 50);
}
END_TEST

START_TEST(test_set_lower_freelimit_updates_value)
{
  ck_assert_int_eq(lower_freelimit, 20);
  set_lower_freelimit(10);
  ck_assert_int_eq(lower_freelimit, 10);
}
END_TEST

START_TEST(test_set_upper_freelimit_updates_value)
{
  ck_assert_int_eq(upper_freelimit, 60);
  set_upper_freelimit(80);
  ck_assert_int_eq(upper_freelimit, 80);
}
END_TEST

START_TEST(test_set_buffer_elasticity_updates_value)
{
  ck_assert_int_eq(buffer_elasticity, 30);
  set_buffer_elasticity(50);
  ck_assert_int_eq(buffer_elasticity, 50);
}
END_TEST

START_TEST(test_set_cache_elasticity_updates_value)
{
  ck_assert_int_eq(cache_elasticity, 80);
  set_cache_elasticity(60);
  ck_assert_int_eq(cache_elasticity, 60);
}
END_TEST

Suite *memory_suite(void)
{
  Suite *s = suite_create("Memory");
  TCase *tc = tcase_create("Core");
  tcase_add_checked_fixture(tc, setup, teardown);
  tcase_add_test(tc, test_imbibe_meminfo_entry_maps_fields);
  tcase_add_test(tc, test_buffers_free_returns_elasticity);
  tcase_add_test(tc, test_cache_free_ignores_negative_cache);
  tcase_add_test(tc, test_space_free_with_kernel_mem_available);
  tcase_add_test(tc, test_space_total_sums_mem_and_swap);
  tcase_add_test(tc, test_pct_free_within_range);
  tcase_add_test(tc, test_ideal_swapsize_below_freetarget);
  tcase_add_test(tc, test_memory_check_config_valid);
  tcase_add_test(tc, test_memory_check_config_inverted_limits);
  tcase_add_test(tc, test_memory_check_config_freetarget_out_of_range);
  tcase_add_test(tc, test_set_freetarget_updates_value);
  tcase_add_test(tc, test_set_lower_freelimit_updates_value);
  tcase_add_test(tc, test_set_upper_freelimit_updates_value);
  tcase_add_test(tc, test_set_buffer_elasticity_updates_value);
  tcase_add_test(tc, test_set_cache_elasticity_updates_value);
  suite_add_tcase(s, tc);
  return s;
}

int main(void)
{
  int failures = 0;
  SRunner *runner = srunner_create(memory_suite());
  srunner_run_all(runner, CK_NORMAL);
  failures = srunner_ntests_failed(runner);
  srunner_free(runner);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
