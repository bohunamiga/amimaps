#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "t.h"
#include "tutil.h"
#include "core/search.h"

void test_search_path(void)
{
    char p[256];
    T_ASSERT(am_search_path(p, sizeof p, "P\xc5\x82ock zamek&x", 52.23, 21.01, 12) > 0);
    T_ASSERT(strcmp(p, "/api/?q=P%C5%82ock%20zamek%26x&limit=15&lat=52.2300&lon=21.0100&zoom=12") == 0);
    T_EQ_INT(am_search_path(p, 20, "Warszawa", 0, 0, 5), -1);
}

void test_search_parse_merges_streets(void)
{
    long len;
    uint8_t *j = t_read_file("tests/data/photon_krak.json", &len);
    am_place pl[AM_SEARCH_MAX];
    int n;
    T_ASSERT(j);
    n = am_search_parse((const char *)j, len, pl, AM_SEARCH_MAX);
    T_EQ_INT(n, 1);   /* five pieces of one street */
    T_ASSERT(strcmp(pl[0].name, "Krakowskie Przedmie\xc5\x9b" "cie") == 0);
    T_ASSERT(strstr(pl[0].detail, "Warszawa") != NULL);
    T_ASSERT(fabs(pl[0].lat - 52.2422087) < 1e-6 && fabs(pl[0].lon - 21.0152829) < 1e-6);
    T_EQ_INT(pl[0].has_ext, 1);
    T_ASSERT(pl[0].north > pl[0].south && pl[0].east > pl[0].west);
    T_ASSERT(pl[0].north >= 52.2468501 - 1e-9 && pl[0].south <= 52.2382033 + 1e-9);   /* merged extent */
    free(j);
}

void test_search_parse_detail_and_escapes(void)
{
    const char *j = "{\"type\":\"FeatureCollection\",\"features\":[{\"type\":\"Feature\",\"properties\":"
                    "{\"name\":\"Zamek \\\"Stary\\\" \\u0141\\u00f3d\\u017a\",\"city\":\"P\\u0142ock\",\"state\":\"maz\","
                    "\"country\":\"Polska\",\"extra\":{\"a\":[1,2,{\"b\":null}]},\"flag\":true},"
                    "\"geometry\":{\"type\":\"Point\",\"coordinates\":[19.68,52.54]}},"
                    "{\"type\":\"Feature\",\"properties\":{\"city\":\"X\"},\"geometry\":{\"coordinates\":[1,2]}}]}";
    am_place pl[4];
    int n = am_search_parse(j, (long)strlen(j), pl, 4);
    T_EQ_INT(n, 2);
    T_ASSERT(strcmp(pl[0].name, "Zamek \"Stary\" \xc5\x81\xc3\xb3" "d\xc5\xba") == 0);
    T_ASSERT(strcmp(pl[0].detail, "P\xc5\x82ock, maz") == 0);
    T_EQ_INT(pl[0].has_ext, 0);
    T_ASSERT(strcmp(pl[1].name, "X") == 0);   /* no name: the city stands in */
    T_ASSERT(fabs(pl[1].lat - 2) < 1e-9);
}

void test_search_parse_bad(void)
{
    am_place pl[4];
    T_EQ_INT(am_search_parse("<html>", 6, pl, 4), -1);
    T_EQ_INT(am_search_parse("{\"features\":[{\"properties\":{\"name\":\"a\"", 38, pl, 4), -1);
    T_EQ_INT(am_search_parse("{\"type\":\"FeatureCollection\",\"features\":[]}", 42, pl, 4), 0);
}

void test_search_zoom_and_distance(void)
{
    am_place p;
    char b[32];
    memset(&p, 0, sizeof p);
    T_EQ_INT(am_search_zoom(&p, 600, 400), 16);
    p.has_ext = 1; p.south = 49.97; p.north = 50.13; p.west = 19.79; p.east = 20.22;   /* Kraków */
    T_ASSERT(am_search_zoom(&p, 600, 400) >= 10 && am_search_zoom(&p, 600, 400) <= 11);
    am_format_distance(850.4, b, sizeof b);  T_ASSERT(strcmp(b, "850 m") == 0);
    am_format_distance(12400, b, sizeof b);  T_ASSERT(strcmp(b, "12.4 km") == 0);
    am_format_distance(1234000, b, sizeof b); T_ASSERT(strcmp(b, "1234 km") == 0);
}
