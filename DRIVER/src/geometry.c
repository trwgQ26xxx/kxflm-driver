/*
 * geometry.c
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 */

#include "geometry.h"

#include <stdlib.h>
#include <string.h>

static const kx_paper_t papers[] = {
    {"A4",     26, 595, 842,  4960, 7014,  96, 131,  96, 131, 56, 74},
    {"Letter",  1, 612, 792,  5100, 6600, 118, 132, 112, 132, 60, 66},
    {"Legal",   2, 612, 1008, 5100, 8400, 118, 120, 112, 120, 60, 68},
    {"COM10",  81, 297, 684,  2474, 5700, 101, 130, 104, 130, 56, 65},
    {"DL",     90, 312, 624,  2598, 5196,  99, 118,  96, 118, 56, 67},
};

const kx_paper_t *kx_find_paper(int pts_w, int pts_h)
{
    for (size_t i = 0; i < sizeof papers / sizeof papers[0]; i++)
        if (abs(papers[i].pts_w - pts_w) <= 4 && abs(papers[i].pts_h - pts_h) <= 4)
            return &papers[i];
    return NULL;
}

const kx_paper_t *kx_paper_by_name(const char *name)
{
    for (size_t i = 0; i < sizeof papers / sizeof papers[0]; i++)
        if (!strcmp(papers[i].name, name))
            return &papers[i];
    return NULL;
}

int kx_geometry(const kx_paper_t *p, int dpi, kx_geometry_t *g)
{
    g->paper = p;
    if (dpi == 600) {
        g->width = p->sheet_w - 2 * p->mx;
        g->height = p->sheet_h - 2 * p->my;
        g->L = p->L600;
        g->E = p->E600;
    } else if (dpi == 300) {
        g->L = p->L300;
        g->E = p->E300;
        if (p->code == 26) { /* A4: confirmed on hardware */
            g->width = 2368;
            g->height = 3360;
        } else { /* hypothesis as in geometry.py */
            g->width = (p->sheet_w / 2 - 2 * p->L300) / 32 * 32;
            g->height = p->sheet_h / 2 - 2 * p->E300;
        }
    } else {
        return -1;
    }
    return 0;
}
