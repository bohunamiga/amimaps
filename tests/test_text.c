#include "t.h"
#include "core/text.h"

void test_text_latin2_roundtrip(void)
{
    char a[64], u[64];
    T_EQ_INT(am_text_from_utf8("\xc5\x81\xc3\xb3" "d\xc5\xba", a, sizeof a, AM_CS_LATIN2), 4);
    T_EQ_MEM(a, "\xa3\xf3" "d\xbc", 5);
    T_EQ_INT(am_text_to_utf8(a, u, sizeof u, AM_CS_LATIN2), 7);
    T_ASSERT(strcmp(u, "\xc5\x81\xc3\xb3" "d\xc5\xba") == 0);
}

void test_text_latin1_and_unknown(void)
{
    char a[64], u[64];
    am_text_from_utf8("caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80!", a, sizeof a, AM_CS_LATIN1);
    T_ASSERT(strcmp(a, "caf\xe9 ? ?!") == 0);
    am_text_to_utf8("\xe9", u, sizeof u, AM_CS_LATIN1);
    T_ASSERT(strcmp(u, "\xc3\xa9") == 0);
}

void test_text_utf8_cut_on_boundary(void)
{
    char u[6];
    /* 3 x "ł" = 6 bytes, plus NUL does not fit: only whole characters are kept */
    T_EQ_INT(am_text_to_utf8("\xb3\xb3\xb3", u, sizeof u, AM_CS_LATIN2), 4);
    T_ASSERT(strcmp(u, "\xc5\x82\xc5\x82") == 0);
}
