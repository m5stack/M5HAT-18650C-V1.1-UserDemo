#include "model/model.h"
#include <math.h>

const unsigned trace_ms[WINDOWS] = {100, 500, 2500, 15000, 60000};

void history_push(Model *m, Sample point, uint32_t now)
{
    float values[] = {point.ma, point.volts, point.watts};
    for (int i = 0; i < WINDOWS; ++i) {
        Trace *t      = &m->traces[i];
        unsigned step = trace_ms[i];
        if (!t->count && !point.valid) continue;
        unsigned skipped = (now - t->start) / step;
        int limit        = i == 0 ? 100 : HISTORY;
        if (!t->count || skipped >= (unsigned)limit) {
            t->start     = now;
            t->count     = 1;
            t->head      = 0;
            t->points[0] = (Bucket){0};
        } else {
            for (unsigned n = 0; n < skipped; ++n) {
                t->start += step;
                t->head = (t->head + 1) % HISTORY;
                if (t->count < limit) t->count++;
                t->points[t->head] = (Bucket){0};
            }
        }
        ++t->revision;
        Bucket *b = &t->points[t->head];
        if (!point.valid) {
            b->gap = true;
            continue;
        }
        for (int k = 0; k < 3; k++) {
            if (!b->samples) b->low[k] = b->high[k] = values[k];
            b->low[k]  = fminf(b->low[k], values[k]);
            b->high[k] = fmaxf(b->high[k], values[k]);
            b->mean[k] += (values[k] - b->mean[k]) / (b->samples + 1);
        }
        ++b->samples;
    }
}
