/* See jackroom.h. GPL-2.0-or-later. */
#include "jackroom.h"

#include <math.h>

#include <algorithm>
#include <map>
#include <vector>

#include "jackart.h"
#include "jacktrace.h"

int jackroom_orbits = 300;

int jackroom_marks(const uint8_t *picture, const uint8_t *pal, const uint32_t *masks, const jack_mark **m)
{
    static std::map<uint64_t, std::vector<jack_mark>> known;    /* traced once for each picture */
    uint64_t h = 14695981039346656037ull;

    if (const std::vector<jack_mark> *drawn = jackart(picture)) { *m = drawn->data(); return (int)drawn->size(); }
    for (int i = 0; i < 320 * 200; i++) h = (h ^ picture[i] ^ (uint64_t)masks[i] << 8) * 1099511628211ull;
    const auto [it, fresh] = known.try_emplace(h);
    std::vector<jack_mark> &o = it->second;
    if (fresh) {
        float left = (float)jackroom_orbits;

        for (const jack_chain &c : jacktrace(picture, pal, masks)) {
            float want = 0.0f;                                  /* a stroke: an orbit for each 0.45 of the clock's picture */

            for (const jack_stroke &s : c.s) want += std::max(1.0f, hypotf((s.x2 - s.x1) / 160.0f * 1.3f, (s.y2 - s.y1) / 100.0f * 0.975f) / 0.45f);
            if (want > left) continue;
            left -= want;
            for (const jack_stroke &s : c.s) o.push_back({ false, s.x1, s.y1, s.x2, s.y2 });
        }
    }
    *m = o.data();
    return (int)o.size();
}
