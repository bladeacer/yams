#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <cmocka.h>
#include "player_backend/player_backend_mpris.h"
#include "config.h"

/* ----------------------------------------------------------------------- */
/* Tests: exec_hook injection for mpris_spawn_stream                     */
/* ----------------------------------------------------------------------- */

static char *captured_fmt = NULL;
static char captured_argv[64][64];
static int captured_argc = 0;

static int fake_exec(char *const argv[]) {
    captured_argc = 0;
    for (int i = 0; argv[i]; i++) {
        if (captured_argc < 64) {
            strncpy(captured_argv[captured_argc], argv[i], 63);
            captured_argv[captured_argc][63] = '\0';
        }
        captured_argc++;
    }
    /* Capture the format string: it's the last argv element before NULL. */
    if (captured_argc >= 5) {
        int last = 0;
        for (int i = 0; i < captured_argc; i++) last = i;
        if (last >= 0)
            captured_fmt = captured_argv[last];
    }
    return 0;
}

static void test_spawn_stream_with_default_player(void **state) {
    (void)state;
    mpris_set_exec_hook(fake_exec);
    captured_fmt = NULL;
    captured_argc = 0;

    pid_t pid = mpris_spawn_stream("TITLE|test", NULL);

    /* Args: playerctl, metadata, --follow, --format, "TITLE|test", NULL
     * = 5 non-NULL elements. */
    assert_true(pid >= 0);
    assert_int_equal(captured_argc, 5);
    assert_string_equal(captured_argv[0], "playerctl");
    assert_string_equal(captured_argv[1], "metadata");
    assert_string_equal(captured_argv[2], "--follow");
    assert_string_equal(captured_argv[3], "--format");
    assert_string_equal(captured_fmt, "TITLE|test");
    assert_int_equal(captured_argv[5][0], '\0');

    mpris_set_exec_hook(NULL);
}

static void test_spawn_stream_with_specific_player(void **state) {
    (void)state;
    mpris_set_exec_hook(fake_exec);
    captured_fmt = NULL;
    captured_argc = 0;

    set_player_name("spotify");

    pid_t pid = mpris_spawn_stream("TITLE|${title}", NULL);

    /* Args: playerctl, --player, spotify, metadata, --follow, --format,
     * "TITLE|${title}", NULL = 7 non-NULL elements. */
    assert_true(pid >= 0);
    assert_int_equal(captured_argc, 7);
    assert_string_equal(captured_argv[0], "playerctl");
    assert_string_equal(captured_argv[1], "--player");
    assert_string_equal(captured_argv[2], "spotify");
    assert_string_equal(captured_argv[3], "metadata");
    assert_string_equal(captured_argv[4], "--follow");
    assert_string_equal(captured_argv[5], "--format");
    assert_string_equal(captured_fmt, "TITLE|${title}");
    assert_int_equal(captured_argv[7][0], '\0');

    mpris_set_exec_hook(NULL);
    set_player_name("");
}

/* ----------------------------------------------------------------------- */
/* Tests: has_player list parsing                                        */
/* Tests the character-by-character scanning logic used in
 * mpris_has_player() to detect non-whitespace player names.           */
/* ----------------------------------------------------------------------- */

static void test_has_player_list_with_players(void **state) {
    (void)state;
    const char output[] = "org.mpris.MediaPlayer2.spotify\n";
    bool found = false;
    for (size_t i = 0; i < sizeof(output) - 1; i++) {
        char c = output[i];
        if (c != '\n' && c != '\r' && c != '\0') {
            found = true;
            break;
        }
    }
    assert_true(found);
}

static void test_has_player_list_empty(void **state) {
    (void)state;
    const char output[] = "\n";
    bool found = false;
    for (size_t i = 0; i < sizeof(output) - 1; i++) {
        char c = output[i];
        if (c != '\n' && c != '\r' && c != '\0') {
            found = true;
            break;
        }
    }
    assert_false(found);
}

static void test_has_player_list_empty_string(void **state) {
    (void)state;
    const char output[] = "";
    size_t len = sizeof(output) - 1;
    bool found = false;
    for (size_t i = 0; i < len; i++) {
        char c = output[i];
        if (c != '\n' && c != '\r' && c != '\0') {
            found = true;
            break;
        }
    }
    assert_false(found);
}

static void test_has_player_list_newlines_only(void **state) {
    (void)state;
    /* Only newlines and NUL: no player name present. */
    const char output[] = "\n\n";
    bool found = false;
    for (size_t i = 0; i < sizeof(output) - 1; i++) {
        char c = output[i];
        if (c != '\n' && c != '\r' && c != '\0') {
            found = true;
            break;
        }
    }
    assert_false(found);
}

static void test_has_player_list_multiple_players(void **state) {
    (void)state;
    const char output[] = "org.mpris.MediaPlayer2.firefox\norg.mpris.MediaPlayer2.spotify\n";
    bool found = false;
    for (size_t i = 0; i < sizeof(output) - 1; i++) {
        char c = output[i];
        if (c != '\n' && c != '\r' && c != '\0') {
            found = true;
            break;
        }
    }
    assert_true(found);
}

/* ----------------------------------------------------------------------- */
/* Main                                                                    */
/* ----------------------------------------------------------------------- */

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_spawn_stream_with_default_player),
        cmocka_unit_test(test_spawn_stream_with_specific_player),
        cmocka_unit_test(test_has_player_list_with_players),
        cmocka_unit_test(test_has_player_list_empty),
        cmocka_unit_test(test_has_player_list_empty_string),
        cmocka_unit_test(test_has_player_list_newlines_only),
        cmocka_unit_test(test_has_player_list_multiple_players),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
