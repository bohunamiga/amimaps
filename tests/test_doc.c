#include <stdio.h>
#include "t.h"
#include "core/doc.h"
#include "core/platform.h"

void test_doc_save_load(void)
{
    am_doc a, b;
    char err[80];
    FILE *f;
    am_mkdir("build");
    T_EQ_INT(am_doc_init(&a), 0);
    T_EQ_INT(am_doc_init(&b), 0);
    T_EQ_INT(am_doc_load(&a, "tests/data/garmin.gpx", err, sizeof err), 0);
    T_ASSERT(strcmp(am_doc_name(&a), "garmin.gpx") == 0);
    T_EQ_INT(am_doc_save(&a, "build/doc_test.gpx", err, sizeof err), 0);
    T_ASSERT(strcmp(a.path, "build/doc_test.gpx") == 0);
    T_EQ_INT(am_edit_dirty(a.e), 0);
    f = fopen("build/doc_test.gpx.tmp", "rb");
    T_ASSERT(f == NULL);
    T_EQ_INT(am_doc_load(&b, "build/doc_test.gpx", err, sizeof err), 0);
    T_EQ_INT(am_gpx_count(&b.g), am_gpx_count(&a.g));
    T_EQ_INT(b.sel_line, -1);
    am_doc_free(&a);
    am_doc_free(&b);
}

void test_doc_load_errors(void)
{
    am_doc d;
    char err[80];
    am_doc_init(&d);
    T_EQ_INT(am_doc_load(&d, "tests/data/garmin.gpx", err, sizeof err), 0);
    T_ASSERT(am_doc_load(&d, "tests/data/no_such.gpx", err, sizeof err) != 0);
    T_ASSERT(err[0] != 0);
    T_ASSERT(am_doc_load(&d, "tests/data/osm_6_34_20.png", err, sizeof err) != 0);
    T_EQ_INT(am_gpx_count(&d.g), 4);            /* the open document stays */
    T_ASSERT(strcmp(am_doc_name(&d), "garmin.gpx") == 0);
    T_ASSERT(am_doc_save(&d, "build/no_dir/x.gpx", err, sizeof err) != 0);
    T_ASSERT(strcmp(d.path, "tests/data/garmin.gpx") == 0);
    am_doc_free(&d);
}
