#include <libraries/locale.h>
#include <proto/exec.h>
#include <proto/locale.h>
#include "amiga/strings.h"

struct LocaleBase *LocaleBase;
static struct Catalog *cat;

static const char *const en[MSG_COUNT] = {
#define X(id, s) s,
    AM_STRINGS
#undef X
};

void am_locale_open(const char *language)
{
    LocaleBase = (struct LocaleBase *)OpenLibrary((CONST_STRPTR)"locale.library", 38);
    if (!LocaleBase) return;
    cat = OpenCatalog(NULL, (CONST_STRPTR)"AmiMaps.catalog", OC_BuiltInLanguage, (ULONG)"english",
                      language ? OC_Language : TAG_IGNORE, (ULONG)language, TAG_DONE);
}

void am_locale_close(void)
{
    if (LocaleBase) {
        CloseCatalog(cat);   /* NULL is fine */
        CloseLibrary((struct Library *)LocaleBase);
    }
    cat = NULL;
    LocaleBase = NULL;
}

const char *T(int id)
{
    if (id < 0 || id >= MSG_COUNT) return "";
    if (!cat) return en[id];
    return (const char *)GetCatalogStr(cat, id, (CONST_STRPTR)en[id]);
}
