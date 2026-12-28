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

/* Mock tracking for state module dependencies */
static long long last_memory_target = 0;
static int memory_target_calls = 0;
static bool thrashing_value = false;
static int thrashing_calls = 0;
static long long last_alloc_size = 0;
static int alloc_calls = 0;
static bool alloc_result = true;
static long long last_free_size = 0;
static int free_calls = 0;

long long memory_target(void)
{
  memory_target_calls++;
  return last_memory_target;
}

bool check_thrashing(void)
{
  thrashing_calls++;
  return thrashing_value;
}

bool alloc_swapfile(long long size)
{
  last_alloc_size = size;
  alloc_calls++;
  return alloc_result;
}

void free_swapfile(long long maxsize)
{
  last_free_size = maxsize;
  free_calls++;
}

/* Macros to expose static symbols from state.c */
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

/* Forward declaration */
void state_reset(void);

/* Include state.c directly */
#include "../src/state.c"

/* Reset all static state to defaults */
void state_reset(void)
{
  cooldown_time = 600;
  cooldown_max = 1200;
  adaptive_cd = 600;
  timer = 0;
  last_alloc_tick = 0;
  last_dealloc_tick = 0;
  thrash_count = 0;
  the_state = st_hungry;
  need_diet = false;
  oldreqbytes = 0;
  diet_fail_count = 0;

  last_memory_target = 0;
  memory_target_calls = 0;
  thrashing_value = false;
  thrashing_calls = 0;
  last_alloc_size = 0;
  alloc_calls = 0;
  alloc_result = true;
  last_free_size = 0;
  free_calls = 0;
}

static void setup(void)
{
  state_reset();
}

static void teardown(void)
{
}

START_TEST(test_request_diet_sets_flag)
{
  ck_assert(!need_diet);
  request_diet();
  ck_assert(need_diet);
}
END_TEST

START_TEST(test_handle_requirements_diet_from_need_diet)
{
  need_diet = true;
  the_state = st_steady;
  handle_requirements();
  ck_assert_int_eq(the_state, st_diet);
  ck_assert(!need_diet);
}
END_TEST

START_TEST(test_handle_requirements_thrashing_to_diet)
{
  need_diet = false;
  the_state = st_hungry;
  thrashing_value = true;
  handle_requirements();
  ck_assert_int_eq(the_state, st_diet);
  ck_assert_int_eq(thrashing_calls, 1);
}
END_TEST

START_TEST(test_handle_requirements_alloc_success_transitions_hungry)
{
  the_state = st_hungry;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = 2 * MEGA;
  alloc_result = true;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(alloc_calls, 1);
  ck_assert_int_eq(last_alloc_size, 2 * MEGA);
  ck_assert_int_eq(the_state, st_hungry);
}
END_TEST

START_TEST(test_handle_requirements_alloc_failure_keeps_state)
{
  the_state = st_steady;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = MEGA;
  alloc_result = false;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(alloc_calls, 1);
  ck_assert_int_eq(last_alloc_size, MEGA);
  ck_assert_int_eq(the_state, st_steady);
}
END_TEST

START_TEST(test_handle_requirements_timeout_overfed_transitions_steady)
{
  the_state = st_overfed;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = -MEGA;
  timer = 0;

  handle_requirements();

  ck_assert_int_eq(the_state, st_steady);
  ck_assert_int_eq(free_calls, 1);
  ck_assert_int_eq(last_free_size, MEGA);
}
END_TEST

START_TEST(test_handle_requirements_timeout_not_overfed_transitions_steady)
{
  the_state = st_hungry;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = -MEGA;
  timer = 0;

  handle_requirements();

  ck_assert_int_eq(the_state, st_steady);
  ck_assert_int_eq(free_calls, 0);
}
END_TEST

START_TEST(test_handle_requirements_st_diet_negative_frees_swapfile)
{
  the_state = st_diet;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = -MEGA;
  diet_fail_count = 5;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(free_calls, 1);
  ck_assert_int_eq(last_free_size, MEGA);
  ck_assert_int_eq(diet_fail_count, 0);
}
END_TEST

START_TEST(test_handle_requirements_st_diet_positive_increments_diet_fail_count)
{
  the_state = st_diet;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = MEGA;
  diet_fail_count = 0;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(free_calls, 0);
  ck_assert_int_eq(diet_fail_count, 1);
}
END_TEST

START_TEST(test_handle_requirements_st_steady_negative_transitions_overfed)
{
  the_state = st_steady;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = -MEGA;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(the_state, st_overfed);
}
END_TEST

START_TEST(test_handle_requirements_st_overfed_nonnegative_transitions_steady)
{
  the_state = st_overfed;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = 0;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(the_state, st_steady);
}
END_TEST

START_TEST(test_adaptive_cooldown_update_thrash_increases_cd)
{
  adaptive_cd = 600;
  thrash_count = 0;
  runclock = 100;
  last_alloc_tick = 100;
  last_dealloc_tick = 100;

  adaptive_cooldown_update(true, true);

  ck_assert_int_eq(adaptive_cd, 900);
  ck_assert_int_eq(thrash_count, 1);
}
END_TEST

START_TEST(test_adaptive_cooldown_update_stable_decays_cd)
{
  adaptive_cd = 900;
  thrash_count = 0;
  last_alloc_tick = 0;
  last_dealloc_tick = 0;

  adaptive_cooldown_update(false, false);

  ck_assert_int_eq(adaptive_cd, 600);
  ck_assert_int_eq(thrash_count, 0);
}
END_TEST

START_TEST(test_set_cooldown_changes_base)
{
  cooldown_time = 600;
  adaptive_cd = 900;
  timer = 0;

  set_cooldown(300);

  ck_assert_int_eq(cooldown_time, 300);
  ck_assert_int_eq(adaptive_cd, 300);
  ck_assert_int_eq(timer, 300);
}
END_TEST

START_TEST(test_timer_ticks_and_timeouts)
{
  timer = 3;
  timer_tick();
  ck_assert_int_eq(timer, 2);
  timer_tick();
  ck_assert_int_eq(timer, 1);
  timer_tick();
  ck_assert(timer_timeout());
  ck_assert_int_eq(timer, 0);
}
END_TEST

START_TEST(test_handle_requirements_st_hungry_noop)
{
  the_state = st_hungry;
  need_diet = false;
  thrashing_value = false;
  last_memory_target = -MEGA;
  timer = 2;

  handle_requirements();

  ck_assert_int_eq(the_state, st_hungry);
  ck_assert_int_eq(alloc_calls, 0);
  ck_assert_int_eq(free_calls, 0);
}
END_TEST

Suite *state_suite(void)
{
  Suite *s = suite_create("State");
  TCase *tc = tcase_create("Core");
  tcase_add_checked_fixture(tc, setup, teardown);
  tcase_add_test(tc, test_request_diet_sets_flag);
  tcase_add_test(tc, test_handle_requirements_diet_from_need_diet);
  tcase_add_test(tc, test_handle_requirements_thrashing_to_diet);
  tcase_add_test(tc, test_handle_requirements_alloc_success_transitions_hungry);
  tcase_add_test(tc, test_handle_requirements_alloc_failure_keeps_state);
  tcase_add_test(tc, test_handle_requirements_timeout_overfed_transitions_steady);
  tcase_add_test(tc, test_handle_requirements_timeout_not_overfed_transitions_steady);
  tcase_add_test(tc, test_handle_requirements_st_diet_negative_frees_swapfile);
  tcase_add_test(tc, test_handle_requirements_st_diet_positive_increments_diet_fail_count);
  tcase_add_test(tc, test_handle_requirements_st_steady_negative_transitions_overfed);
  tcase_add_test(tc, test_handle_requirements_st_overfed_nonnegative_transitions_steady);
  tcase_add_test(tc, test_handle_requirements_st_hungry_noop);
  tcase_add_test(tc, test_adaptive_cooldown_update_thrash_increases_cd);
  tcase_add_test(tc, test_adaptive_cooldown_update_stable_decays_cd);
  tcase_add_test(tc, test_set_cooldown_changes_base);
  tcase_add_test(tc, test_timer_ticks_and_timeouts);
  suite_add_tcase(s, tc);
  return s;
}

int main(void)
{
  int failures = 0;
  SRunner *runner = srunner_create(state_suite());
  srunner_run_all(runner, CK_NORMAL);
  failures = srunner_ntests_failed(runner);
  srunner_free(runner);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
