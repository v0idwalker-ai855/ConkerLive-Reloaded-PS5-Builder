#ifdef XBE_CONSOLE
// The buttons of the player's controller, drawn from their shapes: distances to lines and circles, sixteen samples a pixel.
#include "console/icons.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "console/console.h"

namespace console {

namespace {

struct Known {
    uint64_t hash;
    int button;  // of the game, in the order of console.h
};
constexpr Known kKnown[] = {{0xe3d32a018bbcb19cull, 0}, {0xb32fa2e53f42f6d2ull, 1}, {0x752dc00ea7253fe1ull, 2},
                            {0x556d86546aeb7425ull, 3}, {0x8c6ee07d78b38041ull, 6}, {0x8d3d91a23f75ae2aull, 7}};

struct P {
    float x, y;
};
float Line(P p, P a, P b) {
    const float dx = b.x - a.x, dy = b.y - a.y, t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(p.x - a.x - dx * t, p.y - a.y - dy * t);
}
float Path(P p, std::initializer_list<P> points) {
    float d = 1e9f;
    for (const P* a = points.begin(); a + 1 < points.end(); a++) d = std::min(d, Line(p, a[0], a[1]));
    return d;
}
// a letter in a box of 1 by 1.6, its strokes' middle
float Letter(P p, char c) {
    switch (c) {
        case 'L': return Path(p, {{0, 0}, {0, 1.6f}, {0.9f, 1.6f}});
        case 'R': return std::min(Path(p, {{0, 1.6f}, {0, 0}, {0.6f, 0}, {0.88f, 0.14f}, {0.95f, 0.42f}, {0.88f, 0.7f}, {0.6f, 0.84f}, {0, 0.84f}}), Path(p, {{0.5f, 0.84f}, {0.98f, 1.6f}}));
        case '1': return Path(p, {{0.15f, 0.32f}, {0.55f, 0}, {0.55f, 1.6f}});
        case '2': return Path(p, {{0.04f, 0.4f}, {0.14f, 0.12f}, {0.46f, 0}, {0.8f, 0.12f}, {0.92f, 0.42f}, {0.8f, 0.76f}, {0, 1.6f}, {0.96f, 1.6f}});
        default: return std::min(Path(p, {{0.04f, 0.16f}, {0.4f, 0}, {0.78f, 0.1f}, {0.88f, 0.4f}, {0.74f, 0.68f}, {0.4f, 0.76f}}), Path(p, {{0.4f, 0.76f}, {0.8f, 0.86f}, {0.95f, 1.18f}, {0.8f, 1.5f}, {0.4f, 1.6f}, {0, 1.44f}}));
    }
}

}  // namespace

int IconOf(uint64_t hash) {
    for (const Known& k : kKnown)
        if (k.hash == hash) return k.button;
    return -1;
}

uint32_t DrawIcon(int icon, std::vector<uint8_t>& px) {
    constexpr int kSide = 128, kSamples = 4;
    px.assign(kSide * kSide * 4, 0);
    constexpr float kInk[4][3] = {{124, 176, 255}, {255, 92, 92}, {240, 146, 208}, {84, 222, 178}};
    constexpr const char* kNames[] = {"R1", "L1", "L2", "R2", "", "", "L3", "R3"};
    for (int y = 0; y < kSide; y++)
        for (int x = 0; x < kSide; x++) {
            float sum[4] = {};
            for (int s = 0; s < kSamples * kSamples; s++) {
                const P p{(float(x) + (float(s % kSamples) + 0.5f) / kSamples) / kSide * 2 - 1, (float(y) + (float(s / kSamples) + 0.5f) / kSamples) / kSide * 2 - 1};
                float body, mark = 1e9f, thick = 0.075f;  // below 0 is inside
                const float* ink = nullptr;
                constexpr float kWhite[3] = {244, 244, 248};
                if (icon < 4) {
                    body = std::hypot(p.x, p.y) - 0.94f;
                    ink = kInk[icon];
                    if (icon == 0) mark = std::min(Line(p, {-0.42f, -0.42f}, {0.42f, 0.42f}), Line(p, {0.42f, -0.42f}, {-0.42f, 0.42f}));
                    else if (icon == 1) mark = std::fabs(std::hypot(p.x, p.y) - 0.48f);
                    else if (icon == 2) mark = Path(p, {{-0.41f, -0.41f}, {0.41f, -0.41f}, {0.41f, 0.41f}, {-0.41f, 0.41f}, {-0.41f, -0.41f}});
                    else mark = Path(p, {{0, -0.54f}, {0.52f, 0.34f}, {-0.52f, 0.34f}, {0, -0.54f}});
                } else {
                    const float r = 0.3f, qx = std::fabs(p.x) - (0.94f - r), qy = std::fabs(p.y) - (0.7f - r);
                    body = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
                    ink = kWhite;
                    if (icon == 8) mark = std::min({Line(p, {-0.4f, -0.26f}, {0.4f, -0.26f}), Line(p, {-0.4f, 0}, {0.4f, 0}), Line(p, {-0.4f, 0.26f}, {0.4f, 0.26f})});
                    else if (icon == 9) mark = Path(p, {{-0.5f, -0.3f}, {0.5f, -0.3f}, {0.5f, 0.3f}, {-0.5f, 0.3f}, {-0.5f, -0.3f}});
                    else {
                        const char* n = kNames[icon - 4];
                        const float k = 0.5f;
                        mark = std::min(Letter({(p.x + 0.58f) / k, (p.y + 0.4f) / k}, n[0]), Letter({(p.x - 0.1f) / k, (p.y + 0.4f) / k}, n[1])) * k;
                    }
                }
                if (body > 0) continue;
                float c[3];
                const float light = 1.0f - (p.y + 1) * 0.28f;  // lit from above
                const float base[3] = {52, 54, 66}, rim[3] = {150, 154, 172};
                const float edge = std::clamp((body + 0.07f) / 0.02f, 0.0f, 1.0f);
                for (int i = 0; i < 3; i++) c[i] = base[i] * light * (1 - edge) + rim[i] * light * edge;
                if (mark < thick) std::copy_n(ink, 3, c);
                for (int i = 0; i < 3; i++) sum[i] += c[i];
                sum[3] += 1;
            }
            uint8_t* o = &px[size_t(y * kSide + x) * 4];
            const float n = std::max(sum[3], 1.0f);
            o[0] = uint8_t(sum[2] / n), o[1] = uint8_t(sum[1] / n), o[2] = uint8_t(sum[0] / n), o[3] = uint8_t(sum[3] * 255 / (kSamples * kSamples));
            if (sum[3] == 0) o[0] = 90, o[1] = 80, o[2] = 78;  // what a filter mixes in at the edge
        }
    return kSide;
}

}  // namespace console
#endif
