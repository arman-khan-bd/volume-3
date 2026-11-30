#include "../src/core/config.hpp"
#include "../src/core/types.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace v3;

static void test_rect_alignment_all_edges() {
    Rect scr{0, 0, 1920, 1080};

    Rect b = align_rect_to_edge(ScreenEdge::Bottom, 1920, 48, scr);
    assert(b.x == 0 && b.y == 1032 && b.width == 1920 && b.height == 48);

    Rect b_half = align_rect_to_edge(ScreenEdge::Bottom, 960, 60, scr);
    assert(b_half.x == 480 && b_half.y == 1020 && b_half.width == 960 && b_half.height == 60);

    Rect t = align_rect_to_edge(ScreenEdge::Top, 1000, 36, scr);
    assert(t.x == 460 && t.y == 0 && t.width == 1000 && t.height == 36);

    Rect l = align_rect_to_edge(ScreenEdge::Left, 40, 1080, scr);
    assert(l.x == 0 && l.y == 0 && l.width == 40 && l.height == 1080);

    Rect r = align_rect_to_edge(ScreenEdge::Right, 40, 540, scr);
    assert(r.x == 1880 && r.y == 270 && r.width == 40 && r.height == 540);
}

static void test_hit_testing() {
    Rect scr{0, 0, 1366, 768};
    ScrollZone z1;
    z1.id = "tb";
    z1.enabled = true;
    z1.rect = align_rect_to_edge(ScreenEdge::Bottom, 1366, 48, scr);

    ScrollZone z2;
    z2.id = "top_disabled";
    z2.enabled = false;
    z2.rect = align_rect_to_edge(ScreenEdge::Top, 1366, 36, scr);

    std::vector<ScrollZone> zones{z1, z2};
    assert(hit_test(zones, 600, 740) != nullptr);
    assert(hit_test(zones, 600, 740)->id == "tb");
    assert(hit_test(zones, 600, 500) == nullptr);
    assert(hit_test(zones, 600, 10) == nullptr);
}

static void test_volume_math_and_limits() {
    float v1 = calculate_step_volume(0.50f, 4, true, false, 1.0f);
    assert(std::fabs(v1 - 0.54f) < 0.001f);

    float v_inv = calculate_step_volume(0.50f, 5, true, true, 1.0f);
    assert(std::fabs(v_inv - 0.45f) < 0.001f);

    // Soft-start caps sudden step to 0.08
    float limited = apply_volume_limits(0.90f, 0.50f, 0.10f, 0.85f, 0.08f, 0.0f);
    assert(std::fabs(limited - 0.58f) < 0.001f);

    // Night cap clamps below zone max
    float capped = apply_volume_limits(0.60f, 0.55f, 0.0f, 1.0f, 0.0f, 0.30f);
    assert(std::fabs(capped - 0.30f) < 0.001f);
}

static void test_night_wraparound() {
    TimeProfile np;
    np.enabled = true;
    np.start_hour = 22;
    np.end_hour = 7;

    assert(np.is_active_at_hour(22));
    assert(np.is_active_at_hour(2));
    assert(np.is_active_at_hour(6));
    assert(!np.is_active_at_hour(7));
    assert(!np.is_active_at_hour(14));
}

static void test_config_roundtrip() {
    Rect scr{0, 0, 1920, 1080};
    Settings orig = ConfigStore::default_settings(scr, 1.25f);
    orig.osd.theme = OsdTheme::Volume2Classic;
    orig.osd.position = OsdPosition::NearCursor;
    orig.osd.accent_rgb = 0x10B981;
    orig.night_mode.enabled = true;
    orig.night_mode.max_volume = 0.25f;
    orig.zones[0].edge = ScreenEdge::Left;
    orig.zones[0].rect = align_rect_to_edge(ScreenEdge::Left, 44, 600, scr);
    orig.zones[0].target_kind = TargetKind::App;
    orig.zones[0].target_app = "Chrome";

    std::string raw = ConfigStore::serialize(orig);
    Settings parsed = ConfigStore::parse(raw, scr, 1.25f);

    assert(parsed.osd.theme == OsdTheme::Volume2Classic);
    assert(parsed.osd.position == OsdPosition::NearCursor);
    assert(parsed.osd.accent_rgb == 0x10B981);
    assert(parsed.night_mode.enabled == true);
    assert(std::fabs(parsed.night_mode.max_volume - 0.25f) < 0.001f);
    assert(parsed.zones.size() == 1);
    assert(parsed.zones[0].edge == ScreenEdge::Left);
    assert(parsed.zones[0].rect.width == 44 && parsed.zones[0].rect.height == 600);
    assert(parsed.zones[0].target_kind == TargetKind::App);
    assert(parsed.zones[0].target_app == "Chrome");

    // Verify new Web3 / modern OSD themes serialize and parse cleanly
    parsed.osd.theme = OsdTheme::Web3CyberOrb;
    Settings parsed2 = ConfigStore::parse(ConfigStore::serialize(parsed), scr, 1.0f);
    assert(parsed2.osd.theme == OsdTheme::Web3CyberOrb);

    parsed2.osd.theme = OsdTheme::NothingDotMatrix;
    Settings parsed3 = ConfigStore::parse(ConfigStore::serialize(parsed2), scr, 1.0f);
    assert(parsed3.osd.theme == OsdTheme::NothingDotMatrix);
    assert(kOsdThemeCount == 15);
}

int main() {
    test_rect_alignment_all_edges();
    test_hit_testing();
    test_volume_math_and_limits();
    test_night_wraparound();
    test_config_roundtrip();
    std::cout << "All 5 C++ core unit tests passed.\n";
    return 0;
}
