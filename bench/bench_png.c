/* Host benchmark: decode the OSM test tiles N times. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "core/png.h"
#include "../tests/tutil.h"

int main(void)
{
    static const char *files[] = { "tests/data/osm_12_2287_1348.png", "tests/data/osm_16_36593_21579.png", "tests/data/osm_6_34_20.png" };
    int i, k, n = 200;
    clock_t t0 = clock();
    for (k = 0; k < 3; k++) {
        long len;
        uint8_t *d = t_read_file(files[k], &len);
        for (i = 0; i < n; i++) { am_png p; if (am_png_decode(d, len, &p)) return 1; am_png_free(&p); }
        free(d);
    }
    printf("png decode: %.3f ms per tile\n", (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC / (3 * n));
    return 0;
}
