// Camera flights: a natural cubic spline through the keys of the scene, so speed and turn change evenly.
#pragma once
#include <cstring>
#include <vector>

struct Key { float t, v[7]; int look; };  // film second; eye and look (forward, right, up), field of view; look = object to look at or -1

struct Spline {
    std::vector<Key> k; std::vector<float> m;  // m = second derivative at each key, 7 numbers per key
    void make(const std::vector<Key>& keys) {
        k = keys; const int n = (int)k.size(); m.assign(n * 7, 0.f);
        std::vector<float> a(n), b(n);
        for (int c = 0; c < 7; ++c) {
            a.assign(n, 0.f); b.assign(n, 0.f);
            for (int i = 1; i < n - 1; ++i) {
                const float h0 = k[i].t - k[i - 1].t, h1 = k[i + 1].t - k[i].t, p = h0 * a[i - 1] + 2 * (h0 + h1);
                a[i] = -h1 / p;
                b[i] = (6 * ((k[i + 1].v[c] - k[i].v[c]) / h1 - (k[i].v[c] - k[i - 1].v[c]) / h0) - h0 * b[i - 1]) / p;
            }
            for (int i = n - 2; i > 0; --i) m[i * 7 + c] = a[i] * m[(i + 1) * 7 + c] + b[i];
        }
    }
    void at(float t, float* o) const {
        const int n = (int)k.size();
        if (n == 1 || t <= k[0].t) { memcpy(o, k[0].v, sizeof k[0].v); return; }
        if (t >= k[n - 1].t) { memcpy(o, k[n - 1].v, sizeof k[0].v); return; }
        int i = 0; while (i < n - 2 && t > k[i + 1].t) ++i;
        const float h = k[i + 1].t - k[i].t, b = (t - k[i].t) / h, a = 1 - b;
        for (int c = 0; c < 7; ++c)
            o[c] = a * k[i].v[c] + b * k[i + 1].v[c] + ((a * a * a - a) * m[i * 7 + c] + (b * b * b - b) * m[(i + 1) * 7 + c]) * h * h / 6;
    }
};
// Follows a moving object like a heavy camera head: no shake, no jumps, and no lag behind steady movement
// (critically damped spring on the difference of position and speed).
struct Follow {
    float x[3], v[3], was[3]; bool on;
    void to(const float* p) {
        if (!on) { memcpy(x, p, sizeof x); memcpy(was, p, sizeof was); memset(v, 0, sizeof v); on = true; return; }
        const float w = 6.f;
        for (int i = 0; i < 3; ++i) {
            const float speed = (p[i] - was[i]) * 60; was[i] = p[i];
            v[i] += ((p[i] - x[i] - v[i] / 60) * w * w + 2 * w * (speed - v[i])) / 60; x[i] += v[i] / 60;
        }
    }
};
