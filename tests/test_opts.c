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
#include <unistd.h>
#include <sys/param.h>

#include "../src/main.h"
#include "../src/memory.h"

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

/* Mock I/O for config file */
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
  if (path && strncmp(path, "/etc/swapspace", 13) == 0) {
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
#define ETCPREFIX "/etc"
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
#define PACKAGE_VERSION NULL
#define PACKAGE_STRING "swapspace"

/* Forward declarations */
void swap_state_reset(void);

/* Stubs for symbols from other modules */
static memsize_t min_swapsize = 4 * MEGA;
static memsize_t max_swapsize = 2 * TERA;
static char swappath[PATH_MAX] = "/var/lib/swapspace";
static bool paranoid = false;

char *set_min_swapsize(long long size) { min_swapsize = size; return NULL; }
char *set_max_swapsize(long long size) { max_swapsize = size; return NULL; }
char *set_swappath(long long dummy) { (void)dummy; return swappath; }
char *set_paranoid(long long dummy) { paranoid = true; return NULL; }
char *set_cooldown(long long duration) { (void)duration; return NULL; }
char *set_daemon(long long dummy) { (void)dummy; return NULL; }
char *set_erase(long long dummy) { (void)dummy; return NULL; }
char *set_pidfile(long long dummy) { (void)dummy; return NULL; }
char *set_quiet(long long dummy) { quiet = 1; return NULL; }
char *set_verbose(long long dummy) { verbose = 1; return NULL; }
bool main_check_config(void) { return true; }
bool swaps_check_config(void) { return true; }
bool swapfs_large_enough(void) { return true; }
bool to_swapdir(void) { return true; }

/* Include memory.c first to provide setter functions and globals */
#include "../src/memory.c"

/* Include opts.c */
#include "../src/opts.c"

/* Reset opts module globals */
static void opts_reset(void)
{
  strcpy(configfile, ETCPREFIX"/swapspace.conf");
  configfile_explicit = false;
}

void swap_state_reset(void) {}

static void setup(void)
{
  opts_reset();
  mock_data = NULL;
  mock_data_len = 0;
  mock_data_pos = 0;
  mock_ferror_result = 0;
  min_swapsize = 4 * MEGA;
  max_swapsize = 2 * TERA;
  strcpy(swappath, "/var/lib/swapspace");
  paranoid = false;
  lower_freelimit = 20;
  upper_freelimit = 60;
  freetarget = 30;
  buffer_elasticity = 30;
  cache_elasticity = 80;
  quiet = 1;
  verbose = 0;
}

static void teardown(void)
{
}

START_TEST(test_handle_configitem_known_key_sets_value)
{
  ck_assert_int_eq(freetarget, 30);
  ck_assert(handle_configitem("freetarget", "50"));
  ck_assert_int_eq(freetarget, 50);
}
END_TEST

START_TEST(test_handle_configitem_unknown_key_returns_false)
{
  ck_assert(!handle_configitem("nonexistent_option", "123"));
}
END_TEST

START_TEST(test_handle_configitem_boolean_flag)
{
  ck_assert_int_eq(verbose, 0);
  ck_assert(handle_configitem("verbose", NULL));
  ck_assert_int_eq(verbose, 1);
}
END_TEST

START_TEST(test_handle_configitem_numeric_with_unit_kilo)
{
  ck_assert_int_eq(min_swapsize, 4 * MEGA);
  ck_assert(handle_configitem("min_swapsize", "16K"));
  ck_assert_int_eq(min_swapsize, 16 * KILO);
}
END_TEST

START_TEST(test_handle_configitem_numeric_with_unit_mega)
{
  ck_assert_int_eq(max_swapsize, 2 * TERA);
  ck_assert(handle_configitem("max_swapsize", "1M"));
  ck_assert_int_eq(max_swapsize, MEGA);
}
END_TEST

START_TEST(test_handle_configitem_string_option)
{
  char expected[PATH_MAX];
  strcpy(expected, "/var/lib/swapspace");
  ck_assert(handle_configitem("swappath", "/var/lib/swapspace"));
  ck_assert_str_eq(swappath, "/var/lib/swapspace");
}
END_TEST

START_TEST(test_handle_configitem_numeric_too_small)
{
  ck_assert(!handle_configitem("lower_freelimit", "-1"));
}
END_TEST

START_TEST(test_handle_configitem_numeric_too_large)
{
  ck_assert(!handle_configitem("upper_freelimit", "101"));
}
END_TEST

START_TEST(test_read_config_empty_file)
{
  mock_data = "";
  mock_data_len = 1;
  ck_assert(read_config());
}
END_TEST

START_TEST(test_read_config_with_valid_entry)
{
  mock_data = "freetarget = 40\n";
  mock_data_len = strlen(mock_data);
  ck_assert(read_config());
  ck_assert_int_eq(freetarget, 40);
}
END_TEST

START_TEST(test_read_config_with_comment)
{
  mock_data = "# this is a comment\nfreetarget = 35\n";
  mock_data_len = strlen(mock_data);
  ck_assert(read_config());
  ck_assert_int_eq(freetarget, 35);
}
END_TEST

START_TEST(test_read_config_multiple_entries)
{
  mock_data = "lower_freelimit = 10\nupper_freelimit = 80\n";
  mock_data_len = strlen(mock_data);
  ck_assert(read_config());
  ck_assert_int_eq(lower_freelimit, 10);
  ck_assert_int_eq(upper_freelimit, 80);
}
END_TEST

START_TEST(test_read_cmdline_short_option)
{
  char *argv[] = {"swapspace", "-q", NULL};
  ck_assert(read_cmdline(2, argv));
  ck_assert_int_eq(quiet, 1);
}
END_TEST

START_TEST(test_read_cmdline_long_option)
{
  char *argv[] = {"swapspace", "--verbose", NULL};
  ck_assert(read_cmdline(2, argv));
  ck_assert_int_eq(verbose, 1);
}
END_TEST

START_TEST(test_read_cmdline_option_with_value)
{
  char *argv[] = {"swapspace", "--min_swapsize=1M", NULL};
  ck_assert(read_cmdline(2, argv));
  ck_assert_int_eq(min_swapsize, MEGA);
}
END_TEST

START_TEST(test_read_cmdline_short_option_with_value)
{
  char *argv[] = {"swapspace", "-m", "2M", NULL};
  ck_assert(read_cmdline(3, argv));
  ck_assert_int_eq(min_swapsize, 2 * MEGA);
}
END_TEST

START_TEST(test_read_cmdline_invalid_option)
{
  char *argv[] = {"swapspace", "--nonexistent", NULL};
  ck_assert(!read_cmdline(2, argv));
}
END_TEST

Suite *opts_suite(void)
{
  Suite *s = suite_create("Opts");
  TCase *tc = tcase_create("Core");
  tcase_add_checked_fixture(tc, setup, teardown);
  tcase_add_test(tc, test_handle_configitem_known_key_sets_value);
  tcase_add_test(tc, test_handle_configitem_unknown_key_returns_false);
  tcase_add_test(tc, test_handle_configitem_boolean_flag);
  tcase_add_test(tc, test_handle_configitem_numeric_with_unit_kilo);
  tcase_add_test(tc, test_handle_configitem_numeric_with_unit_mega);
  tcase_add_test(tc, test_handle_configitem_string_option);
  tcase_add_test(tc, test_handle_configitem_numeric_too_small);
  tcase_add_test(tc, test_handle_configitem_numeric_too_large);
  tcase_add_test(tc, test_read_config_empty_file);
  tcase_add_test(tc, test_read_config_with_valid_entry);
  tcase_add_test(tc, test_read_config_with_comment);
  tcase_add_test(tc, test_read_config_multiple_entries);
  tcase_add_test(tc, test_read_cmdline_short_option);
  tcase_add_test(tc, test_read_cmdline_long_option);
  tcase_add_test(tc, test_read_cmdline_option_with_value);
  tcase_add_test(tc, test_read_cmdline_short_option_with_value);
  tcase_add_test(tc, test_read_cmdline_invalid_option);
  suite_add_tcase(s, tc);
  return s;
}

int main(void)
{
  int failures = 0;
  SRunner *runner = srunner_create(opts_suite());
  srunner_run_all(runner, CK_NORMAL);
  failures = srunner_ntests_failed(runner);
  srunner_free(runner);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
