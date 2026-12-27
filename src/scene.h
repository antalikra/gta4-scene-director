// A scene is a text file: what stands where, what happens at which second, where the camera is. The format is described in SCENES.md.
// This file only reads it and names the line of every mistake; stage.h plays it.
#pragma once
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "camera.h"

struct Thing {                                   // a car or a person of the scene
    std::string name, model; bool car = false;
    float f = 0, r = 0, heading = 0;             // metres along the road and to its right; degrees from the road's direction
    int colour = -1, inCar = -1;                 // inCar: this person drives that car
    bool ejects = false;                         // the driver flies out through the windscreen in a crash
    unsigned id = 0;                             // the game's handle while the scene plays
};
struct Act {                                     // something that happens at a second of the film
    float t = 0; std::string what; int who = -1, other = -1;
    float to[3] = {}, from[3] = {}, n = 0, gap = 10, last = 1e9f; bool done = false;
};
struct Shot : Key { int eyeOn = -1; };           // eyeOn: the camera moves along with this object
struct Scene {
    std::string name; float length = 0, preroll = 1.2f, traffic = 0, people = 0; int weather = 1, hour = 15, minute = 0;
    bool hasStage = false; float stage[4] = {};
    std::vector<Thing> things; std::vector<Act> acts; std::vector<Shot> shots;
};

struct Reader {
    Scene& s; std::string error; int line = 0;
    std::vector<std::string> pos; std::map<std::string, std::string> opt;  // words and key=value pairs of the current line

    bool fail(const std::string& why) { if (error.empty()) error = s.name + ".txt line " + std::to_string(line) + ": " + why; return false; }
    bool number(const std::string& w, float& out) {
        char* end; const float v = strtof(w.c_str(), &end);
        if (w.empty() || *end || !(v > -1e6f && v < 1e6f)) return fail("\"" + w + "\" is not a number");
        out = v; return true;
    }
    bool get(const char* key, float& out) { const auto i = opt.find(key); return i == opt.end() || number(i->second, out); }
    bool list(const std::string& w, float* out, int least, int most) {   // "1,2.5,-3"
        std::stringstream ss(w); std::string part; int n = 0;
        while (std::getline(ss, part, ',')) { if (n == most) return fail("too many numbers in \"" + w + "\""); if (!number(part, out[n++])) return false; }
        return n >= least || fail("\"" + w + "\" needs " + std::to_string(least) + " numbers separated by commas");
    }
    bool get(const char* key, float* out, int least, int most) { const auto i = opt.find(key); return i == opt.end() || list(i->second, out, least, most); }
    bool known(std::initializer_list<const char*> keys) {                // a mistyped option must not be ignored silently
        for (const auto& o : opt) { bool ok = false; for (const char* k : keys) ok = ok || o.first == k; if (!ok) return fail("unknown option \"" + o.first + "\""); }
        return true;
    }
    int find(const std::string& name) { for (size_t i = 0; i < s.things.size(); ++i) if (s.things[i].name == name) return (int)i; return -1; }
    bool who(const std::string& name, int& out) { out = find(name); return out >= 0 || fail("no car or person called \"" + name + "\" above this line"); }
    bool weather(const std::string& w, int& out) {
        static const char* const names[] = {"extrasunny", "sunny", "windy", "cloudy", "rain", "drizzle", "fog", "storm"};
        for (int i = 0; i < 8; ++i) if (w == names[i]) { out = i; return true; }
        return fail("unknown weather \"" + w + "\" (extrasunny, sunny, windy, cloudy, rain, drizzle, fog, storm)");
    }
    bool clock(const std::string& w, int& h, int& m) {
        char tail; return (sscanf(w.c_str(), "%d:%d%c", &h, &m, &tail) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) || fail("time is written like 17:30");
    }

    bool head() {
        if (!known({"length", "preroll", "weather", "time", "traffic", "people"})) return false;
        if (!get("length", s.length) || !get("preroll", s.preroll) || !get("traffic", s.traffic) || !get("people", s.people)) return false;
        if (opt.count("weather") && !weather(opt["weather"], s.weather)) return false;
        if (opt.count("time") && !clock(opt["time"], s.hour, s.minute)) return false;
        if (s.length < 0.5f || s.length > 120) return fail("length must be 0.5 to 120 seconds");
        return (s.preroll >= 0.5f && s.preroll <= 60) || fail("preroll must be 0.5 to 60 seconds");
    }
    bool thing(bool car) {
        if (!known(car ? std::initializer_list<const char*>{"at", "heading", "model", "colour", "driver", "ejects"} : std::initializer_list<const char*>{"at", "heading", "model"})) return false;
        if (pos.size() != 2) return fail(pos[0] + " needs one name");
        if (find(pos[1]) >= 0) return fail("the name \"" + pos[1] + "\" is used twice");
        if (s.things.size() >= 60) return fail("more than 60 cars and people");
        Thing t; t.name = pos[1]; t.car = car; t.model = opt.count("model") ? opt["model"] : car ? "admiral" : "m_y_business_01";
        float at[2] = {}, c = -1; if (!opt.count("at")) return fail("at=forward,right is missing");
        if (!get("at", at, 2, 2) || !get("heading", t.heading) || !get("colour", c)) return false;
        t.f = at[0]; t.r = at[1]; t.colour = (int)c; t.ejects = opt["ejects"] == "yes";
        s.things.push_back(t);
        if (car && (opt["driver"] != "no")) {                            // the driver can be named too: "red.driver"
            Thing d; d.name = t.name + ".driver"; d.model = opt["driver"].empty() || opt["driver"] == "yes" ? "m_y_business_01" : opt["driver"];
            d.inCar = (int)s.things.size() - 1; s.things.push_back(d);
        }
        return true;
    }
    // "3,0,1.5" = a point of the stage; "@red" or "@red:-6,2,1.5" = an object, or a point beside it
    bool point(const std::string& w, float* v, int& on) {
        on = -1; if (w.empty() || w[0] != '@') return list(w, v, 3, 3);
        const size_t c = w.find(':');
        return who(w.substr(1, c == std::string::npos ? c : c - 1), on) && (c == std::string::npos || list(w.substr(c + 1), v, 3, 3));
    }
    bool camera() {
        Shot k{}; k.look = -1; k.v[6] = 45;
        if (pos.size() != 2) return fail("write: camera <second> eye=... look=... fov=...");
        if (!known({"eye", "look", "fov"}) || !number(pos[1], k.t) || !get("fov", k.v[6])) return false;
        if (!opt.count("eye") || !opt.count("look")) return fail("camera needs eye= and look=");
        if (!point(opt["eye"], k.v, k.eyeOn) || !point(opt["look"], k.v + 3, k.look)) return false;
        if (k.v[6] < 5 || k.v[6] > 120) return fail("fov must be 5 to 120");
        if (!s.shots.empty() && k.t <= s.shots.back().t) return fail("camera lines must go forward in time");
        s.shots.push_back(k); return true;
    }
    bool act() {
        Act a; if (!number(pos[0], a.t)) { error.clear(); return fail("unknown word \"" + pos[0] + "\""); }
        if (pos.size() < 2) return fail("what happens at this second?");
        a.what = pos[1]; const std::string arg = pos.size() > 2 ? pos[2] : "", more = pos.size() > 3 ? pos[3] : "";
        const auto car = [&] { return who(arg, a.who) && (s.things[a.who].car || fail("\"" + arg + "\" is not a car")); };
        const auto man = [&] { return who(arg, a.who) && (!s.things[a.who].car || fail("\"" + arg + "\" is not a person")); };
        const std::string& w = a.what; bool ok = false;
        if (w == "drive") { ok = known({"gap", "for"}) && car() && number(more, a.n) && get("gap", a.gap) && get("for", a.last); a.last = a.last < 1e8f ? a.t + a.last : a.last; }
        else if (w == "release" || w == "lights") ok = known({}) && car();
        else if (w == "explode") { ok = known({}) && car(); int n = 1; for (const Act& b : s.acts) n += b.what == w; if (ok && n > 9) ok = fail("ten exploding cars unlock a Steam achievement, so nine are the limit"); }
        else if (w == "door") ok = known({}) && car() && (more.empty() || number(more, a.n));
        else if (w == "wander") { ok = known({"speed"}) && who(arg, a.who); a.n = 14; ok = ok && get("speed", a.n); }
        else if (w == "stand" || w == "ragdoll") ok = known({}) && man();
        else if (w == "push") { a.to[2] = 0.4f; a.n = 0.3f; ok = known({"force", "height"}) && man() && (opt.count("force") || fail("push needs force=forward,right")) && get("force", a.to, 2, 3) && get("height", a.n); }
        else if (w == "walk" || w == "run") ok = known({"to"}) && man() && (opt.count("to") || fail("to=forward,right is missing")) && get("to", a.to, 2, 2);
        else if (w == "flee") ok = known({"from"}) && man() && (opt.count("from") || fail("from=<name> is missing")) && who(opt["from"], a.other) && (!s.things[a.other].car || fail("people flee from a person, not from a car"));
        else if (w == "explosion") { a.n = 4; ok = known({"at", "size"}) && (opt.count("at") || fail("at=forward,right,up is missing")) && get("at", a.to, 3, 3) && get("size", a.n); }
        else if (w == "shoot") { a.n = 50; ok = known({"from", "to", "damage"}) && ((opt.count("from") && opt.count("to")) || fail("shoot needs from= and to=")) && get("from", a.from, 3, 3) && get("to", a.to, 3, 3) && get("damage", a.n); }
        else if (w == "slow") ok = known({}) && number(arg, a.n) && ((a.n >= 0.005f && a.n <= 1) || fail("slow goes from 0.005 to 1 (1 = real speed)"));
        else if (w == "weather") { int k = 0; ok = known({}) && weather(arg, k); a.n = (float)k; }
        else if (w == "time") { int h = 0, m = 0; ok = known({}) && clock(arg, h, m); a.n = (float)(h * 60 + m); }
        else return fail("unknown action \"" + w + "\"");
        if (ok) s.acts.push_back(a);
        return ok;
    }
    bool take(const std::string& text) {
        pos.clear(); opt.clear(); std::stringstream ss(text.substr(0, text.find('#'))); std::string w;
        while (ss >> w) {
            for (char& c : w) c = (char)tolower((unsigned char)c);
            const size_t e = w.find('='); if (e == std::string::npos) pos.push_back(w); else opt[w.substr(0, e)] = w.substr(e + 1);
        }
        if (pos.empty()) return opt.empty() || fail("the line starts with an option");
        const std::string& k = pos[0];
        if (k == "scene") return head();
        if (k == "stage") { s.hasStage = true; for (int i = 0; i < 4; ++i) if (pos.size() != 5 || !number(pos[i + 1], s.stage[i])) return fail("write: stage x y z heading"); return true; }
        if (k == "car" || k == "ped") return thing(k == "car");
        return k == "camera" ? camera() : act();
    }
    bool read(const std::string& file) {
        std::ifstream in(file); if (!in) return fail("cannot open " + file);
        for (std::string text; std::getline(in, text);) { ++line; if (!take(text)) return false; }
        if (s.length <= 0) return fail("the line \"scene length=...\" is missing");
        if (s.shots.empty()) return fail("there is no camera line");
        return true;
    }
};
