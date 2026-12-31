/*
 * A figure's faces from the engine's points straight to jackseen.cpp. The engine (renderer.cpp) copies each into a
 * table first and sends it on from there; here most are known to look away before anything is copied, and those of a
 * figure that is hidden as a whole aren't read at all. The same faces, in the same order. GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include "jackseen.h"

/* data.h: how they lie in the flash. Returns how many are before the eye, 0 for a figure that is hidden */
int JACK_HOT lean_faces(const sBody *b)
{
    const float (*const points)[3] = (const float (*)[3])renderPointList;
    const u8 *p = &b->m_primitives[0];
    int n = 0;

    if (jack_hidden(points, (int)b->m_vertices.size(), (float)(p[0] | p[1] << 8) * (float)cameraFovX)) return 0;
    p += 2;
    for (size_t left = b->m_primitives.size(); left; left--) {
        const int type = p[0] >> 5, corners = p[0] & 31, color = p[1], material = p[2];
        const u8 *at = p + 3;
        const float *q = points[at[0]];

        p = at + corners;
        if (type == primTypeEnum_Poly) { n += jack_face(points, at, corners, color, material); continue; }
        if (type == primTypeEnum_Line) {
            const float *r = points[at[1]], line[6] = { q[0], q[1], q[2], r[0], r[1], r[2] };

            if (q[2] <= 100.0f || r[2] <= 100.0f) continue;
            jack_line(line, color);
            n++;
            continue;
        }
        float size = type == primTypeEnum_BigPoint ? 1.0f : 0.3f;       /* a ball, or a point */
        if (type == primTypeEnum_Sphere) { size = (float)(p[0] | p[1] << 8); p += 2; }
        if (type == primTypeEnum_Zixel) size = 20.0f;
        if (q[2] <= 100.0f) continue;
        if (type == primTypeEnum_Sphere || type == primTypeEnum_Zixel) size = size * (float)cameraFovX / (q[2] + (float)cameraPerspective);
        jack_ball(q, color, material, size);
        n++;
    }
    return n;
}
