#include <libraries/locale.h>
#include <proto/exec.h>
#include <proto/locale.h>
#include <string.h>
#include "amiga/strings.h"
#include "amiga/compat.h"
#include "core/text.h"

struct LocaleBase *LocaleBase;
static struct Catalog *cat;
static int codeset = AM_CS_LATIN1;

/* Languages whose Amiga fonts and keymaps use ISO-8859-2. */
static const char *const latin2_langs[] = { "polski", "czech", "magyar", "slovak", "slovensko", "hrvatski", 0 };

static void pick_codeset(const char *lang)
{
    int i;
    for (i = 0; lang && latin2_langs[i]; i++) if (!strcmp(lang, latin2_langs[i])) codeset = AM_CS_LATIN2;
}

int am_codeset(void) { return codeset; }

static const char *const en[MSG_COUNT] = {
#define X(id, s) s,
    AM_STRINGS
#undef X
};

void am_locale_open(const char *language)
{
    LocaleBase = (struct LocaleBase *)OpenLibrary((CONST_STRPTR)"locale.library", 38);
    if (!LocaleBase) return;
    if (language) pick_codeset(language);
    else {
        struct Locale *loc = OpenLocale(NULL);
        if (loc) { pick_codeset((const char *)loc->loc_PrefLanguages[0]); CloseLocale(loc); }
    }
    cat = OpenCatalog(NULL, (CONST_STRPTR)"AmiMaps.catalog", OC_BuiltInLanguage, AM_TAG("english"),
                      language ? OC_Language : TAG_IGNORE, AM_TAG(language), TAG_DONE);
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
