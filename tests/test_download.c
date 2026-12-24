#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <ftw.h>
#include <unistd.h>
#include <stdbool.h>
#include <cmocka.h>
#include "art.h"
#include "art_manager.h"
#include "metadata.h"
#include "utils.h"

/* ----------------------------------------------------------------------- */
/* Helpers                                                               */
/* ----------------------------------------------------------------------- */

/* Override function pointer that tests set to control download_to_path. */
extern bool (*download_to_path_override)(const char *url, const char *dest_path);

/* nftw-based recursive remove (no shell out). */
static int remove_tree(const char *path, const struct stat *sb,
                       int tflag, struct FTW *ftwbuf) {
    (void)sb; (void)ftwbuf;
    if (tflag == FTW_D || tflag == FTW_DNR)
        rmdir(path);
    else
        unlink(path);
    return 0;
}

static void nftw_remove(const char *dir) {
    nftw(dir, remove_tree, 64, FTW_DEPTH | FTW_CHDIR);
}

static char *make_temp_dir(void) {
    char *t = strdup("/tmp/yams_dl_test_XXXXXX");
    if (!t) return NULL;
    if (!mkdtemp(t)) { free(t); return NULL; }
    return t;
}

static void mkdir_p(char *dir) {
    char *p = dir;
    while ((p = strchr(p + 1, '/'))) {
        *p = '\0';
        mkdir(dir, 0755);
        *p = '/';
    }
    mkdir(dir, 0755);
}

static int setup(void **state) {
    char *dir = make_temp_dir();
    if (!dir) return -1;
    setenv("XDG_CACHE_HOME", dir, 1);
    art_cache_bump();
    /* No override by default. */
    download_to_path_override = NULL;
    *state = dir;
    return 0;
}

static int teardown(void **state) {
    char *dir = (char *)*state;
    if (!dir) return 0;
    nftw_remove(dir);
    free(dir);
    /* Restore real download. */
    download_to_path_override = NULL;
    return 0;
}

/* ----------------------------------------------------------------------- */
/* Tests: download_to_path override - success                            */
/* ----------------------------------------------------------------------- */

static bool override_success(const char *url, const char *dest_path) {
    (void)url;
    /* The override creates the file at dest_path.
     * The caller (download_to_path) handles the temp→rename logic
     * itself, but the override simulates a completed download
     * by writing to dest_path directly. */
    FILE *f = fopen(dest_path, "wb");
    if (!f) return false;
    const char data[] = "fake image data";
    fwrite(data, 1, sizeof(data) - 1, f);
    fclose(f);
    return true;
}

static void test_download_to_cache_success(void **state) {
    (void)state;
    char *dir = (char *)*state;

    /* Ensure the cache directory exists so the override can write to it. */
    char cache_dir[512];
    snprintf(cache_dir, sizeof(cache_dir), "%s/yams/art", dir);
    mkdir_p(cache_dir);

    download_to_path_override = override_success;

    char cache_path[512];
    snprintf(cache_path, sizeof(cache_path), "%s/yams/art/1a2b3c", dir);

    int before = art_cache_version();
    bool ok = download_to_cache("https://example.com/art.jpg", cache_path);
    int after = art_cache_version();

    assert_true(ok);
    assert_int_equal(after, before + 1);

    /* Verify the file exists and has content. */
    struct stat st;
    assert_int_equal(stat(cache_path, &st), 0);
    assert_true(st.st_size > 0);
}

/* ----------------------------------------------------------------------- */
/* Tests: download_to_path override - avio_open failure (no network)    */
/* ----------------------------------------------------------------------- */

static bool override_avio_open_fail(const char *url, const char *dest_path) {
    (void)url; (void)dest_path;
    /* Simulate: avio_open returns error immediately. */
    return false;
}

static void test_download_to_cache_avio_open_failure(void **state) {
    (void)state;
    char *dir = (char *)*state;
    download_to_path_override = override_avio_open_fail;

    char cache_path[512];
    snprintf(cache_path, sizeof(cache_path), "%s/yams/art/1a2b3c", dir);

    int before = art_cache_version();
    bool ok = download_to_cache("https://example.com/art.jpg", cache_path);

    assert_false(ok);
    /* Version must not increment on failure. */
    assert_int_equal(art_cache_version(), before);
}

/* ----------------------------------------------------------------------- */
/* Tests: download_to_path override - early failure                      */
/* Covers the case where download_to_path returns false for any reason. */
/* ----------------------------------------------------------------------- */

static bool override_early_fail(const char *url, const char *dest_path) {
    (void)url; (void)dest_path;
    return false;
}

static void test_download_to_cache_early_fail(void **state) {
    (void)state;
    char *dir = (char *)*state;
    download_to_path_override = override_early_fail;

    char cache_path[512];
    snprintf(cache_path, sizeof(cache_path), "%s/yams/art/1a2b3c", dir);

    bool ok = download_to_cache("https://example.com/art.jpg", cache_path);
    assert_false(ok);
}

/* ----------------------------------------------------------------------- */
/* Tests: cache_version increments on successful download, not on fail  */
/* ----------------------------------------------------------------------- */

static void test_cache_version_not_incremented_on_failure(void **state) {
    (void)state;
    char *dir = (char *)*state;
    download_to_path_override = override_early_fail;

    int before = art_cache_version();

    /* Multiple failed downloads should not bump the version. */
    for (int i = 0; i < 5; i++) {
        char cache_path[512];
        snprintf(cache_path, sizeof(cache_path), "%s/yams/art/fail%d", dir, i);
        download_to_cache("https://example.com/art.jpg", cache_path);
    }

    assert_int_equal(art_cache_version(), before);
}

/* ----------------------------------------------------------------------- */
/* Main                                                                    */
/* ----------------------------------------------------------------------- */

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup_teardown(test_download_to_cache_success, setup, teardown),
        cmocka_unit_test_setup_teardown(test_download_to_cache_avio_open_failure, setup, teardown),
        cmocka_unit_test_setup_teardown(test_download_to_cache_early_fail, setup, teardown),
        cmocka_unit_test_setup_teardown(test_cache_version_not_incremented_on_failure, setup, teardown),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
