/* sparkline.c - historia pomiarow i wykres ASCII (opis: sparkline.h) */
#include "sparkline.h"
#include <string.h>

static const char SPARK_LEVELS[] = " .:-=+*#";
#define SPARK_N ((int)sizeof(SPARK_LEVELS) - 1)

void hist_clear(struct hist *h)
{
    memset(h, 0, sizeof(*h));
}

void hist_push(struct hist *h, float value)
{
    h->v[h->head] = value;
    h->head = (h->head + 1) % HIST_MAX;
    if (h->count < HIST_MAX) h->count++;
}

int hist_last(const struct hist *h, float *out, int max)
{
    int n, i, start;
    if (max <= 0) return 0;
    n = h->count < max ? h->count : max;
    start = (h->head - n + HIST_MAX) % HIST_MAX;
    for (i = 0; i < n; i++) out[i] = h->v[(start + i) % HIST_MAX];
    return n;
}

int sparkline(const float *v, int n, float lo, float hi, char *out)
{
    int i, k;
    float span = hi - lo;
    for (i = 0; i < n; i++) {
        if (span <= 0.0f) k = SPARK_N / 2;
        else k = (int)((v[i] - lo) / span * (float)(SPARK_N - 1) + 0.5f);
        if (k < 0) k = 0;
        if (k > SPARK_N - 1) k = SPARK_N - 1;
        out[i] = SPARK_LEVELS[k];
    }
    out[n] = '\0';
    return n;
}
