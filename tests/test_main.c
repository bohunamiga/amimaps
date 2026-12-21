#include "t.h"

int t_failed_asserts;
static int passed, failed;

void t_run(const char *name, void (*fn)(void))
{
    int before = t_failed_asserts;
    fn();
    if (t_failed_asserts == before) passed++;
    else { failed++; printf("FAIL %s\n", name); }
}

int main(void)
{
#include "tests.inc"
    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
