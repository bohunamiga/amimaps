#include "t.h"
#include "core/version.h"

void test_user_agent(void)
{
    const char *prefix = "AmiMaps/" AM_VERSION " ";
    T_ASSERT(strncmp(AM_USER_AGENT, prefix, strlen(prefix)) == 0);
}
