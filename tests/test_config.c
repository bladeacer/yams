#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include "config.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Point the config file at a per-test path so tests never touch the real
 * user configuration. */
static char config_tmp[4096];

static int setup_config_path(void **state) {
    (void)state;
    snprintf(config_tmp, sizeof(config_tmp), "/tmp/yams-test-config-%ld", (long)getpid());
    unlink(config_tmp);
    config_file_set_path(config_tmp);
    config_file_set_autosave(false);
    /* Earlier tests in this binary mutate the globals; restore defaults. */
    set_art_mode(0);
    set_seek_interval(5);
    set_art_debounce(200);
    set_player_name("");
    return 0;
}

static int teardown_config_path(void **state) {
    (void)state;
    unlink(config_tmp);
    config_file_set_path(NULL);
    config_file_set_autosave(false);
    return 0;
}

static void write_config_file(const char *text) {
    FILE *f = fopen(config_tmp, "w");
    assert_non_null(f);
    fputs(text, f);
    fclose(f);
}

static void test_load_missing_file_keeps_defaults(void **state) {
    (void)state;
    unlink(config_tmp);
    assert_false(config_file_load());
    assert_int_equal(get_art_debounce(), 200);
    assert_int_equal(get_seek_interval(), 5);
    assert_int_equal(get_art_mode(), 0);
    assert_string_equal(get_player_name(), "");
}

static void test_load_round_trip_all_keys(void **state) {
    (void)state;
    write_config_file(
        "art_mode = sixel\n"
        "seek_interval = 15\n"
        "art_debounce = 400\n"
        "player = spotify\n");
    assert_true(config_file_load());
    assert_int_equal(get_art_mode(), 23); /* sixel */
    assert_int_equal(get_seek_interval(), 15);
    assert_int_equal(get_art_debounce(), 400);
    assert_string_equal(get_player_name(), "spotify");
}

static void test_load_ignores_unknown_keys_and_comments(void **state) {
    (void)state;
    write_config_file(
        "# comment\n"
        "bogus_key = 42\n"
        "\n"
        "seek_interval = 9\n");
    assert_true(config_file_load());
    assert_int_equal(get_seek_interval(), 9);
    assert_int_equal(get_art_debounce(), 200); /* untouched default */
}

static void test_load_clamps_out_of_range_values(void **state) {
    (void)state;
    write_config_file(
        "art_mode = 999\n"
        "seek_interval = 500\n"
        "art_debounce = -3\n");
    assert_true(config_file_load());
    assert_int_equal(get_art_mode(), ART_MODE_COUNT - 1);
    assert_int_equal(get_seek_interval(), 60);
    assert_int_equal(get_art_debounce(), 0);
}

static void test_load_clamps_low_seek_and_high_debounce(void **state) {
    (void)state;
    write_config_file(
        "seek_interval = 0\n"
        "art_debounce = 9000\n");
    assert_true(config_file_load());
    assert_int_equal(get_seek_interval(), 1);
    assert_int_equal(get_art_debounce(), 5000);
}

static void test_load_player_truncated_to_64(void **state) {
    (void)state;
    char text[256];
    memset(text, 0, sizeof(text));
    strcpy(text, "player = ");
    char name[129];
    memset(name, 'A', sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    strcat(text, name);
    write_config_file(text);
    assert_true(config_file_load());
    assert_int_equal(strlen(get_player_name()), 63);
    set_player_name("");
}

static void test_save_round_trip(void **state) {
    (void)state;
    set_art_mode(1); /* braille */
    set_seek_interval(30);
    set_art_debounce(750);
    set_player_name("tauon");

    /* Reuse the file writer through a save request with autosave on. */
    config_file_set_autosave(true);
    config_file_request_save();
    config_file_flush();

    /* Reset to defaults and load back. */
    set_art_mode(0);
    set_seek_interval(5);
    set_art_debounce(200);
    set_player_name("");
    config_file_set_autosave(false);

    assert_true(config_file_load());
    assert_int_equal(get_art_mode(), 1);
    assert_int_equal(get_seek_interval(), 30);
    assert_int_equal(get_art_debounce(), 750);
    assert_string_equal(get_player_name(), "tauon");
}

static void test_load_names_resolve_to_ids(void **state) {
    (void)state;
    write_config_file("art_mode = kitty\n");
    assert_true(config_file_load());
    assert_int_equal(get_art_mode(), 24);
    write_config_file("art_mode = ascii\n");
    assert_true(config_file_load());
    assert_int_equal(get_art_mode(), 0);
}

static void test_art_debounce_default(void **state) {
    (void)state;
    assert_int_equal(get_art_debounce(), 200);
}

static void test_art_debounce_set_get(void **state) {
    (void)state;
    set_art_debounce(500);
    assert_int_equal(get_art_debounce(), 500);
    set_art_debounce(100);
    assert_int_equal(get_art_debounce(), 100);
}

static void test_art_debounce_clamp_low(void **state) {
    (void)state;
    set_art_debounce(-50);
    assert_int_equal(get_art_debounce(), 0);
}

static void test_art_debounce_clamp_high(void **state) {
    (void)state;
    set_art_debounce(10000);
    assert_int_equal(get_art_debounce(), 5000);
}

static void test_art_debounce_edge_zero(void **state) {
    (void)state;
    set_art_debounce(0);
    assert_int_equal(get_art_debounce(), 0);
}

static void test_art_debounce_edge_max(void **state) {
    (void)state;
    set_art_debounce(5000);
    assert_int_equal(get_art_debounce(), 5000);
}

static void test_player_name_default_empty(void **state) {
    (void)state;
    assert_string_equal(get_player_name(), "");
}

static void test_player_name_set_get(void **state) {
    (void)state;
    set_player_name("spotify");
    assert_string_equal(get_player_name(), "spotify");
    set_player_name("mpd");
    assert_string_equal(get_player_name(), "mpd");
}

static void test_player_name_reset_to_auto(void **state) {
    (void)state;
    set_player_name("spotify");
    set_player_name("");
    assert_string_equal(get_player_name(), "");
}

static void test_player_name_null_resets(void **state) {
    (void)state;
    set_player_name("spotify");
    set_player_name(NULL);
    assert_string_equal(get_player_name(), "");
}

static void test_player_switch_auto_to_specific(void **state) {
    (void)state;
    set_player_name("");
    assert_string_equal(get_player_name(), "");
    set_player_name("firefox");
    assert_string_equal(get_player_name(), "firefox");
}

static void test_player_switch_specific_to_auto(void **state) {
    (void)state;
    set_player_name("tauon");
    assert_string_equal(get_player_name(), "tauon");
    set_player_name("");
    assert_string_equal(get_player_name(), "");
}

static void test_player_switch_between_specific(void **state) {
    (void)state;
    set_player_name("spotify");
    assert_string_equal(get_player_name(), "spotify");
    set_player_name("firefox");
    assert_string_equal(get_player_name(), "firefox");
    set_player_name("tauon");
    assert_string_equal(get_player_name(), "tauon");
}

static void test_player_name_buffer_truncated(void **state) {
    (void)state;
    char long_name[128];
    memset(long_name, 'A', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    set_player_name(long_name);
    const char *result = get_player_name();
    assert_int_equal(strlen(result), 63);
    set_player_name("");
    assert_string_equal(get_player_name(), "");
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_art_debounce_default),
        cmocka_unit_test(test_art_debounce_set_get),
        cmocka_unit_test(test_art_debounce_clamp_low),
        cmocka_unit_test(test_art_debounce_clamp_high),
        cmocka_unit_test(test_art_debounce_edge_zero),
        cmocka_unit_test(test_art_debounce_edge_max),
        cmocka_unit_test(test_player_name_default_empty),
        cmocka_unit_test(test_player_name_set_get),
        cmocka_unit_test(test_player_name_reset_to_auto),
        cmocka_unit_test(test_player_name_null_resets),
        cmocka_unit_test(test_player_switch_auto_to_specific),
        cmocka_unit_test(test_player_switch_specific_to_auto),
        cmocka_unit_test(test_player_switch_between_specific),
        cmocka_unit_test(test_player_name_buffer_truncated),
        cmocka_unit_test_setup_teardown(test_load_missing_file_keeps_defaults,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_load_round_trip_all_keys,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_load_ignores_unknown_keys_and_comments,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_load_clamps_out_of_range_values,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_load_clamps_low_seek_and_high_debounce,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_load_player_truncated_to_64,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_save_round_trip,
                                        setup_config_path, teardown_config_path),
        cmocka_unit_test_setup_teardown(test_load_names_resolve_to_ids,
                                        setup_config_path, teardown_config_path),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
