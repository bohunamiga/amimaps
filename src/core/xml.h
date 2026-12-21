/* Minimal XML tokenizer for GPX: no allocation, tokens point into the input buffer. */
#ifndef AM_XML_H
#define AM_XML_H

typedef enum { AM_XML_OPEN, AM_XML_CLOSE, AM_XML_EMPTY, AM_XML_TEXT, AM_XML_OTHER, AM_XML_END, AM_XML_ERROR } am_xml_kind;

typedef struct { const char *p, *end; int depth; int failed; } am_xml;

typedef struct {
    am_xml_kind kind;
    const char *start, *stop;   /* the whole token, for verbatim copies */
    const char *name;           /* tag name incl. prefix (OPEN/CLOSE/EMPTY) */
    int name_len;
    const char *attrs;          /* text after the name up to '>' or '/>' */
    int attrs_len;
} am_xml_tok;

void am_xml_init(am_xml *x, const char *buf, long len);   /* skips a UTF-8 BOM */
am_xml_kind am_xml_next(am_xml *x, am_xml_tok *t);        /* OTHER = comment, PI, CDATA, doctype */
int am_xml_attr(const am_xml_tok *t, const char *name, char *out, int max); /* unescaped length, -1 absent */
int am_xml_unescape(const char *s, int n, char *out, int max);              /* returns length written */
int am_xml_local_is(const am_xml_tok *t, const char *local);                /* name without prefix */
#endif
