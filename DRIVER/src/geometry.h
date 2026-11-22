/*
 * geometry.h
 *
 *  Created on: Nov 28, 2026
 *      Author: trwgQ26xxx
 *
 * Page geometry of the Panasonic KX-FLM651/653.
 */
#ifndef KXFLM_GEOMETRY_H
#define KXFLM_GEOMETRY_H

typedef struct {
    const char *name;
    int code;            /* ESC&l#A */
    int pts_w, pts_h;    /* sheet size in points (to match the raster header) */
    int sheet_w, sheet_h;/* sheet size in pixels at 600 dpi */
    int mx, my;          /* margins at 600 dpi */
    int L600, E600;      /* ESC&a#L, ESC&l#E at 600 dpi */
    int L300, E300;      /* ESC&a#L, ESC&l#E at 300 dpi */
} kx_paper_t;

typedef struct {
    const kx_paper_t *paper;
    int width, height;   /* printable area in pixels (ESC*r#S, ESC*r#T) */
    int L, E;
} kx_geometry_t;

/* Returns the paper matching the size in points (tolerance 4 pt) or NULL. */
const kx_paper_t *kx_find_paper(int pts_w, int pts_h);

/* Paper by name (A4, Letter, Legal, COM10, DL) or NULL. */
const kx_paper_t *kx_paper_by_name(const char *name);

/* Fills g; returns 0 or -1 (bad dpi). */
int kx_geometry(const kx_paper_t *p, int dpi, kx_geometry_t *g);

#endif
