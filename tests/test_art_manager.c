#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <cmocka.h>
#include "art_manager.h"
#include "art.h"
#include "metadata.h"
#include "config.h"
#include "utils.h"

/* ----------------------------------------------------------------------- */
/* Helpers                                                               */
/* ----------------------------------------------------------------------- */

static void test_reset(void) {
    reset_art();
    art_manager_set_clock_ms(0);
}

/* ----------------------------------------------------------------------- */
/* Tests: basic state after reset                                         */
/* ----------------------------------------------------------------------- */

static void test_reset_clears_retry_state(void **state) {
    (void)state;
    reset_art();
    assert_false(is_retry_pending());
    assert_int_equal(get_art_retry_at(), 0);
}

static void test_reset_art_sets_current_time(void **state) {
    (void)state;
    expire_art_debounce();
    assert_int_equal(get_last_metadata_change_time(), 0);
    reset_art();
    long t = get_last_metadata_change_time();
    assert_true(t > 0);
    assert_true(t <= get_ms());
}

/* ----------------------------------------------------------------------- */
/* Tests: debounce expiry                                                */
/* ----------------------------------------------------------------------- */

static void test_expire_debounce_sets_time_to_zero(void **state) {
    (void)state;
    reset_art();
    assert_true(get_last_metadata_change_time() > 0);
    expire_art_debounce();
    assert_int_equal(get_last_metadata_change_time(), 0);
}

static void test_debounce_starts_zero_on_expire(void **state) {
    (void)state;
    expire_art_debounce();
    assert_int_equal(get_last_metadata_change_time(), 0);
    long now = get_ms();
    assert_true(now - get_last_metadata_change_time() >= 0);
}

/* ----------------------------------------------------------------------- */
/* Tests: retry state machine with injected clock                        */
/* Uses force=true for the initial call, then force=false for retries
 * (which only trigger via should_retry).                                */
/* ----------------------------------------------------------------------- */

static void test_remote_url_schedules_first_retry(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    /* force=true: src is remote, buffer is NULL → enters render path. */
    update_and_render_art("https://example.com/art.jpg", "sig1", 100, 100, true);

    assert_true(is_retry_pending());
    long retry_at_val = get_art_retry_at();
    assert_true(retry_at_val > 0);
    /* The first delay is 1000ms, scheduled at now(10000) + 1000 = 11000. */
    assert_int_equal(retry_at_val, 11000);

    test_reset();
}

static void test_retry_backoff_increases_with_attempts(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    const char *remote_url = "https://example.com/art.jpg";
    const char *sig = "sig_retry";

    /* Attempt 1: force=true, scheduled at 10000 + 1000 = 11000 */
    update_and_render_art(remote_url, sig, 100, 100, true);
    assert_int_equal(get_art_retry_at(), 11000);

    /* Attempt 2: clock past retry_at, force=false → should_retry=true
     * but force=false means path_changed block is skipped, preserving state.
     * retry_attempt was 1, so delay = retry_delays[1] = 2000.
     * retry_at = 12000 + 2000 = 14000. */
    art_manager_set_clock_ms(12000);
    update_and_render_art(remote_url, sig, 100, 100, false);
    assert_int_equal(get_art_retry_at(), 14000);

    /* Attempt 3: clock past 14000, force=false. retry_attempt=2, delay=5000.
     * retry_at = 15000 + 5000 = 20000. */
    art_manager_set_clock_ms(15000);
    update_and_render_art(remote_url, sig, 100, 100, false);
    assert_int_equal(get_art_retry_at(), 20000);

    /* Attempt 4: clock past 20000, force=false. retry_attempt=3, delay=10000.
     * retry_at = 21000 + 10000 = 31000. */
    art_manager_set_clock_ms(21000);
    update_and_render_art(remote_url, sig, 100, 100, false);
    assert_int_equal(get_art_retry_at(), 31000);

    /* Attempt 5+: retry_attempt=4, delay=30000.
     * retry_at = 32000 + 30000 = 62000. */
    art_manager_set_clock_ms(32000);
    update_and_render_art(remote_url, sig, 100, 100, false);
    assert_int_equal(get_art_retry_at(), 62000);

    test_reset();
}

static void test_retry_expired_timer_retriggers_render(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    const char *remote_url = "https://example.com/art.jpg";
    const char *sig = "sig_retrig";

    /* First call: schedules retry at 11000. */
    update_and_render_art(remote_url, sig, 100, 100, true);
    assert_true(is_retry_pending());
    assert_int_equal(get_art_retry_at(), 11000);

    /* Advance clock past retry_at. force=false → should_retry=true. */
    art_manager_set_clock_ms(12000);
    update_and_render_art(remote_url, sig, 100, 100, false);

    /* Should have rescheduled (second delay = 2000). */
    assert_true(is_retry_pending());
    assert_int_equal(get_art_retry_at(), 14000);

    test_reset();
}

static void test_retry_non_remote_does_not_schedule(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    /* Local file path: not remote, so no retry scheduled. */
    update_and_render_art("/home/user/art.jpg", "sig_local", 100, 100, true);

    assert_false(is_retry_pending());

    test_reset();
}

static void test_retry_cleared_on_path_change(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    const char *url1 = "https://example.com/art1.jpg";
    const char *url2 = "https://example.com/art2.jpg";

    /* Schedule a retry for url1. */
    update_and_render_art(url1, "sig1", 100, 100, true);
    assert_true(is_retry_pending());

    /* Change to a different URL with force=true. This resets retry state
     * for the new source. */
    update_and_render_art(url2, "sig2", 100, 100, true);

    /* A new retry should be scheduled for url2. */
    assert_true(is_retry_pending());
    /* url2 path changed, so it schedules its own first retry at now+1000. */
    long second_retry_at = get_art_retry_at();
    assert_true(second_retry_at > 0);
    assert_int_equal(second_retry_at, 11000);

    test_reset();
}

/* ----------------------------------------------------------------------- */
/* Tests: fallback text paths                                            */
/* ----------------------------------------------------------------------- */

static void test_fallback_text_no_art(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    /* Non-remote source: fallback text says "No album art". */
    update_and_render_art("/nonexistent/image.jpg", "sig", 100, 100, true);

    assert_false(is_retry_pending());

    test_reset();
}

static void test_fallback_text_retry_in_progress(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(10000);
    set_art_debounce(0);

    const char *remote_url = "https://example.com/art.jpg";

    update_and_render_art(remote_url, "sig_retry", 100, 100, true);

    /* The second call (while retry is pending) should produce retry text. */
    art_manager_set_clock_ms(10500);
    update_and_render_art(remote_url, "sig_retry", 100, 100, false);

    /* buffer exists and retry is still pending. */
    assert_true(is_retry_pending());

    test_reset();
}

/* ----------------------------------------------------------------------- */
/* Tests: clock injection                                                */
/* ----------------------------------------------------------------------- */

static void test_clock_injection(void **state) {
    (void)state;
    art_manager_set_clock_ms(42000);
    assert_int_equal(art_manager_get_clock_ms(), 42000);
    art_manager_set_clock_ms(0);
}

/* ----------------------------------------------------------------------- */
/* Tests: state transitions - full cycle                                 */
/* ----------------------------------------------------------------------- */

static void test_state_transition_reset_to_retry_to_expired(void **state) {
    (void)state;
    reset_art();
    art_manager_set_clock_ms(50000);
    set_art_debounce(0);

    const char *url = "https://cdn.test/cover.png";

    /* Phase 1: initial call - schedules first retry */
    update_and_render_art(url, "sig_a", 100, 100, true);
    assert_true(is_retry_pending());
    assert_int_equal(get_art_retry_at(), 51000);

    /* Phase 2: before retry expires - buffer exists, no render */
    art_manager_set_clock_ms(50500);
    /* No call here; the buffer is already set. */

    /* Phase 3: retry expires - force=false, should_retry=true */
    art_manager_set_clock_ms(51500);
    update_and_render_art(url, "sig_a", 100, 100, false);
    assert_true(is_retry_pending());
    /* Second delay = 2000ms, at 51500 + 2000 = 53500 */
    assert_int_equal(get_art_retry_at(), 53500);

    /* Phase 4: path change clears retry state */
    update_and_render_art("https://cdn.test/new.png", "sig_b", 100, 100, true);
    assert_true(is_retry_pending());

    test_reset();
}

/* ----------------------------------------------------------------------- */
/* Main                                                                    */
/* ----------------------------------------------------------------------- */

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_reset_clears_retry_state),
        cmocka_unit_test(test_reset_art_sets_current_time),
        cmocka_unit_test(test_expire_debounce_sets_time_to_zero),
        cmocka_unit_test(test_debounce_starts_zero_on_expire),
        cmocka_unit_test(test_remote_url_schedules_first_retry),
        cmocka_unit_test(test_retry_backoff_increases_with_attempts),
        cmocka_unit_test(test_retry_expired_timer_retriggers_render),
        cmocka_unit_test(test_retry_non_remote_does_not_schedule),
        cmocka_unit_test(test_retry_cleared_on_path_change),
        cmocka_unit_test(test_fallback_text_no_art),
        cmocka_unit_test(test_fallback_text_retry_in_progress),
        cmocka_unit_test(test_clock_injection),
        cmocka_unit_test(test_state_transition_reset_to_retry_to_expired),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
