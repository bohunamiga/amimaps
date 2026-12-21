#include "t.h"
#include "core/xml.h"

static am_xml_kind next(am_xml *x, am_xml_tok *t) { return am_xml_next(x, t); }

void test_xml_tokens(void)
{
    static const char doc[] = "<?xml version=\"1.0\"?><a x=\"1\"><!-- c --><b/>hi<![CDATA[<z>]]></a>";
    am_xml x;
    am_xml_tok t;
    am_xml_init(&x, doc, sizeof doc - 1);
    T_EQ_INT(next(&x, &t), AM_XML_OTHER);
    T_EQ_INT(next(&x, &t), AM_XML_OPEN);
    T_EQ_INT(t.name_len, 1);
    T_ASSERT(t.name[0] == 'a');
    T_EQ_INT(x.depth, 1);
    T_EQ_INT(next(&x, &t), AM_XML_OTHER);
    T_EQ_INT(next(&x, &t), AM_XML_EMPTY);
    T_ASSERT(t.name[0] == 'b');
    T_EQ_INT(x.depth, 1);
    T_EQ_INT(next(&x, &t), AM_XML_TEXT);
    T_EQ_INT(t.stop - t.start, 2);
    T_EQ_INT(next(&x, &t), AM_XML_OTHER);   /* CDATA */
    T_EQ_INT(t.stop - t.start, 15);
    T_EQ_INT(next(&x, &t), AM_XML_CLOSE);
    T_EQ_INT(x.depth, 0);
    T_EQ_INT(next(&x, &t), AM_XML_END);
}

void test_xml_attr_quotes(void)
{
    static const char doc[] = "<p lat='52.5' lon=\"21&amp;x\" n='&#65;&#x42;&lt;'/>";
    am_xml x;
    am_xml_tok t;
    char v[32];
    am_xml_init(&x, doc, sizeof doc - 1);
    T_EQ_INT(am_xml_next(&x, &t), AM_XML_EMPTY);
    T_EQ_INT(am_xml_attr(&t, "lat", v, sizeof v), 4);
    T_ASSERT(strcmp(v, "52.5") == 0);
    T_EQ_INT(am_xml_attr(&t, "lon", v, sizeof v), 4);
    T_ASSERT(strcmp(v, "21&x") == 0);
    T_EQ_INT(am_xml_attr(&t, "n", v, sizeof v), 3);
    T_ASSERT(strcmp(v, "AB<") == 0);
    T_EQ_INT(am_xml_attr(&t, "la", v, sizeof v), -1);
    T_EQ_INT(am_xml_attr(&t, "ele", v, sizeof v), -1);
}

void test_xml_bom_prefix(void)
{
    static const char doc[] = "\xEF\xBB\xBF<gpxtpx:hr>140</gpxtpx:hr>";
    am_xml x;
    am_xml_tok t;
    am_xml_init(&x, doc, sizeof doc - 1);
    T_EQ_INT(am_xml_next(&x, &t), AM_XML_OPEN);
    T_ASSERT(am_xml_local_is(&t, "hr"));
    T_ASSERT(!am_xml_local_is(&t, "h"));
    T_ASSERT(!am_xml_local_is(&t, "gpxtpx"));
}

void test_xml_truncated(void)
{
    static const char doc[] = "<a><b lat=\"1";
    am_xml x;
    am_xml_tok t;
    am_xml_init(&x, doc, sizeof doc - 1);
    T_EQ_INT(am_xml_next(&x, &t), AM_XML_OPEN);
    T_EQ_INT(am_xml_next(&x, &t), AM_XML_ERROR);
    T_EQ_INT(am_xml_next(&x, &t), AM_XML_ERROR);
    am_xml_init(&x, "<!-- open", 9);
    T_EQ_INT(am_xml_next(&x, &t), AM_XML_ERROR);
}
