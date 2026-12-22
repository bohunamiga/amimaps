/* GPX text is UTF-8; the Amiga shows and types an 8-bit character set (Latin-1, or Latin-2 for Polish). */
#ifndef AM_TEXT_H
#define AM_TEXT_H
enum { AM_CS_LATIN1, AM_CS_LATIN2 };
/* Both return the bytes written (without the NUL) and always terminate; they cut only between
   whole characters. Characters the target cannot hold become '?'. */
int am_text_from_utf8(const char *in, char *out, int max, int cs);
int am_text_to_utf8(const char *in, char *out, int max, int cs);
#endif
